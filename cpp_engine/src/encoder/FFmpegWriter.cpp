#include "encoder/FFmpegWriter.h"
#include <iostream>
#include <algorithm> 
#include <cctype> 
#include <iomanip> // For string formatting
#include <sstream>

extern "C" {
#include <libavutil/opt.h>
#include <libavutil/dict.h>
#include <libavutil/pixdesc.h> 
}

// Helper
static AVPixelFormat stringToPixelFormat(const std::string& fmt) {
    std::string lower_fmt = fmt;
    std::transform(lower_fmt.begin(), lower_fmt.end(), lower_fmt.begin(), ::tolower);
    return av_get_pix_fmt(lower_fmt.c_str());
}

FFmpegWriter::FFmpegWriter()
    : m_isRecording(false), m_fmtCtx(nullptr), 
      m_videoCodecCtx(nullptr), m_videoStream(nullptr), m_videoFrame(nullptr),
      m_pkt(nullptr), m_swsCtx(nullptr), m_videoFrameCounter(0),
      m_audioCodecCtx(nullptr), m_audioStream(nullptr), m_audioFrame(nullptr),
      m_swrCtx(nullptr), m_audioFifo(nullptr), m_audioPts(0),
      // Split Init
      m_splitRequested(false), m_segmentIndex(0)
{}

FFmpegWriter::~FFmpegWriter() { cleanup(); }

void FFmpegWriter::cleanup() {
    if (m_isRecording) finish();

    // Free Encoders (These persist across splits)
    if (m_pkt) av_packet_free(&m_pkt);
    if (m_videoFrame) av_frame_free(&m_videoFrame);
    if (m_videoCodecCtx) avcodec_free_context(&m_videoCodecCtx);
    if (m_swsCtx) { sws_freeContext(m_swsCtx); m_swsCtx = nullptr; }
    
    if (m_audioFrame) av_frame_free(&m_audioFrame);
    if (m_audioCodecCtx) avcodec_free_context(&m_audioCodecCtx);
    if (m_swrCtx) { swr_free(&m_swrCtx); m_swrCtx = nullptr; }
    if (m_audioFifo) { av_audio_fifo_free(m_audioFifo); m_audioFifo = nullptr; }

    // Free Muxer (The current file context)
    if (m_fmtCtx) {
        if (!(m_fmtCtx->oformat->flags & AVFMT_NOFILE)) avio_closep(&m_fmtCtx->pb);
        avformat_free_context(m_fmtCtx);
        m_fmtCtx = nullptr;
    }
}

// --- INIT: Setup Encoders Only ---
bool FFmpegWriter::init(const EncoderConfig& config) {
    m_config = config;
    m_videoFrameCounter = 0;
    m_audioPts = 0;
    m_segmentIndex = 0;
    m_splitRequested = false;

    // 1. Parse Filename for Splitting
    // "recordings/test.mov" -> Base: "recordings/test", Ext: ".mov"
    size_t lastDot = m_config.filename.find_last_of(".");
    if (lastDot != std::string::npos) {
        m_baseFilename = m_config.filename.substr(0, lastDot);
        m_extension = m_config.filename.substr(lastDot);
    } else {
        m_baseFilename = m_config.filename;
        m_extension = ""; // No extension?
    }

    // 2. Initialize Encoders (Once)
    if (!initVideo()) return false;
    if (!initAudio()) return false;

    // 3. Open First File
    if (!openOutputContext(m_config.filename)) return false;

    // 4. Alloc Packet
    m_pkt = av_packet_alloc();

    std::cout << "Recording Started: " << m_config.filename << std::endl;
    m_isRecording = true;
    return true;
}

// --- NEW: Helper to Open/Rotate File ---
bool FFmpegWriter::openOutputContext(const std::string& filename) {
    // 1. Alloc Context
    avformat_alloc_output_context2(&m_fmtCtx, nullptr, m_config.containerFormat.c_str(), filename.c_str());
    if (!m_fmtCtx) {
        std::cerr << "Output context failed for: " << filename << std::endl;
        return false;
    }

    // 2. Create Video Stream & Link to Existing Encoder
    m_videoStream = avformat_new_stream(m_fmtCtx, nullptr);
    if (!m_videoStream) return false;
    // Copy parameters from Encoder to Stream
    avcodec_parameters_from_context(m_videoStream->codecpar, m_videoCodecCtx);
    m_videoStream->time_base = m_videoCodecCtx->time_base;

    // 3. Create Audio Stream & Link
    m_audioStream = avformat_new_stream(m_fmtCtx, nullptr);
    if (!m_audioStream) return false;
    avcodec_parameters_from_context(m_audioStream->codecpar, m_audioCodecCtx);
    m_audioStream->time_base = m_audioCodecCtx->time_base;

    // 4. Open IO
    if (!(m_fmtCtx->oformat->flags & AVFMT_NOFILE)) {
        if (avio_open(&m_fmtCtx->pb, filename.c_str(), AVIO_FLAG_WRITE) < 0) {
            std::cerr << "Could not open file: " << filename << std::endl;
            return false;
        }
    }

    // 5. Write Header
    AVDictionary *muxerOpts = nullptr;
    for (const auto& [key, value] : m_config.muxerOptions) {
        av_dict_set(&muxerOpts, key.c_str(), value.c_str(), 0);
    }
    if (avformat_write_header(m_fmtCtx, &muxerOpts) < 0) return false;
    if (muxerOpts) av_dict_free(&muxerOpts);

    return true;
}

