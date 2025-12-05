#include "spdlog/spdlog.h"
#include "spdlog/sinks/rotating_file_sink.h" // UPDATED: Changed from basic to rotating
#include "spdlog/sinks/stdout_color_sinks.h"
#include <vector>
#include <iostream>

void setup_logger() {
    try {
        std::string log_file_path = "../../effusion.log";
        
        // 1. Console Sink (Standard Output)
        auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
        console_sink->set_level(spdlog::level::info);
        
        // 2. Rotating File Sink (UPDATED)
        // Params: filename, max_size (5MB), max_files (3)
        // This keeps the log footprint small (Max 15MB total)
        auto file_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
            log_file_path, 1024 * 1024 * 5, 3
        );
        file_sink->set_level(spdlog::level::debug);

        // 3. Create the logger
        std::vector<spdlog::sink_ptr> sinks {console_sink, file_sink};
        auto logger = std::make_shared<spdlog::logger>("effusion", sinks.begin(), sinks.end());
        
        // 4. Register
        spdlog::set_default_logger(logger);
        spdlog::set_level(spdlog::level::debug);
        
        // Improve performance by flushing only on errors or every few seconds
        spdlog::flush_on(spdlog::level::err); 
        spdlog::flush_every(std::chrono::seconds(5));

        spdlog::info("Logger initialized with rotation. (Max 5MB x 3 files)");

    } catch (const spdlog::spdlog_ex& ex) {
        std::cerr << "Log initialization failed: " << ex.what() << std::endl;
    }
}