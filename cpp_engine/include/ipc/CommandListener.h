#pragma once

#include <string>
#include <functional>
#include <thread>
#include <atomic>
#include <vector>
#include "ndi/NDIReader.h" 

class CommandListener {
public:
    CommandListener();
    ~CommandListener();

    bool start(int port);
    void stop();

    // --- Callbacks ---
    using StartCallback = std::function<void(std::string, std::string)>;
    using StopCallback = std::function<void(std::string)>;
    using ListSourcesCallback = std::function<std::vector<NDISource>()>;
    using StatusCallback = std::function<std::vector<std::string>()>;
    using SplitCallback = std::function<void(std::string)>;
    
    // NEW: Snapshot Callback
    // Returns Base64 JPEG string
    // Args: sourceName, width, height
    using SnapshotCallback = std::function<std::string(std::string, int, int)>;

    // UPDATED Signature
    void setCallbacks(StartCallback startCb, StopCallback stopCb, 
                      ListSourcesCallback listCb, StatusCallback statusCb,
                      SplitCallback splitCb, SnapshotCallback snapCb); 

private:
    int m_serverSocket = -1;
    std::atomic<bool> m_isRunning = false;
    std::thread m_thread;

    StartCallback m_onStart;
    StopCallback m_onStop;
    ListSourcesCallback m_onListSources; 
    StatusCallback m_onStatus; 
    SplitCallback m_onSplit;
    SnapshotCallback m_onSnapshot; // NEW

    void listenLoop();
    void processMessage(const std::string& jsonStr, int clientSock);
};