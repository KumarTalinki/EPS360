// Tests for EPS360::DetectionLogger.
//   Covers: IsOpen, Open, Log format/content, append behaviour.

#include <gtest/gtest.h>
#include "AppLogger.h"
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <string>

// Returns a unique temp file path for this test run (file not yet created).
static std::filesystem::path TempLogFile(const wchar_t* suffix = L"")
{
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    return std::wstring(tmp) + L"EPS360DetTest_"
           + std::to_wstring(GetCurrentProcessId()) + suffix + L".log";
}

// Read entire file content into a std::string (UTF-8 / ASCII content).
static std::string ReadAll(const std::filesystem::path& p)
{
    std::ifstream f(p);
    return std::string(std::istreambuf_iterator<char>(f),
                       std::istreambuf_iterator<char>());
}

// ── IsOpen ────────────────────────────────────────────────────────────────────

TEST(DetectionLogger, IsOpen_FalseInitially)
{
    EPS360::DetectionLogger dl;
    EXPECT_FALSE(dl.IsOpen());
}

TEST(DetectionLogger, IsOpen_TrueAfterOpen)
{
    auto path = TempLogFile(L"_open");
    EPS360::DetectionLogger dl;
    dl.Open(path, L"ScanEngine", L"TEST-PC", L"TestUser");
    EXPECT_TRUE(dl.IsOpen());
    std::filesystem::remove(path);
}

// ── Log without Open ──────────────────────────────────────────────────────────

TEST(DetectionLogger, LogWithoutOpen_NoThrow)
{
    EPS360::DetectionLogger dl;
    EXPECT_NO_THROW(dl.Log(L"HIGH", L"some detail"));
}

// ── Fixture for tests that need an open logger ────────────────────────────────

class DetectionLoggerTest : public ::testing::Test {
protected:
    std::filesystem::path    m_path;
    EPS360::DetectionLogger  m_dl;

    void SetUp() override {
        m_path = TempLogFile(L"_log");
        std::filesystem::remove(m_path);
        m_dl.Open(m_path, L"ScanEngine", L"TEST-PC", L"TestUser");
    }

    void TearDown() override {
        std::filesystem::remove(m_path);
    }
};

// ── File existence / size ─────────────────────────────────────────────────────

TEST_F(DetectionLoggerTest, LogCreatesFile)
{
    m_dl.Log(L"HIGH", L"test detection");
    EXPECT_TRUE(std::filesystem::exists(m_path));
}

TEST_F(DetectionLoggerTest, LogWritesNonEmptyContent)
{
    m_dl.Log(L"MEDIUM", L"detected something");
    EXPECT_GT(std::filesystem::file_size(m_path), 0u);
}

// ── Line structure ────────────────────────────────────────────────────────────

TEST_F(DetectionLoggerTest, LogLineStartsWithBracket)
{
    m_dl.Log(L"LOW", L"detail");
    std::string content = ReadAll(m_path);
    ASSERT_FALSE(content.empty());
    EXPECT_EQ('[', content[0]);
}

TEST_F(DetectionLoggerTest, LogLineEndsWithNewline)
{
    m_dl.Log(L"LOW", L"detail");
    std::string content = ReadAll(m_path);
    ASSERT_FALSE(content.empty());
    EXPECT_EQ('\n', content.back());
}

// ── Bracketed fields ─────────────────────────────────────────────────────────

TEST_F(DetectionLoggerTest, FeatureInBrackets)
{
    m_dl.Log(L"INFO", L"detail");
    std::string content = ReadAll(m_path);
    EXPECT_NE(std::string::npos, content.find("[ScanEngine]"));
}

TEST_F(DetectionLoggerTest, MachineInBrackets)
{
    m_dl.Log(L"INFO", L"detail");
    std::string content = ReadAll(m_path);
    EXPECT_NE(std::string::npos, content.find("[TEST-PC]"));
}

TEST_F(DetectionLoggerTest, UserInBrackets)
{
    m_dl.Log(L"INFO", L"detail");
    std::string content = ReadAll(m_path);
    EXPECT_NE(std::string::npos, content.find("[TestUser]"));
}

TEST_F(DetectionLoggerTest, SeverityInBrackets)
{
    m_dl.Log(L"CRITICAL", L"detail");
    std::string content = ReadAll(m_path);
    EXPECT_NE(std::string::npos, content.find("[CRITICAL]"));
}

