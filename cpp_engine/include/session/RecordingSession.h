#pragma once

#include <string>
#include <memory>
#include <mutex>
#include <vector> // NEW
#include "ndi/NDIReader.h"
#include "encoder/FFmpegWriter.h"
#include "utils/ConfigLoader.h" 

class RecordingSession {
public:
    RecordingSession();
    ~RecordingSession();

    bool start(const std::string& sourceName, const AppConfig& appConfig);
    void stop();
    void split();
    std::string getStatus() const;
    bool isRecording() const;

    // NEW: Pass-through to NDIReader
    std::vector<uint8_t> getSnapshot(int width, int height);

private:
    NDIReader m_reader;
    FFmpegWriter m_mainWriter;
    FFmpegWriter m_proxyWriter;
    
    bool m_proxyEnabled;
    std::string m_sourceName;

    void onVideoFrame(uint8_t* data, int width, int height, int stride, int64_t timestamp);
    void onAudioFrame(float* data, int samples, int channels, int sample_rate, int64_t timestamp, int total_stride_in_bytes);
};