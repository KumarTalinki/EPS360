#include "TelemetryEngine.h"
#include "CrashHandler.h"
#include <Psapi.h>
#include <TlHelp32.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <vector>
#include <algorithm>
#include <cctype>
#include <cstdio>

namespace EPS360 {

// ── ASCII helpers ─────────────────────────────────────────────────────────────

// Narrow-cast wide string to ASCII; non-ASCII chars become '?'.
static std::string WtoA(const wchar_t* w)
{
    if (!w) return {};
    std::string s;
    for (; *w; ++w)
        s += (*w < 128) ? static_cast<char>(*w) : '?';
    return s;
}

static std::string WtoA(const std::wstring& w) { return WtoA(w.c_str()); }

// ── Member mock-post helpers ──────────────────────────────────────────────────
// Print the telemetry payload to stdout AND write it to the application log.

HttpClient::Response TelemetryEngine::MockPost(const std::wstring& url,
                                                const std::string&  json)
{
    // Extract the path suffix (after last '/') for a compact log label
    size_t slash = url.rfind(L'/');
    std::wstring path = (slash != std::wstring::npos) ? url.substr(slash) : url;

    printf("\n  +-- TELEMETRY POST %s\n  %s\n  +--\n\n",
           WtoA(path).c_str(), json.c_str());

    // Mirror to the application log (JSON is ASCII so wstring conversion is safe)
    m_log->Info(L"[TELEMETRY" + path + L"] " + std::wstring(json.begin(), json.end()));

    HttpClient::Response r;
    r.success = true;
    r.status  = 200;
    return r;
}

HttpClient::Response TelemetryEngine::MockPostBinary(const std::wstring& url,
                                                      uintmax_t           byteCount)
{
    size_t slash = url.rfind(L'/');
    std::wstring path = (slash != std::wstring::npos) ? url.substr(slash) : url;

    printf("\n  +-- TELEMETRY POST %s  [binary %llu bytes] --\n\n",
           WtoA(path).c_str(), (unsigned long long)byteCount);

    m_log->Info(L"[TELEMETRY" + path + L"] binary upload " +
                std::to_wstring(byteCount) + L" bytes");

    HttpClient::Response r;
    r.success = true;
    r.status  = 200;
    return r;
}

// ── Public static helpers ─────────────────────────────────────────────────────

std::string TelemetryEngine::EscapeJson(const std::string& s)
{
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:   out += c;      break;
        }
    }
    return out;
}

std::string TelemetryEngine::IsoTimestamp()
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    char buf[32];
    _snprintf_s(buf, sizeof(buf), _TRUNCATE, "%04d-%02d-%02dT%02d:%02d:%02d",
                st.wYear, st.wMonth, st.wDay,
                st.wHour, st.wMinute, st.wSecond);
    return buf;
}

std::string TelemetryEngine::RecordTimestamp(DWORD unixSecs)
{
    FILETIME ft;
    LONGLONG raw = Int32x32To64((LONGLONG)unixSecs, 10000000) + 116444736000000000LL;
    ft.dwLowDateTime  = (DWORD)(raw);
    ft.dwHighDateTime = (DWORD)(raw >> 32);
    SYSTEMTIME st;
    FileTimeToSystemTime(&ft, &st);
    char buf[32];
    _snprintf_s(buf, sizeof(buf), _TRUNCATE, "%04d-%02d-%02dT%02d:%02d:%02d",
                st.wYear, st.wMonth, st.wDay,
                st.wHour, st.wMinute, st.wSecond);
    return buf;
}

// ── Event log record helpers ──────────────────────────────────────────────────

TelemetryEngine::RecordStrings TelemetryEngine::GetStrings(const EVENTLOGRECORD* rec)
{
    RecordStrings result;
    if (rec->NumStrings == 0) return result;

    const wchar_t* p = reinterpret_cast<const wchar_t*>(
        reinterpret_cast<const BYTE*>(rec) + rec->StringOffset);

    for (WORD i = 0; i < rec->NumStrings; ++i) {
        result.push_back(WtoA(p));
        p += wcslen(p) + 1;
    }
    return result;
}

static std::string ToLower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c){ return static_cast<char>(std::tolower(c)); });
    return s;
}

