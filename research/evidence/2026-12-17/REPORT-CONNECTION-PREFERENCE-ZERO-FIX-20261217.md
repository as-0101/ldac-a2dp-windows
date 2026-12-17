# Connection preference zero-value fix — 2026-12-17

## Defect found in the uninstalled 1.6.0.22 candidate

The service writes `ConnectionPreference=0` when it confirms a device was unpaired and clears the per-device reconnect choice. The loader previously returned `UserDisconnected` for every stored DWORD except `1` and `2`, so a stored `0` was reloaded as a permanent manual-disconnect latch. That contradicts the enum and the existing candidate documentation, where `0` means `Unspecified`.

The loader now uses a pure decoder that maps values `0`, `1`, and `2` to `Unspecified`, `AutoReconnect`, and `UserDisconnected`; unknown values still fail closed as `UserDisconnected`. Regression assertions cover all three valid values plus unknown value `99`.

## Build and focused regression result

- Source staged on `WIN2022-CODEX` from this PR worktree; local and staged SHA-256 values matched:
  - `settings_store.cpp`: `B8A879CF7106FB77A011D1F09B386800B9C61F41BFC1AC93FCB3833F64F2CCB2`.
  - `reconnect_policy.h`: `78F8BCABBCA4CB06C546E050CE12CA0EC297F108FA279F647A787DFCC6C83196`.
  - `reconnect_intent.cpp`: `9992820802FF97EF2077BA8A0E4EC4DBD6BD337A1E7F7080EAA436751A18F110`.
- Full service build succeeded with MSVC 14.44.35207.
- Service image: 289,792 bytes; SHA-256 `164ABA465418A5AD6AD7BECD482AA6203516DABED355FA19D02903CBB97FB49B`.
- `tests/reconnect_intent.cpp` compiled and ran; exit code `0` after the added `0/1/2/99` decode assertions.
- Focused test executable SHA-256 `7EB12B024CD0BC236937670BF2133925808CF44088A41A091CBE4FD6172190DF`.
- Candidate binary: `oa2dpsvc-1.6.0.22-pref-zero-fix-candidate.exe` in this directory.

## Runtime scope

This is a source-level correctness fix for the 1.6.0.22 candidate, not a diagnosis or fix for the currently observed Settings Connect failure. The service and drivers installed in the VM remain 1.6.0.21; the candidate was not installed and no service restart, pairing, Bluetooth, audio, or physical-host change was made. The live Settings/KS request boundary, case-wake reconnect, audible output, playback stop/resume, and closed-case retry cost remain unverified.
