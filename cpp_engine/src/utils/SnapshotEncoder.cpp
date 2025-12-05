#include "utils/SnapshotEncoder.h"
#include <iostream>

SnapshotEncoder::SnapshotEncoder() {
    m_jpegCodec = avcodec_find_encoder(AV_CODEC_ID_MJPEG);
    m_pkt = av_packet_alloc();
}

SnapshotEncoder::~SnapshotEncoder() { cleanup(); }

void SnapshotEncoder::cleanup() {
    if (m_swsCtx) { sws_freeContext(m_swsCtx); m_swsCtx = nullptr; }
    if (m_jpegCtx) { avcodec_free_context(&m_jpegCtx); m_jpegCtx = nullptr; }
    if (m_yuvFrame) { av_frame_free(&m_yuvFrame); m_yuvFrame = nullptr; }
    if (m_pkt) { av_packet_free(&m_pkt); m_pkt = nullptr; }
}

bool SnapshotEncoder::initContext(int srcW, int srcH, int targetW, int targetH) {
    if (m_swsCtx && m_cachedSrcW == srcW && m_cachedTargetW == targetW) return true; // Reuse

    cleanup(); // Reset if dimensions changed
    
    // 1. Setup Scaler (UYVY422 -> YUVJ420P for JPEG)
    m_swsCtx = sws_getContext(srcW, srcH, AV_PIX_FMT_UYVY422,
                              targetW, targetH, AV_PIX_FMT_YUVJ420P,
                              SWS_BILINEAR, nullptr, nullptr, nullptr);
    
    // 2. Setup JPEG Encoder
    if (!m_jpegCodec) return false;
    m_jpegCtx = avcodec_alloc_context3(m_jpegCodec);
    m_jpegCtx->bit_rate = 400000; // Low bitrate for thumbnails
    m_jpegCtx->pix_fmt = AV_PIX_FMT_YUVJ420P;
    m_jpegCtx->height = targetH;
    m_jpegCtx->width = targetW;
    m_jpegCtx->time_base = {1, 30};
    
    if (avcodec_open2(m_jpegCtx, m_jpegCodec, nullptr) < 0) return false;

    // 3. Alloc Frame
    m_yuvFrame = av_frame_alloc();
    m_yuvFrame->format = m_jpegCtx->pix_fmt;
    m_yuvFrame->width = targetW;
    m_yuvFrame->height = targetH;
    av_frame_get_buffer(m_yuvFrame, 32);

    // Cache values
    m_cachedSrcW = srcW; m_cachedSrcH = srcH;
    m_cachedTargetW = targetW; m_cachedTargetH = targetH;
    
    // Re-alloc packet after cleanup
    m_pkt = av_packet_alloc();
    
    return true;
}

std::vector<uint8_t> SnapshotEncoder::encode(const uint8_t* data, int srcW, int srcH, int srcStride, int targetW, int targetH) {
    if (!initContext(srcW, srcH, targetW, targetH)) return {};

    // 1. Scale
    const uint8_t* srcSlice[] = { data };
    const int srcStrideArr[] = { srcStride };
    
    // Make frame writable
    if (av_frame_make_writable(m_yuvFrame) < 0) return {};
    
    sws_scale(m_swsCtx, srcSlice, srcStrideArr, 0, srcH, m_yuvFrame->data, m_yuvFrame->linesize);

    // 2. Encode
    m_yuvFrame->pts = 0; // Snapshot, timestamp doesn't matter
    if (avcodec_send_frame(m_jpegCtx, m_yuvFrame) < 0) return {};

    std::vector<uint8_t> output;
    if (avcodec_receive_packet(m_jpegCtx, m_pkt) == 0) {
        output.assign(m_pkt->data, m_pkt->data + m_pkt->size);
        av_packet_unref(m_pkt);
    }
    
    return output;
}