# AS-KRM-WS OPPO live-cycle capture — 2026-12-14

## Scope and safety
A bounded read-only sampler was preflighted and run on the local AS-KRM-WS host. It did not inject Settings input, connect/disconnect Bluetooth, change devices, or start/stop services. Each AEP, Bluetooth API, Core Audio, and service query ran in an independent child process with a 4-second hard timeout; every result was appended as soon as that child exited.

## Preflight
The sampler completed a 3-second preflight with 3 samples, natural footer, and no probe timeout. All four probes returned promptly. This validated the C# WinRT AEP read, Bluetooth ACL read, Core Audio endpoint/session enumeration, service query, JSONL append, and clean shutdown.

## 120-second capture
Capture window: 2026-12-14 22:18:01.217 +02:00 to 22:20:01.279 +02:00.
- Natural completion: 117 samples, 468 probe results, 0 hard timeouts; runner exited.
- AEP OPPO state was IsConnected=false in every sample; IsPaired=true and IsPresent=true.
- BluetoothGetDeviceInfo succeeded in every sample; fConnected=false, remembered=true, authenticated=true.
- The OpenA2DP render endpoint was absent in every sample; therefore there was no endpoint audio-session state to enumerate.
- oa2dpsvc was Stopped in every sample. Its log LastWriteTime did not change during the capture; only older, pre-existing signalling/media/jack markers were present.
- Settings was not read or manipulated during capture; the owner-observed initial label was recorded as DisconnectError.

No live Bluetooth reconnect, endpoint arrival, audio session, sound, or Settings refresh was captured in this window. The capture establishes only that the OS-level connection and endpoint state did not change during this 120-second observation; it cannot establish whether the owner physically removed/wore the buds during the window.

## Artifacts
- Sampler source: C:\A2DP-Research\_aep-cxx-readonly-20261214\Start-OpenA2dpCapture.ps1
- Typed probe source: C:\A2DP-Research\_aep-cxx-readonly-20261214\OpenA2dpLiveProbe.cs
- Probe executable SHA-256: 594AF2DD4C51CF6E3A12054E12087B8D6BB5DFECD6EA61BC9322155CD1EEE96F
- JSONL capture: C:\A2DP-Research\_aep-cxx-readonly-20261214\live-cycle-20261214-2218\events.jsonl
- JSONL SHA-256: ACAED70AD65C82CECC6FF9081B32F7E95707D6129FFF05FFCBDF7FCBF4D509BC

## Current blocker
Audible OpenA2DP playback cannot be assessed in this read-only state: oa2dpsvc is stopped and the OpenA2DP render endpoint is absent. Starting the stopped service would change the live system state and was outside this capture's authorization. The sampler is ready for a new window if that service start is explicitly permitted; no driver replacement or pairing reset is needed for this diagnostic path.
