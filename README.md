# EPS360 — Endpoint Security Platform

## Summary

EPS360 is a Windows endpoint security application that simulates the four core pillars of a modern endpoint protection product:

| Engine | Role |
|---|---|
| **AV** (Antivirus) | File and process threat scanning; logs detections to `av_detections.log` |
| **DLP** (Data Loss Prevention) | Policy-based content inspection; logs detections to `dlp_detections.log` |
| **FW** (Firewall) | Network traffic monitoring and rule enforcement; logs to `firewall_detections.log` |
| **EDR** (Endpoint Detection & Response) | Behavioural telemetry and threat hunting; logs to `edr_detections.log` |

All four engines run concurrently as background threads from startup. A fifth background thread — the **Telemetry Engine** — collects process health metrics and Windows event log activity and ships them to a backend endpoint. An interactive input thread accepts single-keypress simulation commands so the full telemetry pipeline can be exercised without an actual threat.

On first run EPS360 writes its default configuration into the registry under `HKLM\SOFTWARE\EPS360`. Subsequent runs load their settings from that key. Configuration can be changed by editing the registry values directly.

**Log output** is written to `C:\ProgramData\EPS360\Logs\` by default (configurable via the `LogDirectory` registry value).

---

## Telemetry Data

All telemetry payloads are JSON and are sent to the endpoint configured in `HKLM\SOFTWARE\EPS360\TelemetryEndpoint`. HTTP communication is currently mocked — every payload is printed to the console and mirrored into `application.log` instead of being transmitted over the network.

### On Startup (once per process launch)

#### 1. Startup Event — `POST /startup`

Sent immediately when the telemetry engine starts. Reports product identity, licence state, and system snapshot.

```json
{
  "event": "startup",
  "timestamp": "2024-06-01T09:15:00",
  "product": {
    "name": "EPS360",
    "version": "1.0.0",
    "definitions": "2024.01.15.001",
    "license": "Active",
    "organization": "Acme Corporation"
  },
  "system": {
    "hostname": "DESKTOP-ABC123",
    "user": "jsmith",
    "os": "Windows 11 Pro build 22631",
    "arch": "x64",
    "ram": "16384 MB"
  }
}
```

#### 2. Pending Crash Dumps — `POST /crashdump` + `POST /crashdump/summary`

On startup, the engine scans the crash dump directory (`C:\ProgramData\EPS360\CrashDumps\`) for any `.dmp` files left over from a previous session. Each file is uploaded as a binary POST followed by a JSON summary. Successfully reported dumps are renamed to `.dmp.sent` to prevent re-submission.

```json
{
  "event": "crash_dump",
  "timestamp": "2024-06-01T09:15:01",
  "dump_file": "EPS360_20240601_091435_4812.dmp",
  "dump_size_bytes": 524288,
  "product_version": "1.0.0",
  "hostname": "DESKTOP-ABC123"
}
```

> Dumps larger than 50 MB are skipped and a warning is written to `application.log`.

---

### Periodic — Every `MetricsIntervalSeconds` (default: 60 s)

#### 3. Process Metrics — `POST /metrics`

Captures the health of the running EPS360 process: memory consumption, CPU utilisation since the previous sample, thread count, and uptime. CPU percentage is calculated as the delta in kernel + user time divided by elapsed wall-clock time, normalised per logical processor.

```json
{
  "event": "process_metrics",
  "timestamp": "2024-06-01T09:16:00",
  "hostname": "DESKTOP-ABC123",
  "product_version": "1.0.0",
  "process_id": 4812,
  "uptime_sec": 60,
  "memory": {
    "working_set_kb": 48320,
    "private_bytes_kb": 32768,
    "page_faults": 12401
  },
  "cpu_percent": 0.42,
  "thread_count": 12
}
```

---

### Periodic — Every `TelemetryIntervalSeconds` (default: 300 s)

#### 4. Event Log Batch — `POST /events`

The engine reads three Windows event log channels backwards from the last seen record, filters for EPS360-related entries, and ships them together in a single batch. On the first scan it applies a 24-hour look-back window; subsequent scans pick up only new records.

| Channel | Filter criteria |
|---|---|
| **Application** | EPS360-sourced errors/warnings; App Error (1000) or WER (1001) entries whose insertion strings mention EPS360 |
| **Security** | Process-create (4688) and process-terminate (4689) audit events where the image path contains `eps360` |
| **System** | SCM events 7034 (crashed), 7035 (control request), 7036 (state change), 7040 (start type changed), 7045 (new service) that reference EPS360 |

```json
{
  "event": "eventlog_batch",
  "timestamp": "2024-06-01T09:20:00",
  "hostname": "DESKTOP-ABC123",
  "product_version": "1.0.0",
  "events": [
    {
      "log_channel": "application",
      "record_id": 58210,
      "type": "error",
      "event_id": 1000,
      "source": "Application Error",
      "timestamp": "2024-06-01T09:14:35",
      "detail": "Faulting application name: eps360.exe"
    },
    {
      "log_channel": "security",
      "record_id": 102445,
      "type": "audit_success",
      "event_id": 4688,
      "source": "Microsoft-Windows-Security-Auditing",
      "timestamp": "2024-06-01T09:15:00",
      "action": "process_create",
      "process_name": "C:\\Program Files\\EPS360\\eps360.exe"
    },
    {
      "log_channel": "system",
      "record_id": 31042,
      "type": "information",
      "event_id": 7036,
      "source": "Service Control Manager",
      "timestamp": "2024-06-01T09:15:01",
      "scm_event": "service_state_changed",
      "service_name": "EPS360"
    }
  ]
}
```

> **Note:** Security log access requires the process to hold `SeSecurityPrivilege` (i.e. run as Administrator). Without it the Security channel is silently skipped.

---

## Simulation Commands

After startup the console banner shows the available keys. Because log lines scroll continuously, **press Enter at any time to redisplay the menu**.

```
  Simulation commands (press key, no Enter needed):
    [1] Crash simulation  - writes dump, exits; resend on restart
    [2] App exception     - sends exception telemetry
    [3] Logic error       - sends logic error telemetry
    [4] Update error      - sends update failure telemetry
    [5] WinDiagTool       - launch KT-WinDiagTool with issue-specific profile
  Press Enter to show this menu again. Press Ctrl+C to stop EPS360.
