#pragma once
#include <Windows.h>
#include <string>

namespace EPS360 {

// Installs a process-wide unhandled exception filter that:
//   1. Writes a MiniDump (.dmp) to the configured crash dump directory
//   2. Returns EXCEPTION_CONTINUE_SEARCH so the default handler terminates
//
// On the next startup, TelemetryEngine::SendPendingCrashDumps() finds and
// reports any .dmp files to the backend, then renames them to .dmp.sent.
class CrashHandler {
public:
    // Install the filter. crashDumpDir is created if it doesn't exist.
    static void Install(const std::wstring& crashDumpDir);

    // Returns the directory where dumps are written (empty until Install()).
    static const std::wstring& DumpDir();

    // Write a mini-dump of the current process state without an exception context.
    // Used to simulate a crash for testing. Returns the dump file path, or empty on failure.
    static std::wstring WriteDumpNow();

private:
    static LONG WINAPI Filter(EXCEPTION_POINTERS* ep);
    static std::wstring s_dumpDir;
};

} // namespace EPS360
