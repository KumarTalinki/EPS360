#include "AppLogger.h"
#include <iomanip>
#include <sstream>

namespace EPS360 {

// ── Internal helpers ────────────────────────────────────────────────────────

static std::string ToUtf8(const std::wstring& ws)
{
    if (ws.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), -1, &s[0], len, nullptr, nullptr);
    return s;
}

// ── Utilities ──────────────────────────────────────────────────────────────

std::wstring GetTimestamp()
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    std::wostringstream ss;
    ss << st.wYear << L"-"
       << std::setfill(L'0') << std::setw(2) << st.wMonth  << L"-"
       << std::setw(2) << st.wDay    << L" "
       << std::setw(2) << st.wHour   << L":"
       << std::setw(2) << st.wMinute << L":"
       << std::setw(2) << st.wSecond << L"."
       << std::setw(3) << st.wMilliseconds;
    return ss.str();
}

std::wstring GetMachineName()
{
    wchar_t buf[MAX_COMPUTERNAME_LENGTH + 1] = {};
    DWORD   size = MAX_COMPUTERNAME_LENGTH + 1;
    GetComputerNameW(buf, &size);
    return buf;
}

std::wstring GetCurrentUser()
{
    wchar_t buf[256] = {};
    DWORD   size = 256;
    GetUserNameW(buf, &size);
    return buf;
}

// ── AppLogger ──────────────────────────────────────────────────────────────

void AppLogger::Initialize(const std::filesystem::path& logDir,
                            const std::wstring& productVersion,
                            const std::wstring& orgName)
{
    std::error_code ec;
    std::filesystem::create_directories(logDir, ec);

    m_file.open(logDir / L"application.log", std::ios::app);

    // Register event source. Without a message DLL the viewer shows a
    // fallback message, but the event is still recorded and queryable.
    m_hEvt = RegisterEventSourceW(nullptr, L"EPS360");

    Info(L"========================================");
    Info(L"EPS360 v" + productVersion + L" starting up");
    Info(L"Organization : " + orgName);
    Info(L"Machine      : " + GetMachineName());
    Info(L"User         : " + GetCurrentUser());
    Info(L"Log directory: " + logDir.wstring());
    Info(L"========================================");
}

void AppLogger::Shutdown()
{
    Info(L"EPS360 shutting down gracefully");
    if (m_hEvt) {
        DeregisterEventSource(m_hEvt);
        m_hEvt = nullptr;
    }
    if (m_file.is_open())
        m_file.close();
}

void AppLogger::Info   (const std::wstring& msg) { Write(L"INFO   ", msg); }
void AppLogger::Warning(const std::wstring& msg) { Write(L"WARNING", msg); ToEventLog(EVENTLOG_WARNING_TYPE,     msg); }
void AppLogger::Error  (const std::wstring& msg) { Write(L"ERROR  ", msg); ToEventLog(EVENTLOG_ERROR_TYPE,       msg); }

void AppLogger::Write(const wchar_t* level, const std::wstring& msg)
{
    std::wstring wline = L"[" + GetTimestamp() + L"] [" + level + L"] " + msg + L"\n";
    std::string  line  = ToUtf8(wline);
    std::lock_guard<std::mutex> lk(m_mtx);
    if (m_file.is_open()) {
        m_file << line;
        m_file.flush();
    }
    OutputDebugStringW(wline.c_str());
}

void AppLogger::ToEventLog(WORD type, const std::wstring& msg)
{
    if (!m_hEvt) return;
    const wchar_t* strings[1] = { msg.c_str() };
    ReportEventW(m_hEvt, type, 0, 1000, nullptr, 1, 0, strings, nullptr);
}

// ── DetectionLogger ────────────────────────────────────────────────────────

void DetectionLogger::Open(const std::filesystem::path& path,
                            const std::wstring& feature,
                            const std::wstring& machine,
                            const std::wstring& user)
{
    m_feature = feature;
    m_machine = machine;
    m_user    = user;
    m_file.open(path, std::ios::app);
}

void DetectionLogger::Log(const std::wstring& severity, const std::wstring& details)
{
    if (!m_file.is_open()) return;

    // [TIMESTAMP] [MACHINE] [USER] [FEATURE] [SEVERITY] details
    std::wstring wline =
        L"[" + GetTimestamp() + L"] "
        L"[" + m_machine      + L"] "
        L"[" + m_user         + L"] "
        L"[" + m_feature      + L"] "
        L"[" + severity       + L"] "
        + details + L"\n";
    std::string line = ToUtf8(wline);

    std::lock_guard<std::mutex> lk(m_mtx);
    m_file << line;
    m_file.flush();
}

} // namespace EPS360
