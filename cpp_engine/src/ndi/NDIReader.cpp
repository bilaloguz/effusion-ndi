#include "ndi/NDIReader.h"
#include <iostream>
#include <cstring>
#include <chrono> 
#include <thread>
#include "spdlog/spdlog.h" 

NDIReader::NDIReader() 
    : m_pNDI_recv(nullptr), m_pNDI_find(nullptr), m_isCapturing(false),
      m_snapshotRequested(false) {}

NDIReader::~NDIReader() {
    stopCapture();
    if (m_pNDI_recv) NDIlib_recv_destroy(m_pNDI_recv);
    if (m_pNDI_find) NDIlib_find_destroy(m_pNDI_find);
    NDIlib_destroy();
}

bool NDIReader::init() {
    if (!NDIlib_initialize()) {
        std::cerr << "Cannot run NDI." << std::endl;
        return false;
    }
    return true;
}

std::vector<NDISource> NDIReader::findSources(int wait_ms) {
    if (!m_pNDI_find) {
        NDIlib_find_create_t find_create_desc;
        find_create_desc.show_local_sources = true;
        find_create_desc.p_groups = nullptr;
        m_pNDI_find = NDIlib_find_create_v2(&find_create_desc);
        if (!m_pNDI_find) return {};
    }
    NDIlib_find_wait_for_sources(m_pNDI_find, wait_ms);

    uint32_t count = 0;
    const NDIlib_source_t* p_sources = NDIlib_find_get_current_sources(m_pNDI_find, &count);

    std::vector<NDISource> results;
    for (uint32_t i = 0; i < count; i++) {
        results.push_back({ p_sources[i].p_ndi_name, p_sources[i].p_url_address });
    }
    return results;
}

void NDIReader::setTargetSource(const std::string& sourceName) {
    m_targetSourceName = sourceName;
}

// --- Snapshot Implementation ---
std::vector<uint8_t> NDIReader::getSnapshot(int width, int height) {
    if (!m_isCapturing || !m_pNDI_recv) {
        return {}; 
    }

    std::unique_lock<std::mutex> lock(m_snapshotMutex);
    
    m_snapshotTargetW = width;
    m_snapshotTargetH = height;
    m_snapshotResult.clear();
    m_snapshotRequested = true;

    // Wait for Capture Loop to fulfill request (Max wait: 500ms)
    if (m_snapshotCv.wait_for(lock, std::chrono::milliseconds(500), [this]{ return !m_snapshotRequested; })) {
        return m_snapshotResult;
    } else {
        m_snapshotRequested = false; // Cancel request
        return {};
    }
}

bool NDIReader::internalConnect() {
    if (m_pNDI_recv) {
        NDIlib_recv_destroy(m_pNDI_recv);
        m_pNDI_recv = nullptr;
    }
    if (m_targetSourceName.empty()) return false;

    NDIlib_recv_create_v3_t recv_create_desc;
    recv_create_desc.source_to_connect_to.p_ndi_name = m_targetSourceName.c_str();
    recv_create_desc.color_format = NDIlib_recv_color_format_best;
    
    // Using LOWEST bandwidth for maximum stability
    recv_create_desc.bandwidth = NDIlib_recv_bandwidth_lowest; 

    m_pNDI_recv = NDIlib_recv_create_v3(&recv_create_desc);
    if (!m_pNDI_recv) {
        std::cerr << "NDI ERROR: Failed to create receiver instance for " << m_targetSourceName << std::endl;
        return false;
    }

    NDIlib_source_t source;
    source.p_ndi_name = m_targetSourceName.c_str();
    NDIlib_recv_connect(m_pNDI_recv, &source);
    
    std::cout << "[NDI] Receiver created for: " << m_targetSourceName << std::endl;
    return true;
}

bool NDIReader::startCapture() {
    if (m_isCapturing) return true;
    if (m_targetSourceName.empty()) {
        std::cerr << "[NDI] ERROR: Target source name not set." << std::endl;
        return false;
    }
    
    m_isCapturing = true;
    m_captureThread = std::thread(&NDIReader::captureLoop, this);
    return true;
}

