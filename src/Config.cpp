#include "Config.h"

namespace EPS360 {

static std::wstring ReadStr(HKEY hKey, const wchar_t* name, const std::wstring& def)
{
    wchar_t buf[1024] = {};
    DWORD   size = sizeof(buf), type = 0;
    if (RegQueryValueExW(hKey, name, nullptr, &type, (LPBYTE)buf, &size) == ERROR_SUCCESS
        && (type == REG_SZ || type == REG_EXPAND_SZ))
        return buf;
    return def;
}

static DWORD ReadDword(HKEY hKey, const wchar_t* name, DWORD def)
{
    DWORD val = 0, size = sizeof(DWORD), type = 0;
    if (RegQueryValueExW(hKey, name, nullptr, &type, (LPBYTE)&val, &size) == ERROR_SUCCESS
        && type == REG_DWORD)
        return val;
    return def;
}

Config Config::LoadFromRegistry()
{
    Config c;
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, REG_KEY, 0, KEY_READ, &hKey) == ERROR_SUCCESS)
    {
        c.logDirectory       = ReadStr  (hKey, L"LogDirectory",        c.logDirectory);
        c.scanDirectory      = ReadStr  (hKey, L"ScanDirectory",        c.scanDirectory);
        c.scanIntervalSec    = ReadDword(hKey, L"ScanIntervalSeconds",  c.scanIntervalSec);
        c.statusIntervalSec  = ReadDword(hKey, L"StatusIntervalSeconds",c.statusIntervalSec);
        c.definitionsVersion = ReadStr  (hKey, L"DefinitionsVersion",   c.definitionsVersion);
        c.productVersion     = ReadStr  (hKey, L"ProductVersion",        c.productVersion);
        c.licenseStatus           = ReadStr  (hKey, L"LicenseStatus",           c.licenseStatus);
        c.organizationName        = ReadStr  (hKey, L"OrganizationName",        c.organizationName);
        c.telemetryEndpoint       = ReadStr  (hKey, L"TelemetryEndpoint",       c.telemetryEndpoint);
        c.telemetryEnabled        = ReadDword(hKey, L"TelemetryEnabled",        c.telemetryEnabled ? 1 : 0) != 0;
        c.telemetryIntervalSec    = ReadDword(hKey, L"TelemetryIntervalSeconds",c.telemetryIntervalSec);
        c.metricsIntervalSec      = ReadDword(hKey, L"MetricsIntervalSeconds",  c.metricsIntervalSec);
        c.crashDumpDir            = ReadStr  (hKey, L"CrashDumpDirectory",      c.crashDumpDir);
        RegCloseKey(hKey);
    }
    return c;
}

void Config::EnsureRegistryDefaults()
{
    HKEY  hKey = nullptr;
    DWORD disp = 0;
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, REG_KEY, 0, nullptr,
                        REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr,
                        &hKey, &disp) != ERROR_SUCCESS)
        return;

    if (disp == REG_CREATED_NEW_KEY)
    {
        Config d;
        auto WS = [&](const wchar_t* n, const std::wstring& v) {
            RegSetValueExW(hKey, n, 0, REG_SZ,
                           (const BYTE*)v.c_str(),
                           (DWORD)((v.size() + 1) * sizeof(wchar_t)));
        };
        auto WD = [&](const wchar_t* n, DWORD v) {
            RegSetValueExW(hKey, n, 0, REG_DWORD, (const BYTE*)&v, sizeof(DWORD));
        };
        WS(L"LogDirectory",         d.logDirectory);
        WS(L"ScanDirectory",        d.scanDirectory);
        WD(L"ScanIntervalSeconds",  d.scanIntervalSec);
        WD(L"StatusIntervalSeconds",d.statusIntervalSec);
        WS(L"DefinitionsVersion",   d.definitionsVersion);
        WS(L"ProductVersion",       d.productVersion);
        WS(L"LicenseStatus",           d.licenseStatus);
        WS(L"OrganizationName",        d.organizationName);
        WS(L"TelemetryEndpoint",       d.telemetryEndpoint);
        WD(L"TelemetryEnabled",        d.telemetryEnabled ? 1 : 0);
        WD(L"TelemetryIntervalSeconds",d.telemetryIntervalSec);
        WD(L"MetricsIntervalSeconds",  d.metricsIntervalSec);
        WS(L"CrashDumpDirectory",      d.crashDumpDir);
    }
    RegCloseKey(hKey);
}

} // namespace EPS360