bool TelemetryEngine::ContainsEps360(const RecordStrings& strs)
{
    for (const auto& s : strs)
        if (ToLower(s).find("eps360") != std::string::npos)
            return true;
    return false;
}

bool TelemetryEngine::ContainsEps360(const char* src)
{
    if (!src) return false;
    return ToLower(src).find("eps360") != std::string::npos;
}

// ── System info ───────────────────────────────────────────────────────────────

static std::string GetOsVersion()
{
    HKEY hKey = nullptr;
    std::string name, build;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                       L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
                       0, KEY_READ, &hKey) == ERROR_SUCCESS)
    {
        wchar_t buf[256] = {};
        DWORD   sz = sizeof(buf);
        if (RegQueryValueExW(hKey, L"ProductName", nullptr, nullptr,
                              (LPBYTE)buf, &sz) == ERROR_SUCCESS) name = WtoA(buf);
        sz = sizeof(buf);
        if (RegQueryValueExW(hKey, L"CurrentBuildNumber", nullptr, nullptr,
                              (LPBYTE)buf, &sz) == ERROR_SUCCESS) build = WtoA(buf);
        RegCloseKey(hKey);
    }
    return name.empty() ? "Windows" : (name + " build " + build);
}

static std::string GetArchitecture()
{
    SYSTEM_INFO si = {};
    GetNativeSystemInfo(&si);
    switch (si.wProcessorArchitecture) {
        case PROCESSOR_ARCHITECTURE_AMD64: return "x64";
        case PROCESSOR_ARCHITECTURE_ARM64: return "ARM64";
        case PROCESSOR_ARCHITECTURE_INTEL: return "x86";
        default:                           return "unknown";
    }
}

static std::string GetTotalRamMB()
{
    MEMORYSTATUSEX ms = { sizeof(ms) };
    GlobalMemoryStatusEx(&ms);
    return std::to_string(ms.ullTotalPhys / (1024 * 1024)) + " MB";
}

// ── Lifecycle ─────────────────────────────────────────────────────────────────

void TelemetryEngine::Start(const Config& cfg, AppLogger* log)
{
    m_cfg  = cfg;
    m_log  = log;
    m_log->Info(L"[TELEMETRY] Engine starting - endpoint: " + cfg.telemetryEndpoint);
    m_thread = std::thread(&TelemetryEngine::Run, this);
}

void TelemetryEngine::Stop()
{
    m_stop.store(true);
    if (m_thread.joinable())
        m_thread.join();
    m_log->Info(L"[TELEMETRY] Engine stopped.");
}

void TelemetryEngine::Run()
{
    if (!m_cfg.telemetryEnabled) {
        m_log->Info(L"[TELEMETRY] Disabled in config - engine idle.");
        return;
    }

    m_startTick = GetTickCount64();

    // Record CPU baseline before any work so the first metrics sample is accurate.
    {
        FILETIME c, e, k, u;
        GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
        ULARGE_INTEGER ki, ui;
        ki.LowPart = k.dwLowDateTime; ki.HighPart = k.dwHighDateTime;
        ui.LowPart = u.dwLowDateTime; ui.HighPart = u.dwHighDateTime;
        m_lastCpuTime     = ki.QuadPart + ui.QuadPart;
        m_lastMetricsTick = m_startTick;
    }

    SendStartupTelemetry();
    SendPendingCrashDumps();

    DWORD evtIntervalMs     = m_cfg.telemetryIntervalSec * 1000;
    DWORD metricsIntervalMs = m_cfg.metricsIntervalSec   * 1000;
    DWORD evtElapsed        = 0;
    DWORD metricsElapsed    = 0;

    while (!m_stop.load()) {
        Sleep(500);
        evtElapsed     += 500;
        metricsElapsed += 500;

        if (metricsElapsed >= metricsIntervalMs) {
            metricsElapsed = 0;
            CollectAndSendMetrics();
        }
        if (evtElapsed >= evtIntervalMs) {
            evtElapsed = 0;
            CheckEventLogs();
        }
    }
}

// ── Startup telemetry ─────────────────────────────────────────────────────────

