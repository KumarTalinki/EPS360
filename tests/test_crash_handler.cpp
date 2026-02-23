// Tests for EPS360::CrashHandler.

#include <gtest/gtest.h>
#include "CrashHandler.h"
#include <Windows.h>
#include <filesystem>
#include <string>

// Returns a unique temp directory path for this test run (not yet created).
static std::wstring TempDumpDir(const wchar_t* suffix = L"")
{
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    return std::wstring(tmp) + L"EPS360Test_"
           + std::to_wstring(GetCurrentProcessId()) + suffix;
}

// ── Install / DumpDir ─────────────────────────────────────────────────────────

TEST(CrashHandler, InstallSetsDumpDir)
{
    std::wstring dir = TempDumpDir(L"_install");
    EPS360::CrashHandler::Install(dir);
    EXPECT_EQ(dir, EPS360::CrashHandler::DumpDir());
    std::filesystem::remove_all(dir);
}

TEST(CrashHandler, InstallCreatesDirectory)
{
    std::wstring dir = TempDumpDir(L"_mkdir");
    // Ensure it does not already exist
    std::filesystem::remove_all(dir);
    ASSERT_FALSE(std::filesystem::exists(dir));

    EPS360::CrashHandler::Install(dir);
    EXPECT_TRUE(std::filesystem::exists(dir));

    std::filesystem::remove_all(dir);
}

TEST(CrashHandler, DumpDirMatchesAfterReinstall)
{
    std::wstring dir1 = TempDumpDir(L"_reinstall1");
    std::wstring dir2 = TempDumpDir(L"_reinstall2");

    EPS360::CrashHandler::Install(dir1);
    EXPECT_EQ(dir1, EPS360::CrashHandler::DumpDir());

    EPS360::CrashHandler::Install(dir2);
    EXPECT_EQ(dir2, EPS360::CrashHandler::DumpDir());

    std::filesystem::remove_all(dir1);
    std::filesystem::remove_all(dir2);
}

// ── WriteDumpNow ──────────────────────────────────────────────────────────────

class CrashHandlerDumpTest : public ::testing::Test {
protected:
    std::wstring m_dumpDir;

    void SetUp() override {
        m_dumpDir = TempDumpDir(L"_dump");
        std::filesystem::remove_all(m_dumpDir);
        EPS360::CrashHandler::Install(m_dumpDir);
    }

    void TearDown() override {
        std::filesystem::remove_all(m_dumpDir);
    }
};

TEST_F(CrashHandlerDumpTest, WriteDumpNowReturnsNonEmptyPath)
{
    std::wstring path = EPS360::CrashHandler::WriteDumpNow();
    EXPECT_FALSE(path.empty());
}

TEST_F(CrashHandlerDumpTest, WriteDumpNowCreatesFile)
{
    std::wstring path = EPS360::CrashHandler::WriteDumpNow();
    ASSERT_FALSE(path.empty());
    EXPECT_TRUE(std::filesystem::exists(path))
        << "Dump file not found: " << path.c_str();
}

TEST_F(CrashHandlerDumpTest, WriteDumpNowFileHasDmpExtension)
{
    std::wstring path = EPS360::CrashHandler::WriteDumpNow();
    ASSERT_FALSE(path.empty());
    EXPECT_EQ(L".dmp", std::filesystem::path(path).extension().wstring());
}

TEST_F(CrashHandlerDumpTest, WriteDumpNowFileIsNonEmpty)
{
    std::wstring path = EPS360::CrashHandler::WriteDumpNow();
    ASSERT_FALSE(path.empty());
    ASSERT_TRUE(std::filesystem::exists(path));
    EXPECT_GT(std::filesystem::file_size(path), 0u);
}

TEST_F(CrashHandlerDumpTest, WriteDumpNowFileIsInsideDumpDir)
{
    std::wstring path = EPS360::CrashHandler::WriteDumpNow();
    ASSERT_FALSE(path.empty());

    std::filesystem::path dumpPath(path);
    std::filesystem::path dirPath(m_dumpDir);
    // The dump file's parent directory should match the configured dump dir
    EXPECT_EQ(dirPath, dumpPath.parent_path());
}

TEST_F(CrashHandlerDumpTest, WriteDumpNowFilenameMentionsEPS360)
{
    std::wstring path = EPS360::CrashHandler::WriteDumpNow();
    ASSERT_FALSE(path.empty());

    std::wstring filename = std::filesystem::path(path).filename().wstring();
    EXPECT_NE(std::wstring::npos, filename.find(L"EPS360"));
}

TEST_F(CrashHandlerDumpTest, TwoCallsProduceTwoFiles)
{
    std::wstring p1 = EPS360::CrashHandler::WriteDumpNow();
    Sleep(1100); // ensure timestamp differs (1-second resolution in filename)
    std::wstring p2 = EPS360::CrashHandler::WriteDumpNow();

    ASSERT_FALSE(p1.empty());
    ASSERT_FALSE(p2.empty());
    // Each call should produce a distinct file
    EXPECT_NE(p1, p2);
    EXPECT_TRUE(std::filesystem::exists(p1));
    EXPECT_TRUE(std::filesystem::exists(p2));
}
