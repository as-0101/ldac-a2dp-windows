# Review: persisted Connect/Disconnect preference on unpair

Date: 2026-12-17. Read-only source review; no VM, Bluetooth, driver, service, or pairing changes.

## Scope

Reviewed experimental source branch `research/oppo-endpoint-path-20261217` (commit `0b34b441f365c79c1c43272b50ffa372aa6ea2c2`), which adds a registry-backed per-address `ConnectionPreference`. This source candidate is not installed in `WIN2022-CODEX`; the guest remains at the previously reported 1.6.0.21 runtime. The issue below is a code-path risk, not an explanation proven for the owner's current failure.

## Finding

- `service/src/session.cpp:146-154`: `Session::stop()` clears the saved preference only if `BluetoothGetDeviceInfo(nullptr, &bdi)` returns `ERROR_SUCCESS` **and** `fRemembered` is false.
- `service/src/session.cpp:903-914`: session startup loads the saved preference. A failed Bluetooth query does not prevent restoration of that value.
- `service/src/settings_store.cpp:88-104`: a missing preference maps to `Unspecified`, but registry read errors and malformed values fail closed as `UserDisconnected`.
- Microsoft documents that `BluetoothGetDeviceInfo` requires a previously identified remote device and can return `ERROR_NOT_FOUND` when the radio is unknown; a failed query is therefore not equivalent to a successful query that reports `fRemembered == false`.

Consequently, if the unpair/removal window makes `BluetoothGetDeviceInfo` fail, the candidate leaves a saved `UserDisconnected` latch in place. A later session for the same address can restore that latch and suppress Connect retries even after fresh pairing. Conversely, clearing the preference on every query failure would be unsafe because a transient radio/query error could erase a valid explicit Disconnect. The code needs an observed, unpair-specific invalidation signal or a different state ownership model before this persistence change is considered release-ready.

## Evidence boundary and next discriminator

This is a conditional source-derived failure mode. No current guest preference value or API return code was read during unpair/re-pair, and the experimental branch has not been runtime-validated. Do not install this candidate on the strength of this review.

When the guest test window is available, add/read a sanitized diagnostic at session stop and start containing only `BluetoothGetDeviceInfo` result code, `fRemembered` when valid, and preference enum (no Bluetooth address). During one controlled unpair/re-pair, verify whether the preference is cleared and whether the new session restores `Unspecified`. If the API query fails and `UserDisconnected` remains, repair the unpair invalidation path; if it succeeds with `fRemembered=false` and clears correctly, this hypothesis is ruled out for that run.

Reference: [BluetoothGetDeviceInfo](https://learn.microsoft.com/en-us/windows/win32/api/bluetoothapis/nf-bluetoothapis-bluetoothgetdeviceinfo).