std::string FFmpegWriter::generateNextFilename() {
    // Example: "base_001.mov"
    std::stringstream ss;
    ss << m_baseFilename << "_" << std::setw(3) << std::setfill('0') << ++m_segmentIndex << m_extension;
    return ss.str();
}

// --- COMMAND ---
void FFmpegWriter::split() {
    m_splitRequested = true;
}

// ================= VIDEO ENCODER INIT (Refactored: No Stream Creation) =================

bool FFmpegWriter::initVideo() {
    const AVCodec* codec = avcodec_find_encoder_by_name(m_config.videoCodec.c_str());
    if (!codec) return false;

    AVPixelFormat output_pix_fmt = stringToPixelFormat(m_config.videoPixelFormat);
    if (output_pix_fmt == AV_PIX_FMT_NONE) return false;

    m_videoCodecCtx = avcodec_alloc_context3(codec);
    m_videoCodecCtx->width = m_config.width;
    m_videoCodecCtx->height = m_config.height;
    m_videoCodecCtx->time_base = {1, m_config.fps};
    m_videoCodecCtx->framerate = {m_config.fps, 1};
    m_videoCodecCtx->pix_fmt = output_pix_fmt;
    m_videoCodecCtx->bit_rate = m_config.bitrate;
    m_videoCodecCtx->gop_size = m_config.gopSize;
    m_videoCodecCtx->max_b_frames = m_config.maxBFrames;

    if (m_config.containerFormat == "mov" || m_config.containerFormat == "mp4")
        m_videoCodecCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;

    for (const auto& [key, value] : m_config.encoderOptions) {
        av_opt_set(m_videoCodecCtx->priv_data, key.c_str(), value.c_str(), 0);
    }
    
    if (avcodec_open2(m_videoCodecCtx, codec, nullptr) < 0) return false;

    m_videoFrame = av_frame_alloc();
    m_videoFrame->format = m_videoCodecCtx->pix_fmt;
    m_videoFrame->width = m_videoCodecCtx->width;
    m_videoFrame->height = m_config.height;
    av_frame_get_buffer(m_videoFrame, 32);

    m_swsCtx = sws_getContext(
        m_config.width, m_config.height, AV_PIX_FMT_UYVY422,
        m_config.width, m_config.height, output_pix_fmt,
        SWS_BILINEAR, nullptr, nullptr, nullptr
    );

    return true;
}

// ================= AUDIO ENCODER INIT (Refactored) =================

bool FFmpegWriter::initAudio() {
    const AVCodec* codec = avcodec_find_encoder_by_name(m_config.audioCodec.c_str());
    if (!codec) return false;

    m_audioCodecCtx = avcodec_alloc_context3(codec);
    m_audioCodecCtx->sample_rate = m_config.audioSampleRate;
    m_audioCodecCtx->sample_fmt = AV_SAMPLE_FMT_FLTP; 
    m_audioCodecCtx->bit_rate = m_config.audioBitrate;

    av_channel_layout_default(&m_audioCodecCtx->ch_layout, m_config.audioChannels);
    m_audioCodecCtx->strict_std_compliance = FF_COMPLIANCE_EXPERIMENTAL;

    if (m_config.containerFormat == "mov" || m_config.containerFormat == "mp4")
        m_audioCodecCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;

    if (avcodec_open2(m_audioCodecCtx, codec, nullptr) < 0) return false;

    m_audioFrame = av_frame_alloc();
    m_audioFrame->nb_samples = m_audioCodecCtx->frame_size;
    m_audioFrame->format = m_audioCodecCtx->sample_fmt;
    av_channel_layout_copy(&m_audioFrame->ch_layout, &m_audioCodecCtx->ch_layout);
    av_frame_get_buffer(m_audioFrame, 0);

    m_audioFifo = av_audio_fifo_alloc(m_audioCodecCtx->sample_fmt, m_config.audioChannels, 1);

    swr_alloc_set_opts2(&m_swrCtx,
        &m_audioCodecCtx->ch_layout, m_audioCodecCtx->sample_fmt, m_audioCodecCtx->sample_rate,
        &m_audioCodecCtx->ch_layout, AV_SAMPLE_FMT_FLTP, m_audioCodecCtx->sample_rate, 
        0, nullptr);
    swr_init(m_swrCtx);

    return true;
}

// ================= WRITE LOOP WITH SPLIT LOGIC =================

