#pragma once
#include "AppLogger.h"
#include "Config.h"
#include <atomic>
#include <thread>

namespace EPS360 {

// Data Loss Prevention engine simulation.
// Enumerates files, performs dummy content classification, and logs random
// data exfiltration attempts to dlp_detections.log.
class DLPEngine {
public:
    void Start(const Config& cfg, AppLogger* appLog, DetectionLogger* detLog);
    void Stop();
    int  DetectionCount() const { return m_detections.load(); }

private:
    void Run();
    void InspectFile(const std::wstring& filePath);

    Config           m_cfg;
    AppLogger*       m_appLog  = nullptr;
    DetectionLogger* m_detLog  = nullptr;
    std::atomic<bool> m_stop   {false};
    std::atomic<int>  m_detections {0};
    std::thread      m_thread;
};

} // namespace EPS360
