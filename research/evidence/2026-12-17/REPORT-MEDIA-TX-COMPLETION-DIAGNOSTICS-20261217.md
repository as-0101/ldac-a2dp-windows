# Media TX completion diagnostics — 2026-12-17

## Finding

The audio driver's public `IOCTL_OA2DP_GET_TX_STATE` reports cumulative media L2CAP transfer completions (`SentPackets`, `FailedPackets`) and current outstanding queue (`QueuedPackets`, `QueuedBytes`). In `driver/oa2dp/l2cap.c`, `TxSent` and `TxFailed` change only in the L2CAP transfer completion callback.

Before this change, the service queried that IOCTL only under the adaptive-bitrate branch. The configured MVP path forces SBC and does not require adaptive bitrate. Its status byte-rate counter increments as soon as an asynchronous `DeviceIoControl(IOCTL_OA2DP_SEND)` is accepted for submission. Therefore the UI's active meter / submitted-byte rate could not distinguish packets accepted by the Windows I/O manager from completed L2CAP transfers.

This is a diagnostic gap consistent with, but not proof of, the reported visual activity with no audible sound.

## Source change

- `Transport::send_media` can now return the immediate Win32 submission error through an optional output pointer; existing callers retain the default signature behavior.
- The service samples TX state at stream start and once per second, with a 50 ms query timeout for these diagnostic reads.
- A once-per-second log records submitted payload bytes, immediate submission failure count and first error, successful/failed L2CAP completion deltas, and queued packet/byte counts.
- Existing status bitrate remains based on submitted payload bytes for compatibility; the new log labels those as `submitted_bytes`.
- No packet cadence, reconnect policy, AVDTP handling, teardown, or retry behavior changed. No driver source changed.

Interpretation limit: a successful L2CAP completion proves lower-layer completion status, not that the earbuds decoded the packet or produced audible sound. The new counters split transport submission/completion from the separate acoustic check.

## Validation

- `git diff --check`: passed.
- `BUILD-SERVICE-ZIG.ps1`: exit code 0; all service/core/SBC translation units compiled and service linked.
- Binary: `build-zig-service/oa2dpsvc.exe`, 591,872 bytes, SHA-256 `F06F6478E8E42FFDEAFB67A716E44E356F662CFFE7B1467E9F0523EC0274BFE4`.
- Companion SBC DLL unchanged, SHA-256 `49EF9208988FC72E5A8CB29C8A63FA10B281D089D338A9A7496878F77001FA21`.
- This is a source-validation build, not an MSVC/WDK release package. No runtime test was possible in this step; this executable is not installed.

## Next evidence needed

In WIN2022-CODEX, during an owner-confirmed playback reproduction, compare `submitted_bytes`, completion deltas, queue backlog, PCM read diagnostics, and the user's actual sound report across initial play, case insertion/removal, player stop, and replay. A rise in `failed_packets` or a persistent queue with submitted bytes would isolate a transport failure; completed packets with silence would move investigation above this L2CAP completion boundary. Preserve the separately required Bluetooth ETW positive-control gate for reconnect experiments.

The physical host `AS-KRM-WS` was not accessed or changed. Pairing, driver, service, and VM state were not changed.
