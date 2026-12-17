# Persist connection intent across OpenA2DP sessions

Date: 2026-12-17 (Europe/Kyiv)

## Change

Current service source reset the connection intent when each `Session` was created. DeviceManager destroys a session when the transport interface is removed, so the desired reconnect preference and explicit Disconnect latch were both lost at that boundary. The candidate stores a per-device `ConnectionPreference` DWORD under the existing `HKLM\SOFTWARE\OpenA2DP\Devices\<address>` key:

- `0` / missing: unspecified; a newly paired idle device remains idle.
- `1`: auto-reconnect; restored in a new session after the profile was explicitly connected or previously became active.
- `2`: user disconnected; restored as a hard retry latch until a later explicit Connect.

A per-address preference is cleared only when `BluetoothGetDeviceInfo` succeeds and confirms the device is no longer remembered, including the session stop path after a PnP removal. Ordinary disconnects leave the device remembered and preserve the preference. Missing registry data preserves legacy behavior; access/read errors or malformed values fail closed to the manual-disconnect state.

## Validation

- Service candidate compiled on WIN2022-CODEX in an isolated staging folder with MSVC 14.44.35207 using `Build-Service16.ps1`.
- Service image size: 289,792 bytes.
- Final SHA-256: `D0EC5376797A04AA4ADC5B59E577258AF6CFC51E24292B4290BFD8E7D5336A06`.
- `tests/reconnect_intent.cpp` compiled and ran on the same VM: `RECONNECT_INTENT_TESTS=PASS` (exit 0). It covers fresh idle, restored auto-reconnect, restored manual-disconnect latch, and explicit Connect clearing that latch.
- `git diff --check` passed.
- Candidate executable: `oa2dpsvc-1.6.0.22-candidate.exe` in this directory. This is a service-only candidate against the unchanged 1.6.0.21 driver source; it is not an installed release.

## Scope and limitations

The live test VM's service/driver were not changed; no service restart, pairing change, direct IOCTL, or physical-host action was performed. Earbuds were reported in their closed case during this work.

A previous Settings Disconnect was not observed reaching the service/KS queue in telemetry, so persistence cannot fix a request that never reaches this handler. The candidate retains the current 5-second retry cadence while auto-reconnect intent is armed; behavior, duration, and resource use while earbuds sleep in the closed case must be measured before release. Whether the PnP removal stop path sees the cleared remembered state during unpair is unverified and must be confirmed in the test VM. The audio endpoint loss/recreation path is not changed by this patch.

## Retry cadence and expected closed-case cost (source-level, not a live measurement)

- `kReconnectPollMs` is 5,000 ms. When `ProfileConnectIntent::should_attempt()` is true, the session advances the next deadline by 5 seconds before synchronously calling `connect_signaling()`.
- `Transport::open_channel()` waits up to 15,000 ms for the open-channel IOCTL. Therefore an immediately returned error can lead to at most about 12 signaling-open attempts per minute while intent stays armed; if each IOCTL consumes its full timeout, the rate is at most about 4 per minute. Previously observed Win32 121 returned in 4–5 ms, so the fast-failure case is plausible, but the candidate's closed-case rate and actual CPU/radio cost are not measured.
- After an explicit Disconnect is successfully recorded, `should_attempt()` remains false even when Bluetooth ACL is true. The 5-second loop still samples `BluetoothGetDeviceInfo`; it should issue zero signaling-open IOCTLs until explicit Connect. This distinction must be verified from candidate service log/diagnostics in the guest.
- These are code-derived bounds, not measurements on 1.6.0.22. The installed VM remains 1.6.0.21 and no new connection attempt was made while the buds were in the case.

## Existing paired-device migration precondition — 2026-12-17 10:53 UTC

A read-only query of the guest's `HKLM\SOFTWARE\OpenA2DP\Devices` key found zero device subkeys and therefore no persisted `ConnectionPreference` for the already-paired OPPO. The installed 1.6.0.21 service predates this candidate preference. On first startup, 1.6.0.22 will interpret the missing value as `Unspecified`; it will not proactively open signaling solely because the device remains paired. Before using this candidate to judge case-to-ear recovery, the candidate must first observe an explicit Connect action or a real successful ACL/profile connection and persist `AutoReconnect`. If neither occurs, a lack of reconnect after removing the buds from the case would be expected from this migration state and would not test the intended retry policy. Do not seed `AutoReconnect` manually for the owner's normal-flow test because that would bypass the user connection path under investigation.

A prior static audit said to defer intent persistence until another awake-device trace. This candidate tests that source-level Session/PnP boundary as an isolated, uninstalled experiment; it does not claim the boundary caused the user's observed failure.

## Next discriminating test

With the buds awake and test VM rollback captured, install only the service candidate. First observe one Settings Disconnect and verify the disconnect counter/latch is recorded. Recreate the service session without unpairing and verify no retry occurs. Then issue one explicit Connect and verify retries resume and the endpoint becomes active. In a separate pass, delete/unpair and pair again to verify stale manual intent is cleared. Finally measure closed-case retry count/cadence/resource use. Do not touch AS-KRM-WS.