void TelemetryEngine::SendStartupTelemetry()
{
    std::string machine = WtoA(GetMachineName());
    std::string user    = WtoA(GetCurrentUser());

    std::ostringstream json;
    json << "{"
         << "\"event\":\"startup\","
         << "\"timestamp\":\"" << IsoTimestamp() << "\","
         << "\"product\":{"
         <<   "\"name\":\"EPS360\","
         <<   "\"version\":\""      << EscapeJson(WtoA(m_cfg.productVersion))     << "\","
         <<   "\"definitions\":\""  << EscapeJson(WtoA(m_cfg.definitionsVersion)) << "\","
         <<   "\"license\":\""      << EscapeJson(WtoA(m_cfg.licenseStatus))      << "\","
         <<   "\"organization\":\"" << EscapeJson(WtoA(m_cfg.organizationName))   << "\""
         << "},"
         << "\"system\":{"
         <<   "\"hostname\":\"" << EscapeJson(machine)          << "\","
         <<   "\"user\":\""     << EscapeJson(user)             << "\","
         <<   "\"os\":\""       << EscapeJson(GetOsVersion())   << "\","
         <<   "\"arch\":\""     << GetArchitecture()            << "\","
         <<   "\"ram\":\""      << GetTotalRamMB()              << "\""
         << "}"
         << "}";

    m_log->Info(L"[TELEMETRY] Sending startup telemetry...");
    // [MOCK] auto resp = m_http.PostJson(m_cfg.telemetryEndpoint + L"/startup", json.str());
    auto resp = MockPost(m_cfg.telemetryEndpoint + L"/startup", json.str());

    if (resp.success)
        m_log->Info(L"[TELEMETRY] Startup telemetry accepted (HTTP "
                    + std::to_wstring(resp.status) + L")");
    else
        m_log->Warning(L"[TELEMETRY] Startup telemetry failed: " + resp.errorMsg);
}

// ── Crash dump reporting ──────────────────────────────────────────────────────

void TelemetryEngine::SendPendingCrashDumps()
{
    const std::wstring& dumpDir = CrashHandler::DumpDir();
    if (dumpDir.empty()) return;

    std::error_code ec;
    if (!std::filesystem::exists(dumpDir, ec)) {
        m_log->Info(L"[TELEMETRY] No crash dump directory found - no prior crashes.");
        return;
    }

    static constexpr uintmax_t kMaxDumpBytes = 50ULL * 1024 * 1024;

    int sent = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dumpDir, ec)) {
        if (m_stop.load()) break;
        if (!entry.is_regular_file(ec)) continue;
        if (entry.path().extension() != L".dmp") continue;

        std::wstring dumpName = entry.path().filename().wstring();
        auto fileSize = entry.file_size(ec);

        if (fileSize > kMaxDumpBytes) {
            m_log->Warning(L"[TELEMETRY] Crash dump too large to send ("
                           + std::to_wstring(fileSize / 1024) + L" KB), skipping: " + dumpName);
            continue;
        }

        m_log->Info(L"[TELEMETRY] Sending crash dump: " + dumpName
                    + L" (" + std::to_wstring(fileSize / 1024) + L" KB)");

        // [MOCK] m_http.PostBinary(m_cfg.telemetryEndpoint + L"/crashdump", ...);
        MockPostBinary(m_cfg.telemetryEndpoint + L"/crashdump", fileSize);

        std::ostringstream summary;
        summary << "{"
                << "\"event\":\"crash_dump\","
                << "\"timestamp\":\""       << IsoTimestamp()                         << "\","
                << "\"dump_file\":\""       << EscapeJson(WtoA(dumpName))             << "\","
                << "\"dump_size_bytes\":"   << fileSize                               << ","
                << "\"product_version\":\"" << EscapeJson(WtoA(m_cfg.productVersion)) << "\","
                << "\"hostname\":\""        << EscapeJson(WtoA(GetMachineName()))     << "\""
                << "}";

        // [MOCK] auto sumResp = m_http.PostJson(...);
        auto sumResp = MockPost(m_cfg.telemetryEndpoint + L"/crashdump/summary", summary.str());

        std::filesystem::path sentPath = entry.path();
        sentPath += L".sent";
        std::filesystem::rename(entry.path(), sentPath, ec);

        if (sumResp.success)
            m_log->Info(L"[TELEMETRY] Crash dump reported and marked sent: "
                        + sentPath.filename().wstring());
        else
            m_log->Warning(L"[TELEMETRY] Crash dump summary failed; renamed to avoid re-send.");
        ++sent;
    }

    m_log->Info(sent > 0
        ? L"[TELEMETRY] Reported " + std::to_wstring(sent) + L" pending crash dump(s)."
        : L"[TELEMETRY] No pending crash dumps found.");
}

