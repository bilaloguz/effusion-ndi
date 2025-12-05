#pragma once

#include <string>
#include <map>
#include "../encoder/FFmpegWriter.h" 

struct ProxyConfig {
    bool enabled = false;
    EncoderConfig settings; // Re-use the existing config struct for the proxy writer
    std::string suffix = "_proxy.m3u8";
};

struct AppConfig {
    EncoderConfig encoder;      // Main High-Res Config
    ProxyConfig proxy;          // <--- NEW: Proxy Low-Res Config
    
    std::string sourceFilter;
    int durationSec;
};

class ConfigLoader {
public:
    static AppConfig load(const std::string& path);
};