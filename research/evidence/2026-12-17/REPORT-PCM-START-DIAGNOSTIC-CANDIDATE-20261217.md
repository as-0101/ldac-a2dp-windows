# PCM startup diagnostics candidate — 2026-12-17

## Change

AudioEndpoint::start_pcm previously returned only a boolean. An IOCTL timeout/device-removal/access error and a successful IOCTL with a short or incompatible response all looked identical to the session. Both call sites now capture the numeric Win32 result, actual response byte count, and returned version/rate/frame-size/max-frame fields. The service reports separately when format negotiation fails, when PCM start fails during initial endpoint setup, and when PCM start fails on the stream worker after AVDTP start/resume.

The control flow is unchanged: failed setup still returns failure; failed stream startup still marks the stream stopped and posts DeviceGone. Existing callers that need only a boolean retain default arguments. No driver ABI or IOCTL structure changed. This gives the next playback test a concrete boundary: if AVDTP START succeeds but PCM_START fails, the log will identify the exact Win32 error/response; if PCM_START succeeds and PCM reads continue, investigate packet delivery and endpoint state instead.

## Build evidence

- Command: powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\BUILD-SERVICE-ZIG.ps1
- Result: exit code 0; all listed service/core/codec compilation steps passed and service linked.
- uild-zig-service/oa2dpsvc.exe: 592896 bytes, SHA-256 $exeHash.
- uild-zig-service/sbc.dll: 206336 bytes, SHA-256 $dllHash.
- git diff --check: passed.

## Runtime status

This is an isolated source-validation build, not an MSVC/WDK release package. It has not been installed in WIN2022-CODEX and has not been used for a playback test. The guest remains on its last confirmed installed service/transport set; physical AS-KRM-WS was not modified. The diagnostic identifies a failure if observed; it does not itself repair audio or prove the root cause. Runtime validation still needs the authorized test VM and an owner-confirmed Play → Stop → Play sequence with PCM-start/read and media-TX logs.