// ── Process metrics ───────────────────────────────────────────────────────────

void TelemetryEngine::CollectAndSendMetrics()
{
    // --- Memory ---
    PROCESS_MEMORY_COUNTERS_EX pmc = { sizeof(pmc) };
    GetProcessMemoryInfo(GetCurrentProcess(),
                         reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc),
                         sizeof(pmc));
    ULONGLONG workingSetKB = pmc.WorkingSetSize / 1024;
    ULONGLONG privateKB    = pmc.PrivateUsage   / 1024;

    // --- CPU % since last sample ---
    FILETIME createFT, exitFT, kernelFT, userFT;
    GetProcessTimes(GetCurrentProcess(), &createFT, &exitFT, &kernelFT, &userFT);
    ULARGE_INTEGER k, u;
    k.LowPart  = kernelFT.dwLowDateTime; k.HighPart = kernelFT.dwHighDateTime;
    u.LowPart  = userFT.dwLowDateTime;   u.HighPart = userFT.dwHighDateTime;
    ULONGLONG cpuNow  = k.QuadPart + u.QuadPart;
    ULONGLONG tickNow = GetTickCount64();

    double cpuPct = 0.0;
    if (m_lastMetricsTick > 0 && tickNow > m_lastMetricsTick) {
        SYSTEM_INFO si = {};
        GetNativeSystemInfo(&si);
        ULONGLONG wallDelta100ns = (tickNow - m_lastMetricsTick) * 10000ULL;
        ULONGLONG cpuDelta       = cpuNow - m_lastCpuTime;
        cpuPct = 100.0 * (double)cpuDelta /
                         (double)(wallDelta100ns * si.dwNumberOfProcessors);
        if (cpuPct > 100.0) cpuPct = 100.0;
    }
    m_lastCpuTime     = cpuNow;
    m_lastMetricsTick = tickNow;

    // --- Uptime ---
    DWORD uptimeSec = (DWORD)((tickNow - m_startTick) / 1000);

    // --- Thread count ---
    DWORD threadCount = 0;
    {
        HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (hSnap != INVALID_HANDLE_VALUE) {
            THREADENTRY32 te = { sizeof(te) };
            DWORD pid = GetCurrentProcessId();
            if (Thread32First(hSnap, &te)) {
                do { if (te.th32OwnerProcessID == pid) ++threadCount; }
                while (Thread32Next(hSnap, &te));
            }
            CloseHandle(hSnap);
        }
    }

    // --- Build JSON ---
    char cpuBuf[16];
    _snprintf_s(cpuBuf, sizeof(cpuBuf), _TRUNCATE, "%.2f", cpuPct);

    std::ostringstream json;
    json << "{"
         << "\"event\":\"process_metrics\","
         << "\"timestamp\":\"" << IsoTimestamp() << "\","
         << "\"hostname\":\""  << EscapeJson(WtoA(GetMachineName())) << "\","
         << "\"product_version\":\"" << EscapeJson(WtoA(m_cfg.productVersion)) << "\","
         << "\"process_id\":"  << GetCurrentProcessId() << ","
         << "\"uptime_sec\":"  << uptimeSec << ","
         << "\"memory\":{"
         <<   "\"working_set_kb\":"  << workingSetKB       << ","
         <<   "\"private_bytes_kb\":" << privateKB          << ","
         <<   "\"page_faults\":"     << pmc.PageFaultCount
         << "},"
         << "\"cpu_percent\":"  << cpuBuf << ","
         << "\"thread_count\":" << threadCount
         << "}";

    m_log->Info(L"[TELEMETRY] Collecting process metrics...");
    // [MOCK] auto resp = m_http.PostJson(m_cfg.telemetryEndpoint + L"/metrics", json.str());
    MockPost(m_cfg.telemetryEndpoint + L"/metrics", json.str());
}

// ── Simulated event reporting ─────────────────────────────────────────────────