```

---

### [1] Crash Simulation

Writes a MiniDump of the current process to the crash dump directory using `MiniDumpWriteDump`, then exits immediately. On the **next** launch the Telemetry Engine detects the `.dmp` file during its startup scan and reports it via `POST /crashdump` + `POST /crashdump/summary`.

**What happens when [1] is pressed:**
```
[SIM-1] Simulating crash - writing mini-dump...
[SIM-1] Crash dump written: C:\ProgramData\EPS360\CrashDumps\EPS360_20240601_091435_4812.dmp
[SIM-1] Exiting. Restart EPS360 to see crash dump telemetry.
```

**Telemetry sent on next restart** (`POST /crashdump/summary`):
```json
{
  "event": "crash_dump",
  "timestamp": "2024-06-01T09:16:00",
  "dump_file": "EPS360_20240601_091435_4812.dmp",
  "dump_size_bytes": 524288,
  "product_version": "1.0.0",
  "hostname": "DESKTOP-ABC123"
}
```

---

### [2] Application Exception

Simulates an unhandled exception thrown inside the AV scan pipeline. Sends an exception telemetry event immediately to `POST /exception`.

**Telemetry payload:**
```json
{
  "event": "exception",
  "timestamp": "2024-06-01T09:17:00",
  "hostname": "DESKTOP-ABC123",
  "product_version": "1.0.0",
  "exception_type": "std::runtime_error",
  "location": "AVEngine::ScanFile",
  "message": "Unexpected null pointer in scan pipeline at offset 0x00A4F210",
  "thread_id": 9240
}
```

---

### [3] Application Logic Error

Simulates an internal logic inconsistency in the DLP policy evaluator — a rule returns a conflicting verdict on the same input. Sends to `POST /error`.

**Telemetry payload:**
```json
{
  "event": "logic_error",
  "timestamp": "2024-06-01T09:18:00",
  "hostname": "DESKTOP-ABC123",
  "product_version": "1.0.0",
  "component": "DLPEngine",
  "detail": "Rule evaluation returned inconsistent result for policy 'PII-DETECT': expected BLOCK, got ALLOW after re-evaluation with same input context",
  "severity": "medium"
}
```

---

### [4] Product Update Error

Simulates a definitions update download failure after three retries. Sends to `POST /update-error`.

**Telemetry payload:**
```json
{
  "event": "update_error",
  "timestamp": "2024-06-01T09:19:00",
  "hostname": "DESKTOP-ABC123",
  "product_version": "1.0.0",
  "definitions_version": "2024.01.15.001",
  "error_code": "ERR_UPDATE_DOWNLOAD_FAILED",
  "detail": "Failed to download definitions update from update server after 3 retries: connection timeout (30s). Current definitions may be out of date.",
  "retry_count": 3
}
```

---

### [5] Launch KT-WinDiagTool

Opens a sub-menu to select a diagnostic profile, then launches `KT-WinDiagTool.exe` (expected in the same directory as `EPS360.exe`) in a separate console window. The tool collects targeted diagnostic artifacts based on the nature of the issue being investigated.

**Sub-menu:**
```
  [SIM-5] Launch KT-WinDiagTool - select diagnostic profile:
    [C] Crash / Exception  - dumps, WER, event logs, dump analysis
    [L] Logic Error        - app logs, registry, event logs, services
    [U] Update Error       - app logs, network, proxy, firewall
    [G] General / Full     - all collectors
