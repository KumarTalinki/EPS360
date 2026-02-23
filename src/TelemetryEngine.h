#pragma once
#include "AppLogger.h"
#include "Config.h"
#include "HttpClient.h"
#include <Windows.h>
#include <atomic>
#include <string>
#include <thread>
#include <vector>

namespace EPS360 {

// TelemetryEngine - background telemetry reporter.
//
// On startup (once):
//   - POSTs product info + system info to <endpoint>/startup
//   - Scans the crash dump directory for pending .dmp files, POSTs each as
//     binary to <endpoint>/crashdump and a summary to <endpoint>/crashdump/summary,
//     then renames the file to .dmp.sent
//
// Periodically (every telemetryIntervalSec):
//   - Scans three Windows event log channels for EPS360-related events and
//     POSTs them as a batch to <endpoint>/events:
//       Application  - EPS360-sourced errors/warnings + crash events (App Error / WER)
//       Security     - Process create/terminate audit events (4688, 4689) for EPS360.exe
//       System       - Service Control Manager events (7034-7045) mentioning EPS360
//
// All HTTP failures are logged as warnings and are non-fatal.
// Security log access silently degrades if the process lacks SeSecurityPrivilege.
// All string handling treats content as ASCII for simplicity.
class TelemetryEngine {
public:
    void Start(const Config& cfg, AppLogger* log);
    void Stop();

    // Simulated event reporting (for interactive testing).
    // Each builds and prints the telemetry JSON payload that would be sent.
    void ReportException (const std::string& exType, const std::string& location,
                          const std::string& message);
    void ReportLogicError(const std::string& component, const std::string& detail);
    void ReportUpdateError(const std::string& errorCode, const std::string& detail);

    // Used by file-static ReadLogChannel helper in TelemetryEngine.cpp
    using RecordStrings = std::vector<std::string>;
    static RecordStrings GetStrings(const EVENTLOGRECORD* rec);
    static bool          ContainsEps360(const RecordStrings& strs);
    static bool          ContainsEps360(const char* src);
    static std::string   EscapeJson(const std::string& s);
    static std::string   IsoTimestamp();
    static std::string   RecordTimestamp(DWORD unixSecs);

private:
    void Run();
    void SendStartupTelemetry();
    void SendPendingCrashDumps();
    void CollectAndSendMetrics();
    void CheckEventLogs();

    void ScanApplicationLog(std::vector<std::string>& out);
    void ScanSecurityLog   (std::vector<std::string>& out);
    void ScanSystemLog     (std::vector<std::string>& out);

    // Prints + logs the telemetry payload and returns a simulated HTTP 200.
    HttpClient::Response MockPost(const std::wstring& url, const std::string& json);
    HttpClient::Response MockPostBinary(const std::wstring& url, uintmax_t byteCount);

    Config            m_cfg;
    AppLogger*        m_log    = nullptr;
    HttpClient        m_http;
    std::atomic<bool> m_stop   {false};
    std::thread       m_thread;

    // Highest record number sent per log channel (0 = not yet scanned)
    DWORD             m_lastRecordApp {0};
    DWORD             m_lastRecordSec {0};
    DWORD             m_lastRecordSys {0};

    // Process metrics CPU baseline
    ULONGLONG         m_startTick       {0};   // GetTickCount64() at engine start
    ULONGLONG         m_lastCpuTime     {0};   // kernel+user time at last sample (100-ns units)
    ULONGLONG         m_lastMetricsTick {0};   // GetTickCount64() at last CPU sample
};

} // namespace EPS360
