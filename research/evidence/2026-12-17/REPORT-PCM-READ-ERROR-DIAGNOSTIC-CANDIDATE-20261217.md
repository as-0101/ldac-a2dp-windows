# PCM read error diagnostic candidate — 2026-12-17

## Change

The service previously collapsed an invalid PCM request, a Win32 `DeviceIoControl` failure, and a successful-but-partial frame transfer into the same `-1` result. The stream loop then logged only a generic message before posting `DeviceGone` and ending the session.

The 1.6.x source now optionally returns the original Win32 error from `AudioEndpoint::read_pcm`. Unexpected partial frame counts map to `ERROR_INVALID_DATA`; invalid arguments map to `ERROR_INVALID_PARAMETER`. The stream loop logs the numeric error and requested frame count before taking the existing teardown path. Default callers retain the old signature behavior through the optional parameter. The read/retry/teardown policy is unchanged.

At the next VM reproduction, this distinguishes cancellation/timeout/device-removal failures from malformed transfer counts. It is diagnostic only; it does not prevent or recover a failed read.

## Build evidence

- Build command: `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\BUILD-SERVICE-ZIG.ps1`
- Result: exit code `0`; all service, core, and SBC translation units compiled, then service linked.
- Toolchain: pinned local Zig 0.15.2 Windows GNU route used by `BUILD-SERVICE-ZIG.ps1`; this is a source-validation build, not the MSVC/WDK release package.
- Service: `build-zig-service/oa2dpsvc.exe`, 590,336 bytes, SHA-256 `BE12BA65A9ECD46A9B7156507B482F8221EE56F7F5FE454DD224D5BC6D31061C`.
- Companion SBC DLL: `build-zig-service/sbc.dll`, 206,336 bytes, SHA-256 `49EF9208988FC72E5A8CB29C8A63FA10B281D089D338A9A7496878F77001FA21`.
- `git diff --check` passed. No new unit test was added or run.

## Runtime boundary

The executable was not installed. No service, driver, pairing, Bluetooth, audio, or physical-host state was changed. The VM remains on its last confirmed installed version 1.6.0.21. Audible reconnection and playback stop/resume remain unverified; install and runtime validation must occur only in `WIN2022-CODEX` after the Bluetooth trace gate and explicit action window are prepared.
