# ACL unknown service candidate — 2026-12-17

## Scope and baseline

Follow-up to A2B leaf `3d447efb-1375-451d-8e1d-9778791cebfe` (“1.6 — восстановление соединения и звука”), revision 5, and live queue `coordination/SERVER2019.md`. Existing target baseline is audio 1.6.0.23 with transport/service 1.6.0.21 in WIN2022-CODEX. This change is source-only; no driver/service was installed, no VM was restarted, and Bluetooth radio/pairing were not touched. The physical AS-KRM-WS was not accessed.

## Source finding

Before the edit, `service/src/session.cpp` collapsed `BluetoothGetDeviceInfo` failure and a successful `fConnected == false` response into the same boolean. Each API error therefore incremented the three-sample confirmed-disconnect counter and could trigger session teardown. That conflated unknown state with positive evidence of ACL loss.

The candidate adds `AclDisconnectMonitor` in `service/src/acl_disconnect_monitor.h`. Only successful disconnected responses count; a query error or a confirmed connected response clears the consecutive-negative streak. The service logs the actual Win32 query status at most once per 10 seconds. Three consecutive successful negative responses still cause teardown. The reconnect decision and its retry policy are unchanged.

The one-shot BtAudio action diagnostic now emits `radioConnected=-1` when its accompanying Bluetooth query fails, instead of presenting the zero-initialized field as a confirmed disconnected state. This changes only the log representation, not the Connect/Disconnect action handling.

Real signalling-close paths remain direct: `Cmd::SignalingClosedByDriverEvent` and `Cmd::SignalingClosedByReceiveError` call `teardown()` regardless of ACL query state. The Windows manual Disconnect action still sets the existing `ProfileConnectIntent` latch and tears down. These are separate code paths, not inferred from the ACL monitor.

## Checks run

- `tests/acl_disconnect_monitor.cpp`: passed under Zig 0.15.2 Windows GNU; covers three confirmed negatives, connected → three query errors, disconnected → unknown → disconnected, connected reset, and streak restart.
- Existing `tests/reconnect_intent.cpp`: passed; includes Settings Disconnect latch and confirms it blocks attempts with ACL either up or down until a later explicit Connect.
- `tests/check_session_disconnect_contract.py`: passed; source-contract check confirms driver signalling-close, receive-error and manual Disconnect paths call teardown without consulting the ACL monitor.
- `service/src/session.cpp`: compiled to a temporary object with Zig 0.15.2 Windows GNU, C++17, `-Wall -Wextra -Werror`.
- Full service Zig/GNU compile and link passed again after the one-shot diagnostic correction, in an isolated source copy. `oa2dpsvc.exe` SHA-256 `40B8ABE6C990DC9EFFCBE8B2273E9F2F89A9702A5ED2F63A00CFF88F575C9C88`; output: `C:\Users\astap\AppData\Local\Temp\oa2dp-acl-unknown-review-ace33507d98b4140ba8a2f76f503c1d4\build-zig-service`. `sbc.dll` SHA-256 `49EF9208988FC72E5A8CB29C8A63FA10B281D089D338A9A7496878F77001FA21`.
- `git diff --check`: passed.

The CMake executable was not available in this shell; focused tests were compiled and run directly with the already available Zig toolchain. Full service link is an alternate Zig/GNU build, not an MSVC/WDK release build. The candidate has not been installed or runtime-tested, and the guest baseline remains the recorded .23 audio / .21 transport+service set.

## Files changed for this candidate

- `service/src/acl_disconnect_monitor.h`
- `service/src/session.h`
- `service/src/session.cpp`
- `tests/acl_disconnect_monitor.cpp`
- `tests/check_session_disconnect_contract.py`
- `CMakeLists.txt`

No source commit or driver deployment was made. Existing untracked artifacts and the separate pending trace-sampler edit were preserved untouched.