void TelemetryEngine::ReportException(const std::string& exType,
                                       const std::string& location,
                                       const std::string& message)
{
    std::ostringstream json;
    json << "{"
         << "\"event\":\"exception\","
         << "\"timestamp\":\"" << IsoTimestamp() << "\","
         << "\"hostname\":\""  << EscapeJson(WtoA(GetMachineName())) << "\","
         << "\"product_version\":\"" << EscapeJson(WtoA(m_cfg.productVersion)) << "\","
         << "\"exception_type\":\"" << EscapeJson(exType)   << "\","
         << "\"location\":\""       << EscapeJson(location) << "\","
         << "\"message\":\""        << EscapeJson(message)  << "\","
         << "\"thread_id\":"        << GetCurrentThreadId()
         << "}";

    m_log->Info(L"[TELEMETRY] Sending exception telemetry...");
    // [MOCK] auto resp = m_http.PostJson(m_cfg.telemetryEndpoint + L"/exception", json.str());
    MockPost(m_cfg.telemetryEndpoint + L"/exception", json.str());
    m_log->Info(L"[TELEMETRY] Exception telemetry sent.");
}

void TelemetryEngine::ReportLogicError(const std::string& component,
                                        const std::string& detail)
{
    std::ostringstream json;
    json << "{"
         << "\"event\":\"logic_error\","
         << "\"timestamp\":\"" << IsoTimestamp() << "\","
         << "\"hostname\":\""  << EscapeJson(WtoA(GetMachineName())) << "\","
         << "\"product_version\":\"" << EscapeJson(WtoA(m_cfg.productVersion)) << "\","
         << "\"component\":\"" << EscapeJson(component) << "\","
         << "\"detail\":\""    << EscapeJson(detail)    << "\","
         << "\"severity\":\"medium\""
         << "}";

    m_log->Info(L"[TELEMETRY] Sending logic error telemetry...");
    // [MOCK] auto resp = m_http.PostJson(m_cfg.telemetryEndpoint + L"/error", json.str());
    MockPost(m_cfg.telemetryEndpoint + L"/error", json.str());
    m_log->Info(L"[TELEMETRY] Logic error telemetry sent.");
}

void TelemetryEngine::ReportUpdateError(const std::string& errorCode,
                                         const std::string& detail)
{
    std::ostringstream json;
    json << "{"
         << "\"event\":\"update_error\","
         << "\"timestamp\":\"" << IsoTimestamp() << "\","
         << "\"hostname\":\""  << EscapeJson(WtoA(GetMachineName())) << "\","
         << "\"product_version\":\""    << EscapeJson(WtoA(m_cfg.productVersion))     << "\","
         << "\"definitions_version\":\"" << EscapeJson(WtoA(m_cfg.definitionsVersion)) << "\","
         << "\"error_code\":\""  << EscapeJson(errorCode) << "\","
         << "\"detail\":\""      << EscapeJson(detail)    << "\","
         << "\"retry_count\":3"
         << "}";

    m_log->Info(L"[TELEMETRY] Sending update error telemetry...");
    // [MOCK] auto resp = m_http.PostJson(m_cfg.telemetryEndpoint + L"/update-error", json.str());
    MockPost(m_cfg.telemetryEndpoint + L"/update-error", json.str());
    m_log->Info(L"[TELEMETRY] Update error telemetry sent.");
}

// ── Event log monitoring ──────────────────────────────────────────────────────

static DWORD ComputeCutoff24h()
{
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULONGLONG now  = ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    ULONGLONG unix = (now / 10000000ULL) - 116444736ULL;
    return (DWORD)(unix > 86400 ? unix - 86400 : 0);
}

