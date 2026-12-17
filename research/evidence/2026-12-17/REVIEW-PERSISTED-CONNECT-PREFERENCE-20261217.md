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

The candidate branch already has a read-only peer-state probe, `tools/Get-BluetoothPeerState.ps1`. It uses `BluetoothFindFirstDevice` with `fReturnRemembered=true` and `fIssueInquiry=false`, so it asks Windows for its cached remembered-device list without issuing a radio inquiry. That is a possible independent check when the direct `BluetoothGetDeviceInfo` call fails. The current script matches the displayed name rather than comparing the address internally, so a positive result is only safe if the match count is exactly one. The API documentation lists no supported Windows Server version; validate behavior on the test guest before relying on it in the service.

The P/Invoke struct layout was checked locally on x64 without calling Bluetooth APIs. `Marshal.SizeOf` returned 560 bytes for `A2BBluetoothDeviceInfo`, 40 bytes for `A2BBluetoothSearchParams`, and 16 bytes for `A2BSystemTime`. These match the x64 offsets/sizes derived from the installed Windows SDK 10.0.26100.0 `BluetoothAPIs.h` declarations (device-info lines 268-285; search-params lines 371-384). This validates the diagnostic ABI layout on x64; it does not validate the API's behavior or support on Server 2022.

For the next guest check, `research/tools/Get-BluetoothRememberedState.ps1` now enumerates the cached remembered-device list with inquiry disabled, matches one exact device name, and outputs only enumeration status, match count, and Boolean state. It returns `ENUMERATION=ERROR` rather than interpreting a failed API call as an absent pairing. PowerShell parsing and C# compilation passed locally; the P/Invoke struct sizes again measured 560/40/16 bytes. The validation compiled the definitions only and did not call Bluetooth APIs. Runtime behavior in Server 2022 remains untested.

When the guest test window is available, record a sanitized diagnostic at session stop and start with: `BluetoothGetDeviceInfo` result code; `fRemembered` only when valid; remembered-list enumeration result and exact-match count (compare the address internally but never print it); and the preference enum. During one controlled unpair/re-pair, verify whether the preference clears and whether the new session restores `Unspecified`. If direct lookup fails but remembered-list enumeration positively finds the device, do not clear the preference. If enumeration completes successfully and confirms no matching remembered device, clear it. If both APIs fail, preserve state and report unknown rather than equating failure with unpair.

References: [BluetoothGetDeviceInfo](https://learn.microsoft.com/en-us/windows/win32/api/bluetoothapis/nf-bluetoothapis-bluetoothgetdeviceinfo), [Bluetooth device search parameters](https://learn.microsoft.com/en-us/windows/win32/api/bluetoothapis/ns-bluetoothapis-bluetooth_device_search_params), [BluetoothFindFirstDevice](https://learn.microsoft.com/en-us/windows/win32/api/bluetoothapis/nf-bluetoothapis-bluetoothfindfirstdevice).

## OPPO automatic-reconnect claim boundary

OPPO's current Enco Buds2 product page describes “Instant Auto Connection” only after setup through a pop-up window on a phone. It separately lists pairing mode and compatibility with Bluetooth 5.2-or-lower devices, but does not document the same case-open automatic-connect behavior for Windows Server or for ordinary manual Windows pairing. The owner's case-removal observations remain valuable test evidence, but they do not establish that Windows Server is expected to reproduce OPPO's phone-specific quick-pair flow. Continue to pursue reliable Windows profile reconnection; treat the phone pop-up procedure as a separate pairing path, not an established Windows contract.

Reference: [OPPO Enco Buds2 product page](https://www.oppo.com/in/accessories/oppo-enco-buds2/).

## Portable policy tests on the research host

The existing `tests/reconnect_intent.cpp` and `tests/playback_retry.cpp` were compiled and executed against the current PR worktree source using the available LLVM clang++/lld-link. The host does not have the C++ standard library headers installed, so the test-only build used temporary minimal `cstdio`/`cstdint` headers: the `uint32_t`/`int32_t` aliases were exact 32-bit Windows types, and `fprintf` was a no-op used only for failure labels. Both test programs returned exit code 0 (`reconnect_intent PASS`, `playback_retry PASS`).

This validates only the portable policy state machines and retry deadline arithmetic. It does not compile the Windows service, exercise registry persistence or KS dispatch, test Bluetooth/L2CAP behavior, or verify audible playback in WIN2022-CODEX. Temporary build artifacts are outside the repository under `%TEMP%`; no tracked source or VM state was changed by the test run.