```

**Profile → command line mapping:**

| Key | Profile | Collectors | Extra flags |
|---|---|---|---|
| `C` | Crash / Exception | `env,sysinfo,eventlog,wer,dumps,services` | `--analyze-dumps --wpp-level 4` |
| `L` | Logic Error | `env,registry,productlogs,eventlog,services,sysinfo` | `--wpp-level 3` |
| `U` | Update Error | `env,registry,productlogs,eventlog,network,proxy,firewall,sysinfo` | `--wpp-level 3` |
| `G` | General / Full | `all` | `--analyze-dumps --wpp-level 4` |

**Example command line (Crash profile):**
```
KT-WinDiagTool.exe --config "C:\repos\EPS360\config\eps360_ktdiag.json"
                   --collectors env,sysinfo,eventlog,wer,dumps,services
                   --output "C:\ProgramData\EPS360\Logs\Diagnostics"
                   --wpp-level 4
                   --analyze-dumps
```

Diagnostic output is written to `<LogDirectory>\Diagnostics\`.

---

## Log Files

| File | Contents |
|---|---|
| `application.log` | Lifecycle events, config load, all telemetry payloads mirrored as INFO lines |
| `av_detections.log` | AV engine detections (`[TIMESTAMP] [MACHINE] [USER] [AV] [SEVERITY] details`) |
| `dlp_detections.log` | DLP engine detections |
| `firewall_detections.log` | Firewall engine detections (user field: `SYSTEM`) |
| `edr_detections.log` | EDR engine detections |

All log files are UTF-8 encoded and opened in append mode so they survive restarts.

---

## Build

| Requirement | Value |
|---|---|
| Platform | Windows x64 |
| Standard | C++17 |
| Toolset | MSVC v145 (Visual Studio 2026 Community Edition) |
| Subsystem | Console |
| Additional libs | `advapi32.lib`, `winhttp.lib`, `dbghelp.lib`, `psapi.lib` |
| WPP tracing | Optional — `tracewpp.exe` generates `.tmh` headers at build time; stub headers in `src/` are used automatically if the SDK tool is unavailable |

Open `EPS360.sln` in Visual Studio 2026 Community Edition and build the `EPS360` project (Debug or Release, x64). The `EPS360.Tests` project builds and runs the Google Test suite — test binaries are placed in `bin\Tests\`.

---

## How To Run

EPS360 locates both `KT-WinDiagTool.exe` and `eps360_ktdiag.json` by looking in the **same directory as `EPS360.exe`**. All three files must be placed together before launching.

### Required layout

```
<run directory>\
    EPS360.exe
    KT-WinDiagTool.exe
    eps360_ktdiag.json
```

### Steps

1. **Build EPS360** from `EPS360.sln` (Debug or Release, x64).
   Output lands in `bin\Debug\` or `bin\Release\`.

2. **Build KT-WinDiagTool** from its own solution.
   Copy `KT-WinDiagTool.exe` into the same output folder as `EPS360.exe`.

3. **Copy the diagnostic config** `config\eps360_ktdiag.json` from the EPS360 repository root into the same output folder.

4. **Launch EPS360** from an elevated command prompt (Administrator) so that the Security event log channel is accessible:

   ```cmd
   cd bin\Debug
   EPS360.exe
   ```

5. **Press Enter** at any time to redisplay the simulation menu if log output has scrolled it off screen.

6. **Press [5]** to launch KT-WinDiagTool. EPS360 will locate `KT-WinDiagTool.exe` and `eps360_ktdiag.json` from the same directory and open the tool in a new console window with the selected diagnostic profile.

> **Note:** If EPS360 is run without elevation the Security event log channel is silently skipped and all other functionality remains unaffected.