// ── Severity variations ───────────────────────────────────────────────────────

TEST_F(DetectionLoggerTest, SeverityCritical)
{
    m_dl.Log(L"CRITICAL", L"bad thing");
    EXPECT_NE(std::string::npos, ReadAll(m_path).find("[CRITICAL]"));
}

TEST_F(DetectionLoggerTest, SeverityHigh)
{
    m_dl.Log(L"HIGH", L"bad thing");
    EXPECT_NE(std::string::npos, ReadAll(m_path).find("[HIGH]"));
}

TEST_F(DetectionLoggerTest, SeverityMedium)
{
    m_dl.Log(L"MEDIUM", L"bad thing");
    EXPECT_NE(std::string::npos, ReadAll(m_path).find("[MEDIUM]"));
}

TEST_F(DetectionLoggerTest, SeverityLow)
{
    m_dl.Log(L"LOW", L"bad thing");
    EXPECT_NE(std::string::npos, ReadAll(m_path).find("[LOW]"));
}

TEST_F(DetectionLoggerTest, SeverityInfo)
{
    m_dl.Log(L"INFO", L"informational");
    EXPECT_NE(std::string::npos, ReadAll(m_path).find("[INFO]"));
}

// ── Details field ─────────────────────────────────────────────────────────────

TEST_F(DetectionLoggerTest, DetailsArePresent)
{
    m_dl.Log(L"HIGH", L"malware detected in system32");
    EXPECT_NE(std::string::npos,
              ReadAll(m_path).find("malware detected in system32"));
}

TEST_F(DetectionLoggerTest, DetailsComeAfterSeverity)
{
    m_dl.Log(L"HIGH", L"mydetail");
    std::string content = ReadAll(m_path);
    auto sevPos    = content.find("[HIGH]");
    auto detailPos = content.find("mydetail");
    ASSERT_NE(std::string::npos, sevPos);
    ASSERT_NE(std::string::npos, detailPos);
    EXPECT_GT(detailPos, sevPos);
}

// ── Multiple log calls ────────────────────────────────────────────────────────

TEST_F(DetectionLoggerTest, MultipleLogsProduceMultipleLines)
{
    m_dl.Log(L"HIGH",   L"first detection");
    m_dl.Log(L"MEDIUM", L"second detection");
    m_dl.Log(L"LOW",    L"third detection");

    std::string content = ReadAll(m_path);
    int newlines = 0;
    for (char c : content)
        if (c == '\n') ++newlines;
    EXPECT_EQ(3, newlines);
}

TEST_F(DetectionLoggerTest, MultipleLogsAllDetailsPresent)
{
    m_dl.Log(L"HIGH",   L"alpha event");
    m_dl.Log(L"MEDIUM", L"beta event");

    std::string content = ReadAll(m_path);
    EXPECT_NE(std::string::npos, content.find("alpha event"));
    EXPECT_NE(std::string::npos, content.find("beta event"));
}

// ── Append mode ───────────────────────────────────────────────────────────────

TEST(DetectionLogger, AppendModePreservesExistingContent)
{
    auto path = TempLogFile(L"_append");
    std::filesystem::remove(path);

    {
        EPS360::DetectionLogger dl;
        dl.Open(path, L"Feature", L"M1", L"U1");
        dl.Log(L"HIGH", L"first line");
    }

    {
        EPS360::DetectionLogger dl;
        dl.Open(path, L"Feature", L"M1", L"U1");
        dl.Log(L"LOW", L"second line");
    }

    std::string content = ReadAll(path);
    EXPECT_NE(std::string::npos, content.find("first line"));
    EXPECT_NE(std::string::npos, content.find("second line"));

    std::filesystem::remove(path);
}

TEST(DetectionLogger, AppendModeTwoLineCount)
{
    auto path = TempLogFile(L"_append2");
    std::filesystem::remove(path);

    {
        EPS360::DetectionLogger dl;
        dl.Open(path, L"F", L"M", L"U");
        dl.Log(L"HIGH", L"line one");
    }
    {
        EPS360::DetectionLogger dl;
        dl.Open(path, L"F", L"M", L"U");
        dl.Log(L"LOW", L"line two");
    }

    std::string content = ReadAll(path);
    int newlines = 0;
    for (char c : content)
        if (c == '\n') ++newlines;
    EXPECT_EQ(2, newlines);

    std::filesystem::remove(path);
}
