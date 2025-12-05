#pragma once

#include <string>
#include <map>
#include <memory>
#include <mutex>
#include <vector>
#include "session/RecordingSession.h"

class EngineManager {
public:
    EngineManager();
    ~EngineManager();

    bool startRecording(const std::string& sourceName, const std::string& filename);
    void stopRecording(const std::string& sourceName);
    void splitRecording(const std::string& sourceName);
    void stopAll();
    
    // NEW: Get snapshot from an ACTIVE session
    // Returns empty vector if session not found
    std::vector<uint8_t> getSessionSnapshot(const std::string& sourceName, int width, int height);

    std::vector<std::string> getAllStatuses();

private:
    std::map<std::string, std::shared_ptr<RecordingSession>> m_sessions;
    std::mutex m_mutex;
};