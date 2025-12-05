#include "session/RecordingSession.h"
#include "spdlog/spdlog.h"

RecordingSession::RecordingSession() : m_proxyEnabled(false) {
}

RecordingSession::~RecordingSession() {
    stop();
}

bool RecordingSession::start(const std::string& sourceName, const AppConfig& appConfig) {
    if (isRecording()) {
        SPDLOG_WARN("Session for {} is already active.", m_sourceName);
        return false;
    }

    m_sourceName = sourceName;
    m_proxyEnabled = appConfig.proxy.enabled;

    // 1. Initialize NDI Reader
    if (!m_reader.init()) {
        SPDLOG_ERROR("Failed to init NDI Reader for session.");
        return false;
    }

    // 2. Initialize Main Writer
    if (!m_mainWriter.init(appConfig.encoder)) {
        SPDLOG_ERROR("Failed to init Main Writer.");
        return false;
    }

    // 3. Initialize Proxy Writer
    if (m_proxyEnabled) {
        EncoderConfig proxyConf = appConfig.proxy.settings;
        std::string base = appConfig.encoder.filename;
        size_t dot = base.find_last_of(".");
        if (dot != std::string::npos) base = base.substr(0, dot);
        proxyConf.filename = base + appConfig.proxy.suffix;

        if (m_proxyWriter.init(proxyConf)) {
            SPDLOG_INFO("Proxy stream enabled: {}", proxyConf.filename);
        } else {
            SPDLOG_ERROR("Failed to init Proxy Writer. Continuing with Main only.");
            m_proxyEnabled = false;
        }
    }

    // 4. Setup Callbacks
    m_reader.setVideoCallback([this](uint8_t* d, int w, int h, int s, int64_t ts) {
        this->onVideoFrame(d, w, h, s, ts);
    });

    m_reader.setAudioCallback([this](float* d, int s, int c, int r, int64_t ts, int str) {
        this->onAudioFrame(d, s, c, r, ts, str);
    });

    // 5. Connect and Start
    m_reader.setTargetSource(m_sourceName);
    if (!m_reader.startCapture()) {
        SPDLOG_ERROR("Failed to start NDI capture for {}", m_sourceName);
        return false;
    }

    SPDLOG_INFO("Session started: {} -> {}", m_sourceName, appConfig.encoder.filename);
    return true;
}

void RecordingSession::stop() {
    if (isRecording()) {
        m_reader.stopCapture();
        m_mainWriter.finish();
        if (m_proxyEnabled) m_proxyWriter.finish();
        SPDLOG_INFO("Session stopped: {}", m_sourceName);
    }
}

void RecordingSession::split() {
    if (isRecording()) {
        m_mainWriter.split();
        SPDLOG_INFO("Split requested for session: {}", m_sourceName);
    }
}

std::string RecordingSession::getStatus() const {
    if (m_mainWriter.isRecording()) {
        return "RECORDING: " + m_mainWriter.getCurrentConfig().filename;
    }
    return "IDLE";
}

bool RecordingSession::isRecording() const {
    return m_mainWriter.isRecording();
}

// NEW: Snapshot Implementation
std::vector<uint8_t> RecordingSession::getSnapshot(int width, int height) {
    // Just forward the request to the reader
    return m_reader.getSnapshot(width, height);
}

// --- Frame Processing ---

void RecordingSession::onVideoFrame(uint8_t* data, int width, int height, int stride, int64_t timestamp) {
    if (m_mainWriter.isRecording()) {
        // m_mainWriter.writeFrame(data, stride);
    } 
    if (m_proxyEnabled && m_proxyWriter.isRecording()) {
        // m_proxyWriter.writeFrame(data, stride);
    } 
}

void RecordingSession::onAudioFrame(float* data, int samples, int channels, int sample_rate, int64_t timestamp, int total_stride_in_bytes) {
    if (m_mainWriter.isRecording()) m_mainWriter.writeAudio(data, samples, channels, sample_rate, total_stride_in_bytes);
    if (m_proxyEnabled && m_proxyWriter.isRecording()) m_proxyWriter.writeAudio(data, samples, channels, sample_rate, total_stride_in_bytes);
}