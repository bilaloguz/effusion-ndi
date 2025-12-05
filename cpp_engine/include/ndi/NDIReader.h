#pragma once

#include <cstddef>
#include <cstdio>

#include <Processing.NDI.Lib.h>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <functional>
#include <mutex>
#include <condition_variable> // NEW
#include "../utils/SnapshotEncoder.h" // NEW

struct NDISource {
    std::string name;
    std::string ip;
};

class NDIReader {
public:
    NDIReader();
    ~NDIReader();

    bool init();
    std::vector<NDISource> findSources(int wait_ms = 1000);
    
    void setTargetSource(const std::string& sourceName);
    bool startCapture();
    void stopCapture();

    // --- NEW: Snapshot Method ---
    // Blocking call: Waits for the next frame, scales it, encodes to JPEG, and returns bytes.
    // Returns empty vector if timeout or error.
    std::vector<uint8_t> getSnapshot(int width, int height);

    using VideoCallback = std::function<void(uint8_t* data, int width, int height, int stride, int64_t timestamp)>;
    void setVideoCallback(VideoCallback callback);

    using AudioCallback = std::function<void(float* data, int samples, int channels, int sample_rate, int64_t timestamp, int total_stride_in_bytes)>;
    void setAudioCallback(AudioCallback callback);

private:
    NDIlib_recv_instance_t m_pNDI_recv;
    NDIlib_find_instance_t m_pNDI_find;
    
    std::atomic<bool> m_isCapturing;
    std::thread m_captureThread;

    std::mutex m_callbackMutex;
    VideoCallback m_videoCallback;
    AudioCallback m_audioCallback;

    std::string m_targetSourceName;

    // --- NEW: Snapshot Internals ---
    SnapshotEncoder m_snapshotEncoder;
    std::mutex m_snapshotMutex;
    std::condition_variable m_snapshotCv;
    bool m_snapshotRequested;
    int m_snapshotTargetW, m_snapshotTargetH;
    std::vector<uint8_t> m_snapshotResult;

    bool internalConnect();
    void captureLoop();
};