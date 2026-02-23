#include "CrashHandler.h"
#include <DbgHelp.h>
#include <filesystem>

namespace EPS360 {

std::wstring CrashHandler::s_dumpDir;

void CrashHandler::Install(const std::wstring& crashDumpDir)
{
    s_dumpDir = crashDumpDir;
    std::error_code ec;
    std::filesystem::create_directories(crashDumpDir, ec);
    SetUnhandledExceptionFilter(Filter);
}

const std::wstring& CrashHandler::DumpDir()
{
    return s_dumpDir;
}

LONG WINAPI CrashHandler::Filter(EXCEPTION_POINTERS* ep)
{
    // Build dump path on the stack — heap may be corrupt at crash time.
    // Format: <dumpDir>\EPS360_YYYYMMDD_HHMMSS_<pid>.dmp
    SYSTEMTIME st;
    GetLocalTime(&st);

    wchar_t dumpPath[MAX_PATH];
    _snwprintf_s(dumpPath, _countof(dumpPath), _TRUNCATE,
                 L"%s\\EPS360_%04u%02u%02u_%02u%02u%02u_%lu.dmp",
                 s_dumpDir.c_str(),
                 st.wYear, st.wMonth,   st.wDay,
                 st.wHour, st.wMinute,  st.wSecond,
                 GetCurrentProcessId());

    HANDLE hFile = CreateFileW(dumpPath,
                                GENERIC_WRITE, FILE_SHARE_READ,
                                nullptr, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION mei = {};
        mei.ThreadId          = GetCurrentThreadId();
        mei.ExceptionPointers = ep;
        mei.ClientPointers    = FALSE;

        MiniDumpWriteDump(
            GetCurrentProcess(), GetCurrentProcessId(),
            hFile,
            (MINIDUMP_TYPE)(MiniDumpWithDataSegs     |
                            MiniDumpWithHandleData   |
                            MiniDumpWithThreadInfo   |
                            MiniDumpWithUnloadedModules),
            &mei, nullptr, nullptr);

        CloseHandle(hFile);
    }

    // Let the default handler (WER / terminate) take over.
    return EXCEPTION_CONTINUE_SEARCH;
}

std::wstring CrashHandler::WriteDumpNow()
{
    if (s_dumpDir.empty()) return {};

    SYSTEMTIME st;
    GetLocalTime(&st);

    wchar_t dumpPath[MAX_PATH];
    _snwprintf_s(dumpPath, _countof(dumpPath), _TRUNCATE,
                 L"%s\\EPS360_%04u%02u%02u_%02u%02u%02u_%lu.dmp",
                 s_dumpDir.c_str(),
                 st.wYear, st.wMonth,  st.wDay,
                 st.wHour, st.wMinute, st.wSecond,
                 GetCurrentProcessId());

    HANDLE hFile = CreateFileW(dumpPath,
                                GENERIC_WRITE, FILE_SHARE_READ,
                                nullptr, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return {};

    // Write a dump of current process state (no exception context)
    MiniDumpWriteDump(
        GetCurrentProcess(), GetCurrentProcessId(),
        hFile, MiniDumpNormal,
        nullptr, nullptr, nullptr);   // no exception info

    CloseHandle(hFile);
    return dumpPath;
}

} // namespace EPS360
