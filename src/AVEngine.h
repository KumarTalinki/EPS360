#pragma once
#include "AppLogger.h"
#include "Config.h"
#include <atomic>
#include <thread>

namespace EPS360 {

// Antivirus engine simulation.
// Enumerates files in the configured scan directory, performs dummy signature
// matching, and logs random threat detections to av_detections.log.
class AVEngine {
public:
    void Start(const Config& cfg, AppLogger* appLog, DetectionLogger* detLog);
    void Stop();
    int  DetectionCount() const { return m_detections.load(); }

private:
    void Run();
    void ScanFile(const std::wstring& filePath);

    Config           m_cfg;
    AppLogger*       m_appLog  = nullptr;
    DetectionLogger* m_detLog  = nullptr;
    std::atomic<bool> m_stop   {false};
    std::atomic<int>  m_detections {0};
    std::thread      m_thread;
};

} // namespace EPS360
