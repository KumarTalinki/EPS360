#pragma once
#include "AppLogger.h"
#include "Config.h"
#include <atomic>
#include <thread>

namespace EPS360 {

// Firewall engine simulation.
// Continuously generates random inbound/outbound connection events and logs
// network threat detections to firewall_detections.log.
class FirewallEngine {
public:
    void Start(const Config& cfg, AppLogger* appLog, DetectionLogger* detLog);
    void Stop();
    int  DetectionCount() const { return m_detections.load(); }

private:
    void Run();

    Config           m_cfg;
    AppLogger*       m_appLog  = nullptr;
    DetectionLogger* m_detLog  = nullptr;
    std::atomic<bool> m_stop   {false};
    std::atomic<int>  m_detections {0};
    std::thread      m_thread;
};

} // namespace EPS360
