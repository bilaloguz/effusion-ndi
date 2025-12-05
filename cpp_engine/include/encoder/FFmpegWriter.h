#pragma once

#include <string>
#include <iostream>
#include <vector>
#include <map>
#include <atomic> // NEW

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/opt.h>
#include <libavutil/audio_fifo.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
}

// Configuration Struct
struct EncoderConfig {
    std::string filename;
    
    // Core Video Parameters
    int width = 1920;
    int height = 1080;
    int fps = 30;
    int bitrate = 5000000;
    int gopSize = 60;
    int maxBFrames = 1;
    
    // Codec/Container Fields
    std::string videoCodec = "libx264";
    std::string audioCodec = "aac";
    std::string containerFormat = "mov";
    std::string videoPixelFormat = "yuv420p";

    // Audio Parameters
    int audioBitrate = 128000;
    int audioSampleRate = 48000;
    int audioChannels = 2;

    // Generic Options
    std::map<std::string, std::string> encoderOptions; 
    std::map<std::string, std::string> muxerOptions;
};

class FFmpegWriter {
public:
    FFmpegWriter();
    ~FFmpegWriter();

    bool init(const EncoderConfig& config);
    void writeFrame(const uint8_t* data, int lineStride);
    void writeAudio(float* data, int samples, int channels, int sample_rate, int channelStride);

    void finish();
    bool isRecording() const { return m_isRecording; }
    
    // Public getter
    const EncoderConfig& getCurrentConfig() const { return m_config; }

    // --- NEW: Split Command ---
    // Requests the engine to split the file at the next Keyframe
    void split(); 

private:
    bool m_isRecording;
    EncoderConfig m_config;

    // Video Internals
    AVFormatContext* m_fmtCtx;
    AVCodecContext* m_videoCodecCtx;
    AVStream* m_videoStream;
    AVFrame* m_videoFrame;
    AVPacket* m_pkt;
    struct SwsContext* m_swsCtx;
    int m_videoFrameCounter;

    // Audio Internals
    AVCodecContext* m_audioCodecCtx;
    AVStream* m_audioStream;
    AVFrame* m_audioFrame;
    SwrContext* m_swrCtx;
    AVAudioFifo* m_audioFifo;
    int64_t m_audioPts;

    // --- NEW: Split State ---
    std::atomic<bool> m_splitRequested; // Flag to trigger split
    int m_segmentIndex;                 // 001, 002, 003...
    std::string m_baseFilename;         // "capture" (without extension)
    std::string m_extension;            // ".mov"

    // Helper to open/rotate file
    bool openOutputContext(const std::string& filename);
    std::string generateNextFilename();

    bool initVideo();
    bool initAudio();
    void cleanup();
};