static bool ReadLogChannel(
    const wchar_t*           logName,
    const char*              channel,
    DWORD&                   lastRecordId,
    const std::atomic<bool>& stop,
    std::function<bool(const EVENTLOGRECORD*, const char*,
                       const TelemetryEngine::RecordStrings&)> filterFn,
    std::function<std::string(const EVENTLOGRECORD*, const char*,
                              const TelemetryEngine::RecordStrings&)> extraFn,
    std::vector<std::string>& out)
{
    HANDLE hLog = OpenEventLogW(nullptr, logName);
    if (!hLog) return false;

    DWORD cutoff  = (lastRecordId == 0) ? ComputeCutoff24h() : 0;
    DWORD newHigh = lastRecordId;
    bool  done    = false;

    constexpr DWORD kBufSize = 64 * 1024;
    std::vector<BYTE> buf(kBufSize);

    while (!done && !stop.load()) {
        DWORD read = 0, needed = 0;
        if (!ReadEventLogW(hLog,
                            EVENTLOG_SEQUENTIAL_READ | EVENTLOG_BACKWARDS_READ,
                            0, buf.data(), kBufSize, &read, &needed))
        {
            DWORD err = GetLastError();
            if (err != ERROR_HANDLE_EOF && needed > 0) {
                buf.resize(needed);
                continue;
            }
            break;
        }

        DWORD offset = 0;
        while (offset < read && !done && !stop.load()) {
            auto* rec = reinterpret_cast<EVENTLOGRECORD*>(buf.data() + offset);

            if (lastRecordId > 0 && rec->RecordNumber <= lastRecordId) {
                done = true; break;
            }
            if (lastRecordId == 0 && cutoff > 0 && rec->TimeGenerated < cutoff) {
                done = true; break;
            }

            if (rec->RecordNumber > newHigh)
                newHigh = rec->RecordNumber;

            const wchar_t* srcW = reinterpret_cast<const wchar_t*>(
                reinterpret_cast<const BYTE*>(rec) + sizeof(EVENTLOGRECORD));
            std::string src;
            for (const wchar_t* p = srcW; *p; ++p)
                src += (*p < 128) ? static_cast<char>(*p) : '?';

            auto strs = TelemetryEngine::GetStrings(rec);

            if (filterFn(rec, src.c_str(), strs)) {
                const char* typeStr =
                    (rec->EventType == EVENTLOG_ERROR_TYPE)    ? "error"         :
                    (rec->EventType == EVENTLOG_WARNING_TYPE)   ? "warning"       :
                    (rec->EventType == EVENTLOG_AUDIT_SUCCESS)  ? "audit_success" :
                    (rec->EventType == EVENTLOG_AUDIT_FAILURE)  ? "audit_failure" :
                                                                  "information";

                std::string extra = extraFn(rec, src.c_str(), strs);

                std::ostringstream ev;
                ev << "{"
                   << "\"log_channel\":\""  << channel                                   << "\","
                   << "\"record_id\":"       << rec->RecordNumber                         << ","
                   << "\"type\":\""          << typeStr                                   << "\","
                   << "\"event_id\":"        << (rec->EventID & 0xFFFF)                   << ","
                   << "\"source\":\""        << TelemetryEngine::EscapeJson(src)          << "\","
                   << "\"timestamp\":\""     << TelemetryEngine::RecordTimestamp(rec->TimeGenerated) << "\""
                   << extra
                   << "}";
                out.push_back(ev.str());
            }

            offset += rec->Length;
        }
    }

    CloseEventLog(hLog);
    lastRecordId = newHigh;
    return true;
}

// ── Application log ───────────────────────────────────────────────────────────

void TelemetryEngine::ScanApplicationLog(std::vector<std::string>& out)
{
    auto filter = [](const EVENTLOGRECORD* rec, const char* src,
                     const RecordStrings& strs) -> bool
    {
        bool isErrWarn = (rec->EventType == EVENTLOG_ERROR_TYPE ||
                          rec->EventType == EVENTLOG_WARNING_TYPE);
        if (ContainsEps360(src) && isErrWarn) return true;

        WORD evId = (WORD)(rec->EventID & 0xFFFF);
        if ((evId == 1000 || evId == 1001) && ContainsEps360(strs)) return true;

        return false;
    };

    auto extra = [](const EVENTLOGRECORD* /*rec*/, const char* /*src*/,
                    const RecordStrings& strs) -> std::string
    {
        if (!strs.empty())
            return ",\"detail\":\"" + EscapeJson(strs[0]) + "\"";
        return {};
    };

    if (!ReadLogChannel(L"Application", "application",
                        m_lastRecordApp, m_stop, filter, extra, out))
        m_log->Warning(L"[TELEMETRY] Could not open Application event log.");
}

// ── Security log ──────────────────────────────────────────────────────────────

