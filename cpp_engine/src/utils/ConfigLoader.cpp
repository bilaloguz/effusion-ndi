#include "utils/ConfigLoader.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <algorithm>

using json = nlohmann::json;

AppConfig ConfigLoader::load(const std::string& path) {
    AppConfig config;
    
    // --- 1. Set Defaults for Main Encoder ---
    config.encoder.filename = "output.mov";
    config.durationSec = 10;
    config.encoder.bitrate = 5000000;
    config.encoder.gopSize = 60;
    config.encoder.maxBFrames = 1;
    config.encoder.videoCodec = "libx264";
    config.encoder.audioCodec = "aac";
    config.encoder.containerFormat = "mov";
    config.encoder.videoPixelFormat = "yuv420p";

    // Proxy Defaults
    config.proxy.enabled = false;

    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "WARNING: Could not open " << path << ". Using hardcoded defaults." << std::endl;
        return config;
    }

    try {
        json j;
        file >> j;

        // --- Top Level Settings ---
        if (j.contains("source_name_pattern")) config.sourceFilter = j.value("source_name_pattern", "");
        if (j.contains("output_filename")) config.encoder.filename = "../../" + j.value("output_filename", "output.mov");
        if (j.contains("app")) config.durationSec = j["app"].value("duration_sec", 10);

        // --- Video Core Settings ---
        if (j.contains("video_core")) {
            auto& v = j["video_core"];
            config.encoder.width = v.value("width", 1920);
            config.encoder.height = v.value("height", 1080);
            config.encoder.fps = v.value("fps", 60);
            config.encoder.bitrate = v.value("bitrate", 8000000); 
            // Note: gop_size might be here or calculated, defaulting to safe value if missing
        }

        // --- Codec Settings ---
        if (j.contains("codecs")) {
            auto& c = j["codecs"];
            config.encoder.videoCodec = c.value("video", "libx264");
            config.encoder.audioCodec = c.value("audio", "aac");
            config.encoder.containerFormat = c.value("container", "mov");
            config.encoder.videoPixelFormat = c.value("pixel_format", "yuv420p");
        }

        // --- Audio Settings ---
        if (j.contains("audio")) {
            auto& a = j["audio"];
            config.encoder.audioBitrate = a.value("bitrate", 192000);
            config.encoder.audioSampleRate = a.value("sample_rate", 48000);
            config.encoder.audioChannels = a.value("channels", 2);
        }
        
        // --- Generic Encoder Options (Main) ---
        if (j.contains("encoder_options")) {
            for (auto const& [key, val] : j["encoder_options"].items()) {
                if (val.is_string()) {
                    config.encoder.encoderOptions[key] = val.get<std::string>();
                }
            }
            // Also grab gop/bframes if they are defined here for convenience, 
            // though they are core params in our struct
            if (j["encoder_options"].contains("gop_size")) config.encoder.gopSize = std::stoi(j["encoder_options"]["gop_size"].get<std::string>());
        }
        
        // --- Generic Muxer Options (Main) ---
        if (j.contains("muxer_options")) {
            for (auto const& [key, val] : j["muxer_options"].items()) {
                if (val.is_string()) {
                    config.encoder.muxerOptions[key] = val.get<std::string>();
                }
            }
        }

        // ==========================================
        // --- PROXY SETTINGS (HLS Configuration) ---
        // ==========================================
        if (j.contains("proxy")) {
            auto& p = j["proxy"];
            config.proxy.enabled = p.value("enabled", false);
            
            if (config.proxy.enabled) {
                config.proxy.suffix = p.value("filename_suffix", "_proxy.m3u8");

                // 1. Clone Main Settings as Baseline
                config.proxy.settings = config.encoder;

                // 2. Override with Proxy Specifics
                config.proxy.settings.width = p.value("width", 640);
                config.proxy.settings.height = p.value("height", 360);
                config.proxy.settings.fps = p.value("fps", 30);
                config.proxy.settings.bitrate = p.value("bitrate", 800000); // Low bitrate
                config.proxy.settings.gopSize = p.value("gop_size", 30);
                
                // 3. Force HLS Format
                config.proxy.settings.containerFormat = "hls";
                config.proxy.settings.videoCodec = "libx264";
                config.proxy.settings.audioCodec = "aac";

                // 4. Setup HLS Muxer Options
                config.proxy.settings.muxerOptions.clear();
                config.proxy.settings.muxerOptions["hls_time"] = std::to_string(p.value("hls_time", 2));
                config.proxy.settings.muxerOptions["hls_list_size"] = std::to_string(p.value("hls_list_size", 5));
                config.proxy.settings.muxerOptions["hls_flags"] = "delete_segments"; // Auto-delete old .ts files
                
                // 5. Force Fast Encoding
                config.proxy.settings.encoderOptions.clear();
                config.proxy.settings.encoderOptions["preset"] = "ultrafast";
                config.proxy.settings.encoderOptions["tune"] = "zerolatency";
            }
        }

        std::cout << "Loaded config from " << path << std::endl;
        if (config.proxy.enabled) {
            std::cout << "Proxy Enabled: " << config.proxy.settings.width << "x" << config.proxy.settings.height << " (HLS)" << std::endl;
        }

    } catch (const std::exception& e) {
        std::cerr << "JSON Parsing Error in ConfigLoader: " << e.what() << std::endl;
    }

    return config;
}