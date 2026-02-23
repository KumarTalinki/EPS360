// Tests for EPS360::Config default values and registry key constant.

#include <gtest/gtest.h>
#include "Config.h"

// ── Default values ────────────────────────────────────────────────────────────

TEST(ConfigDefaults, LogDirectory)
{
    EPS360::Config c;
    EXPECT_EQ(L"C:\\ProgramData\\EPS360\\Logs", c.logDirectory);
}

TEST(ConfigDefaults, ScanDirectory)
{
    EPS360::Config c;
    EXPECT_EQ(L"C:\\Users\\Public", c.scanDirectory);
}

TEST(ConfigDefaults, ScanIntervalSec)
{
    EPS360::Config c;
    EXPECT_EQ(30u, c.scanIntervalSec);
}

TEST(ConfigDefaults, StatusIntervalSec)
{
    EPS360::Config c;
    EXPECT_EQ(300u, c.statusIntervalSec);
}

TEST(ConfigDefaults, DefinitionsVersion)
{
    EPS360::Config c;
    EXPECT_EQ(L"2024.01.15.001", c.definitionsVersion);
}

TEST(ConfigDefaults, ProductVersion)
{
    EPS360::Config c;
    EXPECT_EQ(L"1.0.0", c.productVersion);
}

TEST(ConfigDefaults, LicenseStatus)
{
    EPS360::Config c;
    EXPECT_EQ(L"Active", c.licenseStatus);
}

TEST(ConfigDefaults, OrganizationName)
{
    EPS360::Config c;
    EXPECT_EQ(L"Acme Corporation", c.organizationName);
}

TEST(ConfigDefaults, TelemetryEnabled)
{
    EPS360::Config c;
    EXPECT_TRUE(c.telemetryEnabled);
}

TEST(ConfigDefaults, TelemetryIntervalSec)
{
    EPS360::Config c;
    EXPECT_EQ(300u, c.telemetryIntervalSec);
}

TEST(ConfigDefaults, MetricsIntervalSec)
{
    EPS360::Config c;
    EXPECT_EQ(60u, c.metricsIntervalSec);
}

TEST(ConfigDefaults, CrashDumpDir)
{
    EPS360::Config c;
    EXPECT_EQ(L"C:\\ProgramData\\EPS360\\CrashDumps", c.crashDumpDir);
}

TEST(ConfigDefaults, TelemetryEndpointIsHttps)
{
    EPS360::Config c;
    EXPECT_EQ(0u, c.telemetryEndpoint.find(L"https://"));
}

TEST(ConfigDefaults, TelemetryEndpointNonEmpty)
{
    EPS360::Config c;
    EXPECT_FALSE(c.telemetryEndpoint.empty());
}

// ── Registry key ──────────────────────────────────────────────────────────────

TEST(ConfigRegKey, Value)
{
    EXPECT_STREQ(L"SOFTWARE\\EPS360", EPS360::Config::REG_KEY);
}

TEST(ConfigRegKey, StartsWithSOFTWARE)
{
    std::wstring key = EPS360::Config::REG_KEY;
    EXPECT_EQ(0u, key.find(L"SOFTWARE\\"));
}

TEST(ConfigRegKey, ContainsEPS360)
{
    std::wstring key = EPS360::Config::REG_KEY;
    EXPECT_NE(std::wstring::npos, key.find(L"EPS360"));
}

// ── Sanity: independent default instances are equal ───────────────────────────

TEST(ConfigDefaults, TwoDefaultInstancesHaveSameValues)
{
    EPS360::Config a, b;
    EXPECT_EQ(a.logDirectory,        b.logDirectory);
    EXPECT_EQ(a.scanDirectory,       b.scanDirectory);
    EXPECT_EQ(a.scanIntervalSec,     b.scanIntervalSec);
    EXPECT_EQ(a.statusIntervalSec,   b.statusIntervalSec);
    EXPECT_EQ(a.telemetryEnabled,    b.telemetryEnabled);
    EXPECT_EQ(a.metricsIntervalSec,  b.metricsIntervalSec);
    EXPECT_EQ(a.crashDumpDir,        b.crashDumpDir);
}
