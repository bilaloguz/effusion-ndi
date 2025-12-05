#include "manager/EngineManager.h"
#include "utils/ConfigLoader.h"
#include "spdlog/spdlog.h"

EngineManager::EngineManager() {}

EngineManager::~EngineManager() {
    stopAll();
}

bool EngineManager::startRecording(const std::string& sourceName, const std::string& filename) {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_sessions.find(sourceName) != m_sessions.end()) {
        SPDLOG_WARN("Manager: Session for '{}' already exists.", sourceName);
        return false;
    }

    AppConfig appConfig = ConfigLoader::load("../../config.json");
    appConfig.encoder.filename = "../../recordings/" + filename;

    auto session = std::make_shared<RecordingSession>();
    
    if (session->start(sourceName, appConfig)) {
        m_sessions[sourceName] = session;
        SPDLOG_INFO("Manager: Added session for '{}'. Active sessions: {}", sourceName, m_sessions.size());
        return true;
    } else {
        SPDLOG_ERROR("Manager: Failed to start session for '{}'.", sourceName);
        return false;
    }
}

void EngineManager::stopRecording(const std::string& sourceName) {
    std::lock_guard<std::mutex> lock(m_mutex);

    auto it = m_sessions.find(sourceName);
    if (it != m_sessions.end()) {
        it->second->stop();
        m_sessions.erase(it);
        SPDLOG_INFO("Manager: Removed session for '{}'. Remaining: {}", sourceName, m_sessions.size());
    } else {
        SPDLOG_WARN("Manager: Cannot stop '{}', session not found.", sourceName);
    }
}

void EngineManager::stopAll() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_sessions.empty()) return;

    SPDLOG_INFO("Manager: Stopping all {} sessions...", m_sessions.size());
    for (auto& pair : m_sessions) {
        pair.second->stop();
    }
    m_sessions.clear();
}

void EngineManager::splitRecording(const std::string& sourceName) {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (sourceName.empty()) {
        for (auto& pair : m_sessions) {
            pair.second->split();
        }
        SPDLOG_INFO("Manager: Split requested for ALL sessions.");
        return;
    }

    auto it = m_sessions.find(sourceName);
    if (it != m_sessions.end()) {
        it->second->split();
    } else {
        SPDLOG_WARN("Manager: Cannot split '{}', session not found.", sourceName);
    }
}

// NEW: Snapshot Lookup
std::vector<uint8_t> EngineManager::getSessionSnapshot(const std::string& sourceName, int width, int height) {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_sessions.find(sourceName);
    if (it != m_sessions.end()) {
        // Session exists and is running, ask it for a snapshot
        return it->second->getSnapshot(width, height);
    }
    
    // Session not found
    return {};
}

std::vector<std::string> EngineManager::getAllStatuses() {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<std::string> statuses;

    for (const auto& pair : m_sessions) {
        std::string statusLine = pair.first + ": " + pair.second->getStatus();
        statuses.push_back(statusLine);
    }
    
    if (statuses.empty()) {
        statuses.push_back("IDLE");
    }
    return statuses;
}