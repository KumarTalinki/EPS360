#pragma once
#include <Windows.h>
#include <string>
#include <fstream>
#include <mutex>
#include <filesystem>

namespace EPS360 {

// ── Utilities ──────────────────────────────────────────────────────────────

std::wstring GetTimestamp();       // "YYYY-MM-DD HH:MM:SS.mmm"
std::wstring GetMachineName();     // NetBIOS computer name
std::wstring GetCurrentUser();     // Currently logged-on user

// ── AppLogger ──────────────────────────────────────────────────────────────
// Writes application lifecycle events to:
//   <logDir>/application.log   (always)
//   Windows Application Event Log, source "EPS360"  (for warnings / errors)
class AppLogger {
public:
    void Initialize(const std::filesystem::path& logDir,
                    const std::wstring& productVersion,
                    const std::wstring& orgName);
    void Shutdown();

    void Info   (const std::wstring& msg);
    void Warning(const std::wstring& msg);
    void Error  (const std::wstring& msg);

private:
    void Write(const wchar_t* level, const std::wstring& msg);
    void ToEventLog(WORD type, const std::wstring& msg);

    std::ofstream m_file;
    std::mutex    m_mtx;
    HANDLE        m_hEvt = nullptr;
};

// ── DetectionLogger ────────────────────────────────────────────────────────
// Writes per-feature detection events to a dedicated log file.
// Log line format:
//   [TIMESTAMP] [MACHINE] [USER] [FEATURE] [SEVERITY] <details>
class DetectionLogger {
public:
    DetectionLogger() = default;

    void Open(const std::filesystem::path& path,
              const std::wstring& feature,
              const std::wstring& machine,
              const std::wstring& user);

    // severity: "CRITICAL" | "HIGH" | "MEDIUM" | "LOW" | "INFO"
    void Log(const std::wstring& severity, const std::wstring& details);

    bool IsOpen() const { return m_file.is_open(); }

private:
    std::wstring   m_feature;
    std::wstring   m_machine;
    std::wstring   m_user;
    std::ofstream m_file;
    std::mutex    m_mtx;
};

} // namespace EPS360
