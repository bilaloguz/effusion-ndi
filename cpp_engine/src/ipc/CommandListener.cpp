#include "ipc/CommandListener.h"
#include <iostream>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <cstring>
#include <nlohmann/json.hpp>
#include "spdlog/spdlog.h"

using json = nlohmann::json;

json serialize_sources(const std::vector<NDISource>& sources) {
    json j_sources = json::array();
    for (const auto& src : sources) {
        j_sources.push_back({ {"name", src.name}, {"ip", src.ip} });
    }
    return j_sources;
}

CommandListener::CommandListener() : m_serverSocket(-1), m_isRunning(false) {}

CommandListener::~CommandListener() { stop(); }

bool CommandListener::start(int port) {
    m_serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (m_serverSocket < 0) {
        perror("[IPC] Socket creation failed");
        return false;
    }

    int opt = 1;
    setsockopt(m_serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if (bind(m_serverSocket, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("[IPC] Bind failed");
        return false;
    }

    if (listen(m_serverSocket, 5) < 0) {
        perror("[IPC] Listen failed");
        return false;
    }

    m_isRunning = true;
    m_thread = std::thread(&CommandListener::listenLoop, this);
    SPDLOG_INFO("[IPC] Server listening on port {}", port);
    return true;
}

void CommandListener::stop() {
    m_isRunning = false;
    if (m_serverSocket >= 0) {
        close(m_serverSocket); 
        m_serverSocket = -1;
    }
    if (m_thread.joinable()) {
        m_thread.join();
    }
}

// UPDATED: setCallbacks
void CommandListener::setCallbacks(StartCallback startCb, StopCallback stopCb, 
                                   ListSourcesCallback listCb, StatusCallback statusCb,
                                   SplitCallback splitCb, SnapshotCallback snapCb) {
    m_onStart = startCb;
    m_onStop = stopCb;
    m_onListSources = listCb;
    m_onStatus = statusCb;
    m_onSplit = splitCb;
    m_onSnapshot = snapCb; // NEW
}

void CommandListener::listenLoop() {
    while (m_isRunning) {
        int clientSock = accept(m_serverSocket, nullptr, nullptr);
        
        if (clientSock < 0) {
            if (m_isRunning) perror("[IPC] Accept failed");
            continue;
        }

        char buffer[1024] = {0};
        int bytesRead = read(clientSock, buffer, 1024);
        
        if (bytesRead > 0) {
            std::string msg(buffer, bytesRead);
            processMessage(msg, clientSock); 
        }

        close(clientSock);
    }
}

void CommandListener::processMessage(const std::string& jsonStr, int clientSock) {
    try {
        auto j = json::parse(jsonStr);
        std::string cmd = j.value("command", "");
        json response_payload;

        if (cmd == "start" && m_onStart) {
            std::string filename = j.value("filename", "default.mov");
            std::string source = j.value("source", "");
            
            if (source.empty()) {
                response_payload = {{"status", "error"}, {"message", "Source name required."}};
            } else {
                SPDLOG_INFO("[IPC] START: {} -> {}", source, filename);
                m_onStart(filename, source);
                response_payload = {{"status", "ok"}, {"action", "recording_initiated"}};
            }
        } 
        else if (cmd == "stop" && m_onStop) {
            std::string source = j.value("source", ""); 
            SPDLOG_INFO("[IPC] STOP: {}", source.empty() ? "ALL" : source);
            m_onStop(source);
            response_payload = {{"status", "ok"}, {"action", "recording_stopped"}};
        }
        else if (cmd == "listSources" && m_onListSources) {
            // SPDLOG_INFO("[IPC] LISTSOURCES"); // Commented out to reduce log spam
            std::vector<NDISource> sources = m_onListSources();
            response_payload = {{"status", "ok"}, {"sources", serialize_sources(sources)}};
        }
        else if (cmd == "status" && m_onStatus) {
            std::vector<std::string> states = m_onStatus(); 
            response_payload = {{"status", "ok"}, {"sessions", states}};
        }
        else if (cmd == "split" && m_onSplit) {
            std::string source = j.value("source", "");
            SPDLOG_INFO("[IPC] SPLIT: {}", source.empty() ? "ALL" : source);
            m_onSplit(source);
            response_payload = {{"status", "ok"}, {"action", "split_requested"}};
        }
        // --- NEW: Snapshot Command ---
        else if (cmd == "snapshot" && m_onSnapshot) {
            std::string source = j.value("source", "");
            int w = j.value("width", 320);
            int h = j.value("height", 180);

            if (source.empty()) {
                response_payload = {{"status", "error"}, {"message", "Source name required for snapshot."}};
            } else {
                // Call the handler to get the Base64 string
                std::string b64Image = m_onSnapshot(source, w, h);
                if (!b64Image.empty()) {
                    response_payload = {{"status", "ok"}, {"image_base64", b64Image}};
                } else {
                    response_payload = {{"status", "error"}, {"message", "Failed to capture snapshot (source offline?)"}};
                }
            }
        }
        else {
            response_payload = {{"status", "error"}, {"message", "Unknown command"}};
            SPDLOG_ERROR("[IPC] Unknown command: {}", cmd);
        }
        
        std::string response = response_payload.dump();
        send(clientSock, response.c_str(), response.length(), 0);

    } catch (const std::exception& e) {
        SPDLOG_ERROR("[IPC] JSON Parse Error: {}", e.what());
        std::string error_response = R"({"status": "error", "message": "JSON_PARSE_ERROR"})";
        send(clientSock, error_response.c_str(), error_response.length(), 0);
    }
}