void NDIReader::stopCapture() {
    m_isCapturing = false;
    if (m_captureThread.joinable()) m_captureThread.join();
}

void NDIReader::setVideoCallback(VideoCallback callback) {
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_videoCallback = callback;
}

void NDIReader::setAudioCallback(AudioCallback callback) {
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_audioCallback = callback;
}

void NDIReader::captureLoop() {
    if (!internalConnect()) {
        SPDLOG_ERROR("[NDI] Initial connection failed. Entering retry loop.");
    }

    while (m_isCapturing) {
        if (!m_pNDI_recv) {
            SPDLOG_INFO("[NDI] Waiting for source {} to become available...", m_targetSourceName);
            if (internalConnect()) {
                SPDLOG_INFO("[NDI] Connection re-established. Resuming capture.");
            } else {
                std::this_thread::sleep_for(std::chrono::seconds(3)); 
                continue;
            }
        }
        
        NDIlib_video_frame_v2_t video_frame;
        NDIlib_audio_frame_v2_t audio_frame;
        NDIlib_metadata_frame_t metadata_frame;

        // FIX: Increased timeout from 50ms to 1000ms to allow connection to stabilize
        switch (NDIlib_recv_capture_v2(m_pNDI_recv, &video_frame, &audio_frame, &metadata_frame, 1000)) {
            
            case NDIlib_frame_type_none: {
                if (NDIlib_recv_get_no_connections(m_pNDI_recv) == 0) {
                    SPDLOG_ERROR("[NDI] Source disconnected. Entering retry state.");
                    NDIlib_recv_destroy(m_pNDI_recv); 
                    m_pNDI_recv = nullptr;
                    break; 
                }
                break;
            }

            case NDIlib_frame_type_video: {
                // 1. Snapshot Processing
                {
                    std::unique_lock<std::mutex> lock(m_snapshotMutex);
                    if (m_snapshotRequested) {
                        m_snapshotResult = m_snapshotEncoder.encode(
                            video_frame.p_data, 
                            video_frame.xres, video_frame.yres, video_frame.line_stride_in_bytes,
                            m_snapshotTargetW, m_snapshotTargetH
                        );
                        m_snapshotRequested = false;
                        m_snapshotCv.notify_one();
                    }
                }

                // 2. Recording Callback
                {
                    std::lock_guard<std::mutex> lock(m_callbackMutex);
                    if (m_videoCallback) {
                        m_videoCallback(video_frame.p_data, video_frame.xres, video_frame.yres, 
                                      video_frame.line_stride_in_bytes, video_frame.timestamp);
                    }
                }
                NDIlib_recv_free_video_v2(m_pNDI_recv, &video_frame);
                break;
            }

            case NDIlib_frame_type_audio: {
                std::lock_guard<std::mutex> lock(m_callbackMutex);
                if (m_audioCallback) {
                    m_audioCallback(audio_frame.p_data, audio_frame.no_samples, 
                                  audio_frame.no_channels, audio_frame.sample_rate, 
                                  audio_frame.timestamp, audio_frame.channel_stride_in_bytes);
                }
                NDIlib_recv_free_audio_v2(m_pNDI_recv, &audio_frame);
                break;
            }

            case NDIlib_frame_type_status_change: {
                if (NDIlib_recv_get_no_connections(m_pNDI_recv) == 0) {
                    SPDLOG_ERROR("[NDI] Source disconnected via status change. Entering retry state.");
                    NDIlib_recv_destroy(m_pNDI_recv); 
                    m_pNDI_recv = nullptr;
                }
                break;
            }

            case NDIlib_frame_type_metadata:
                NDIlib_recv_free_metadata(m_pNDI_recv, &metadata_frame);
                break;
            
            default: break;
        }
    }
    SPDLOG_INFO("[NDI] Capture thread exiting gracefully.");
}