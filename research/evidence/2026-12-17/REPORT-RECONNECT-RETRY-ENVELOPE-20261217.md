# Reconnect retry envelope from source — 2026-12-17

## Scope

Static analysis only, tied to the exact source commit used for the 1.6.0.21 diagnostic build (`d51283c`). No VM action, Bluetooth request, service change, driver change, or physical-host access was performed. This is not a runtime measurement of OPPO behavior or resource use.

## Trigger and stop conditions

In `service/src/session.cpp`, the session checks reconnect eligibility on a 5,000 ms poll (`kReconnectPollMs`). `ProfileConnectIntent::should_attempt()` permits an open when signaling is closed and either explicit Connect intent is armed or Windows reports ACL connected. Once an accepted KS Connect action arms intent, a failed L2CAP attempt leaves that intent armed. The loop has no attempt-count or elapsed-time ceiling and no exponential backoff. It retries until signaling opens, a manual Disconnect action is consumed, the session/interface is removed, or (in the newer uninstalled 1.6.0.22 preference candidate) stored intent is explicitly reset by Disconnect/unpair.

A manual Disconnect that reaches the service sets the hard `UserDisconnected` latch and suppresses further opens even if ACL is true. That source behavior does not establish that the Windows Settings click reaches the handler; prior VM counters showed Settings attempts without a BtAudio action delta.

## Attempt timing and impact envelope

`service/src/driver_io.cpp::Transport::open_channel()` passes a 15,000 ms timeout to the overlapped `IOCTL_OA2DP_OPEN_CHANNEL`. The session sets its next 5-second poll deadline before entering that call. Therefore, after a fast failure, reconnect starts can be about 5 seconds apart (theoretical ~12/min); if each request reaches the 15-second wait, the deadline expires while the session thread is blocked and the next attempt can begin immediately after completion (about 4/min), plus cancellation-completion latency. `DriverHandle::ioctl()` calls `CancelIoEx` and then waits for the cancellation to land, so 15 seconds is not a hard upper bound on call duration.

This is not a tight CPU polling loop: the session thread waits in the overlapped IOCTL. It can nevertheless keep submitting Bluetooth profile-open requests indefinitely and block that session loop during each open. CPU, radio duty, and actual closed-case attempt count have not been measured. The observed `Win32 121` result is compatible with a timed-out open, but without same-window timing it does not prove every failed OPPO attempt consumes the full 15-second wait.

## What this changes

The current source does not have bounded retries after an accepted Connect while the peer is asleep. Consequently, the required closed-case retry-rate/duration/load regression must run before shipping any candidate that persists AutoReconnect intent; it cannot be replaced by the code-derived estimate above. Keep manual Disconnect suppression and per-session behavior separate from persisted reconnect intent. No retry/backoff code was changed from this static audit.

## Source pointers

- 1.6.0.21 build source: `d51283c` (`BUILD-1.6.0.21-DIAGNOSTIC.json`).
- `service/src/session.cpp`: `kReconnectPollMs`, reconnect loop, and action handling.
- `service/src/reconnect_policy.h`: explicit Connect/Disconnect intent and `should_attempt()` gate.
- `service/src/driver_io.cpp`: 15-second overlapped open timeout and wait-for-cancel behavior.
- `driver/oa2dp/l2cap.c`: asynchronous BRB L2CAP open.
- The 1.6.0.22 connection-preference service candidate is not installed in WIN2022-CODEX; its persistence behavior must be runtime-validated separately.
