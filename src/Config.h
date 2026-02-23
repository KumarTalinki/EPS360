#pragma once
#include <Windows.h>
#include <string>

namespace EPS360 {

struct Config {
    std::wstring logDirectory       = L"C:\\ProgramData\\EPS360\\Logs";
    std::wstring scanDirectory      = L"C:\\Users\\Public";
    DWORD        scanIntervalSec    = 30;    // base scan interval; engines randomize ±50%
    DWORD        statusIntervalSec  = 300;   // how often to log a health status line
    std::wstring definitionsVersion = L"2024.01.15.001";
    std::wstring productVersion     = L"1.0.0";
    std::wstring licenseStatus      = L"Active";
    std::wstring organizationName   = L"Acme Corporation";

    // Telemetry / crash reporting
    std::wstring telemetryEndpoint    = L"https://telemetry.eps360.example.com/api/v1";
    bool         telemetryEnabled     = true;
    DWORD        telemetryIntervalSec = 300;   // event log check period (seconds)
    DWORD        metricsIntervalSec   = 60;    // process metrics reporting period (seconds)
    std::wstring crashDumpDir         = L"C:\\ProgramData\\EPS360\\CrashDumps";

    static constexpr wchar_t REG_KEY[] = L"SOFTWARE\\EPS360";

    // Read config from HKLM\SOFTWARE\EPS360. Returns defaults for any missing values.
    static Config LoadFromRegistry();

    // Write default config values to the registry key if it doesn't exist yet.
    static void EnsureRegistryDefaults();
};

} // namespace EPS360
