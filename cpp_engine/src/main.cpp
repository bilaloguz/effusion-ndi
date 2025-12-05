#include <iostream>
#include <thread>
#include <chrono>
#include <csignal>
#include "manager/EngineManager.h"
#include "ndi/NDIReader.h"
#include "ipc/CommandListener.h"
#include "utils/Logger.h" 
#include "spdlog/spdlog.h" 
#include "utils/Base64.h"

// Global Instances
EngineManager engineManager;
NDIReader discoveryReader; 
CommandListener listener;

void handle_signal(int signal);

// --- IPC CALLBACKS ---

void onStartCommand(std::string filename, std::string sourceName) {
    if (engineManager.startRecording(sourceName, filename)) {
        // Success handled internally
    }
}

void onStopCommand(std::string sourceName) {
    if (sourceName.empty()) {
        engineManager.stopAll();
    } else {
        engineManager.stopRecording(sourceName);
    }
}

std::vector<NDISource> onListSourcesCommand() {
    return discoveryReader.findSources(2000);
}

std::vector<std::string> onStatusCommand() {
    return engineManager.getAllStatuses();
}

void onSplitCommand(std::string sourceName) {
    engineManager.splitRecording(sourceName);
}

// SNAPSHOT HANDLER (FIXED)
std::string onSnapshotCommand(std::string sourceName, int width, int height) {
    // 1. Try Active Sessions first (Fastest/Cheapest)
    std::vector<uint8_t> jpegData = engineManager.getSessionSnapshot(sourceName, width, height);
    
    if (!jpegData.empty()) {
        return base64_encode(jpegData.data(), jpegData.size());
    }

    // 2. Fallback: Idle Source (Expensive)
    SPDLOG_INFO("Snapshot requested for IDLE source '{}'. Connecting momentarily...", sourceName);
    
    NDIReader tempReader;
    // FIX: Using the new API (setTargetSource + startCapture) instead of connect()
    if (tempReader.init()) {
        tempReader.setTargetSource(sourceName);
        
        if (tempReader.startCapture()) {
            // Give NDI a moment to lock onto the signal
            std::this_thread::sleep_for(std::chrono::milliseconds(1500)); 
            
            jpegData = tempReader.getSnapshot(width, height);
            tempReader.stopCapture(); // Clean up immediately
            
            if (!jpegData.empty()) {
                return base64_encode(jpegData.data(), jpegData.size());
            }
        }
    }
    
    SPDLOG_WARN("Failed to snapshot source: {}", sourceName);
    return ""; // Return empty string on failure
}

// --- MAIN ---

int main(int argc, char* argv[]) {
    setup_logger(); 
    SPDLOG_INFO("Effusion NDI Recorder Service Starting (Multi-Channel + Proxy + Snapshot)");

    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);
    
    if (!discoveryReader.init()) {
        SPDLOG_CRITICAL("Could not initialize NDI Discovery.");
        return 1;
    }

    listener.setCallbacks(onStartCommand, onStopCommand, onListSourcesCommand, onStatusCommand, onSplitCommand, onSnapshotCommand);

    if (!listener.start(5555)) {
        SPDLOG_CRITICAL("Failed to start IPC listener.");
        return 1;
    }

    while (true) {
        std::this_thread::sleep_for(std::chrono::seconds(10));
    }

    return 0;
}

void handle_signal(int signal) {
    if (signal == SIGINT || signal == SIGTERM) {
        SPDLOG_WARN("Received shutdown signal. Stopping all sessions...");
        listener.stop(); 
        engineManager.stopAll(); 
        spdlog::shutdown(); 
        exit(0);
    }
}