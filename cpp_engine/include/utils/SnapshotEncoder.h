#pragma once
#include <vector>
#include <string>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
}

class SnapshotEncoder {
public:
    SnapshotEncoder();
    ~SnapshotEncoder();

    // Takes raw UYVY frame, scales it to target width/height, and returns JPEG bytes
    std::vector<uint8_t> encode(const uint8_t* data, int srcW, int srcH, int srcStride, int targetW, int targetH);

private:
    // We cache the context to avoid re-allocating on every frame if size hasn't changed
    struct SwsContext* m_swsCtx = nullptr;
    const AVCodec* m_jpegCodec = nullptr;
    AVCodecContext* m_jpegCtx = nullptr;
    AVFrame* m_yuvFrame = nullptr;
    AVPacket* m_pkt = nullptr;
    
    int m_cachedSrcW = 0, m_cachedSrcH = 0, m_cachedTargetW = 0, m_cachedTargetH = 0;

    bool initContext(int srcW, int srcH, int targetW, int targetH);
    void cleanup();
};