void TelemetryEngine::ScanSecurityLog(std::vector<std::string>& out)
{
    auto filter = [](const EVENTLOGRECORD* rec, const char* /*src*/,
                     const RecordStrings& strs) -> bool
    {
        WORD evId = (WORD)(rec->EventID & 0xFFFF);
        if (evId != 4688 && evId != 4689) return false;
        if (strs.size() > 5 && ContainsEps360(strs[5].c_str())) return true;
        return ContainsEps360(strs);
    };

    auto extra = [](const EVENTLOGRECORD* rec, const char* /*src*/,
                    const RecordStrings& strs) -> std::string
    {
        WORD evId = (WORD)(rec->EventID & 0xFFFF);
        std::string action = (evId == 4688) ? "process_create" : "process_terminate";
        std::ostringstream s;
        s << ",\"action\":\"" << action << "\"";
        if (strs.size() > 5)
            s << ",\"process_name\":\"" << EscapeJson(strs[5]) << "\"";
        return s.str();
    };

    if (!ReadLogChannel(L"Security", "security",
                        m_lastRecordSec, m_stop, filter, extra, out))
        m_log->Info(L"[TELEMETRY] Security event log not accessible (elevation required - skipping).");
}

// ── System log ────────────────────────────────────────────────────────────────

void TelemetryEngine::ScanSystemLog(std::vector<std::string>& out)
{
    static const WORD kScmEvents[] = { 7034, 7035, 7036, 7040, 7045 };

    auto filter = [](const EVENTLOGRECORD* rec, const char* /*src*/,
                     const RecordStrings& strs) -> bool
    {
        WORD evId = (WORD)(rec->EventID & 0xFFFF);
        bool isScm = false;
        for (WORD e : kScmEvents) { if (evId == e) { isScm = true; break; } }
        return isScm && ContainsEps360(strs);
    };

    auto extra = [](const EVENTLOGRECORD* rec, const char* /*src*/,
                    const RecordStrings& strs) -> std::string
    {
        WORD evId = (WORD)(rec->EventID & 0xFFFF);
        const char* meaning =
            evId == 7034 ? "service_crashed"            :
            evId == 7035 ? "service_control_request"    :
            evId == 7036 ? "service_state_changed"      :
            evId == 7040 ? "service_start_type_changed" :
                           "service_installed";
        std::ostringstream s;
        s << ",\"scm_event\":\"" << meaning << "\"";
        if (!strs.empty())
            s << ",\"service_name\":\"" << EscapeJson(strs[0]) << "\"";
        return s.str();
    };

    if (!ReadLogChannel(L"System", "system",
                        m_lastRecordSys, m_stop, filter, extra, out))
        m_log->Warning(L"[TELEMETRY] Could not open System event log.");
}

// ── Combined check ────────────────────────────────────────────────────────────

void TelemetryEngine::CheckEventLogs()
{
    m_log->Info(L"[TELEMETRY] Scanning event logs (Application, Security, System)...");

    std::vector<std::string> events;
    ScanApplicationLog(events);
    ScanSecurityLog(events);
    ScanSystemLog(events);

    if (events.empty()) {
        m_log->Info(L"[TELEMETRY] No new EPS360-related events found.");
        return;
    }

    m_log->Info(L"[TELEMETRY] Found " + std::to_wstring(events.size())
                + L" new EPS360 event(s) - sending to backend.");

    std::ostringstream payload;
    payload << "{"
            << "\"event\":\"eventlog_batch\","
            << "\"timestamp\":\""       << IsoTimestamp()                         << "\","
            << "\"hostname\":\""        << EscapeJson(WtoA(GetMachineName()))     << "\","
            << "\"product_version\":\"" << EscapeJson(WtoA(m_cfg.productVersion)) << "\","
            << "\"events\":[";
    for (size_t i = 0; i < events.size(); ++i) {
        if (i) payload << ",";
        payload << events[i];
    }
    payload << "]}";

    // [MOCK] auto resp = m_http.PostJson(m_cfg.telemetryEndpoint + L"/events", payload.str());
    auto resp = MockPost(m_cfg.telemetryEndpoint + L"/events", payload.str());

    if (resp.success)
        m_log->Info(L"[TELEMETRY] Event batch accepted (HTTP "
                    + std::to_wstring(resp.status) + L")");
    else
        m_log->Warning(L"[TELEMETRY] Event batch send failed: " + resp.errorMsg);
}

} // namespace EPS360