void FFmpegWriter::writeFrame(const uint8_t* data, int lineStride) {
    if (!m_isRecording) return;
    if (av_frame_make_writable(m_videoFrame) < 0) return;

    const uint8_t* srcSlice[] = { data };
    const int srcStride[] = { lineStride };
    sws_scale(m_swsCtx, srcSlice, srcStride, 0, m_config.height, m_videoFrame->data, m_videoFrame->linesize);

    m_videoFrame->pts = m_videoFrameCounter++;

    // Encode
    if (avcodec_send_frame(m_videoCodecCtx, m_videoFrame) < 0) return;

    while (true) {
        int ret = avcodec_receive_packet(m_videoCodecCtx, m_pkt);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
        if (ret < 0) return;

        // --- SPLIT CHECK ---
        // We only split if requested AND this packet is a Keyframe (I-Frame)
        if (m_splitRequested && (m_pkt->flags & AV_PKT_FLAG_KEY)) {
            std::cout << "[SPLIT] Keyframe detected. Rotating file..." << std::endl;
            
            // 1. Close current file
            av_write_trailer(m_fmtCtx);
            if (!(m_fmtCtx->oformat->flags & AVFMT_NOFILE)) avio_closep(&m_fmtCtx->pb);
            avformat_free_context(m_fmtCtx);
            m_fmtCtx = nullptr;

            // 2. Generate new name and open new file
            std::string nextFile = generateNextFilename();
            if (openOutputContext(nextFile)) {
                std::cout << "[SPLIT] New file opened: " << nextFile << std::endl;
                m_config.filename = nextFile; // Update current filename
                m_splitRequested = false; // Reset flag
            } else {
                std::cerr << "[SPLIT] Failed to open new file! Stopping." << std::endl;
                m_isRecording = false;
                return;
            }
        }
        // -------------------

        av_packet_rescale_ts(m_pkt, m_videoCodecCtx->time_base, m_videoStream->time_base);
        m_pkt->stream_index = m_videoStream->index;
        av_interleaved_write_frame(m_fmtCtx, m_pkt);
        av_packet_unref(m_pkt);
    }
}

void FFmpegWriter::writeAudio(float* data, int samples, int channels, int sample_rate, int channelStride) {
    if (!m_isRecording) return;
    
    // Pointer math for Planar Audio
    const uint8_t* inputData[8] = {0};
    for (int i = 0; i < channels && i < 8; ++i) {
        inputData[i] = (uint8_t*)data + (i * channelStride);
    }

    uint8_t** converted_input_samples = nullptr;
    av_samples_alloc_array_and_samples(&converted_input_samples, nullptr, channels, samples, m_audioCodecCtx->sample_fmt, 0);

    swr_convert(m_swrCtx, converted_input_samples, samples, inputData, samples);
    av_audio_fifo_write(m_audioFifo, (void**)converted_input_samples, samples);
    
    if (converted_input_samples) {
        av_freep(&converted_input_samples[0]);
        free(converted_input_samples);
    }

    while (av_audio_fifo_size(m_audioFifo) >= m_audioCodecCtx->frame_size) {
        if (av_frame_make_writable(m_audioFrame) < 0) break;
        if (av_audio_fifo_read(m_audioFifo, (void**)m_audioFrame->data, m_audioCodecCtx->frame_size) < m_audioCodecCtx->frame_size) break;

        m_audioFrame->pts = m_audioPts;
        m_audioPts += m_audioFrame->nb_samples;

        if (avcodec_send_frame(m_audioCodecCtx, m_audioFrame) < 0) continue;

        while (true) {
            int ret = avcodec_receive_packet(m_audioCodecCtx, m_pkt);
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
            if (ret < 0) break;

            av_packet_rescale_ts(m_pkt, m_audioCodecCtx->time_base, m_audioStream->time_base);
            m_pkt->stream_index = m_audioStream->index;
            av_interleaved_write_frame(m_fmtCtx, m_pkt);
            av_packet_unref(m_pkt);
        }
    }
}

void FFmpegWriter::finish() {
    if (!m_isRecording) return;

    avcodec_send_frame(m_videoCodecCtx, nullptr);
    while (true) {
        int ret = avcodec_receive_packet(m_videoCodecCtx, m_pkt);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
        av_packet_rescale_ts(m_pkt, m_videoCodecCtx->time_base, m_videoStream->time_base);
        m_pkt->stream_index = m_videoStream->index;
        av_interleaved_write_frame(m_fmtCtx, m_pkt);
        av_packet_unref(m_pkt);
    }

    avcodec_send_frame(m_audioCodecCtx, nullptr);
    while (true) {
        int ret = avcodec_receive_packet(m_audioCodecCtx, m_pkt);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
        av_packet_rescale_ts(m_pkt, m_audioCodecCtx->time_base, m_audioStream->time_base);
        m_pkt->stream_index = m_audioStream->index;
        av_interleaved_write_frame(m_fmtCtx, m_pkt);
        av_packet_unref(m_pkt);
    }

    av_write_trailer(m_fmtCtx);
    std::cout << "Recording Finished." << std::endl;
    m_isRecording = false;
}