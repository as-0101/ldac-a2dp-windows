# PCM startup diagnostics candidate — 2026-12-17

## Change

AudioEndpoint::start_pcm previously returned only a boolean. An IOCTL timeout/device-removal/access error and a successful IOCTL with a short or incompatible response all looked identical to the session. Both call sites now capture the numeric Win32 result, actual response byte count, and returned version/rate/frame-size/max-frame fields. The service reports separately when format negotiation fails, when PCM start fails during initial endpoint setup, and when PCM start fails on the stream worker after AVDTP start/resume.

The control flow is unchanged: failed setup still returns failure; failed stream startup still marks the stream stopped and posts DeviceGone. Existing callers that need only a boolean retain default arguments. No driver ABI or IOCTL structure changed. This gives the next playback test a concrete boundary: if AVDTP START succeeds but PCM_START fails, the log will identify the exact Win32 error/response; if PCM_START succeeds and PCM reads continue, investigate packet delivery and endpoint state instead.

## Source path and consequence

- service/src/session.cpp::start_stream requests AVDTP START and, after the peer accepts, calls begin_streaming; the stream worker then calls AudioEndpoint::start_pcm.
- driver/oa2dpaudio/control.cpp dispatches IOCTL_OA2DP_AUDIO_PCM_START to Oa2dpRingStart only when the audio control interface is online, the PDO is not removed, and the handle matches the active control file. Otherwise it returns STATUS_DEVICE_NOT_READY.
- driver/oa2dpaudio/ring.c::Oa2dpRingStart discards unread ring contents, sets the ring active, and returns the fixed PCM format when the ring exists. Thus successful PCM_START confirms ring activation/format, not that Windows supplied new PCM or that a media packet reached the headset.
- In the stream worker, any PCM_START failure posts DeviceGone, which sets the session stopping flag. Consequently a transient control-handle/offline race at resume can end the Bluetooth profile session. This is a source-derived failure path, not yet the observed cause of the owner's silence.

The diagnostic log separates that path from later PCM-read failures and from AVDTP START rejection/timeouts. The next Play → Stop → Play capture should correlate, in order, PCM format-running notification, AVDTP START result, PCM_START result, PCM_READ errors/frames, media TX counters, and the owner's sound report.

## Build evidence

- Command: powershell.exe -NoProfile -ExecutionPolicy Bypass -File ./BUILD-SERVICE-ZIG.ps1
- Result: exit code 0; all listed service/core/codec compilation steps passed and the service linked.
- build-zig-service/oa2dpsvc.exe: 592896 bytes, SHA-256 2C7874924BD9D6344B3D1AC4579160E4D0D446B55EC7133276B7F08F7544D04F.
- build-zig-service/sbc.dll: 206336 bytes, SHA-256 49EF9208988FC72E5A8CB29C8A63FA10B281D089D338A9A7496878F77001FA21.
- git diff --check passed.

## Runtime status

This is an isolated source-validation build, not an MSVC/WDK release package. It has not been installed in WIN2022-CODEX and has not been used for a playback test. The guest remains on its last confirmed installed service/transport set; physical AS-KRM-WS was not modified. The diagnostic identifies a failure if observed; it does not itself repair audio or prove the root cause. Runtime validation still needs the authorized test VM and an owner-confirmed Play → Stop → Play sequence with PCM-start/read and media-TX logs.
