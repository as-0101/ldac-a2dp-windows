# Persist connection intent across OpenA2DP sessions

Date: 2026-12-17 (Europe/Kyiv)

## Change

Current service source reset the connection intent when each `Session` was created. DeviceManager destroys a session when the transport interface is removed, so a user-authorized reconnect preference and the explicit Disconnect latch were both lost at exactly that boundary. The service now stores a per-device `ConnectionPreference` DWORD under the existing `HKLM\SOFTWARE\OpenA2DP\Devices\<address>` key:

- `0` / missing: unspecified; a newly paired idle device remains idle.
- `1`: auto-reconnect; restored in a new session after the profile was explicitly connected or previously became active.
- `2`: user disconnected; restored as a hard retry latch until a later explicit Connect.

The service clears stale preference when `BluetoothGetDeviceInfo` succeeds and reports that the device is no longer remembered. A failed registry read or malformed stored value fails closed to the manual-disconnect state; a missing value preserves legacy behavior. No address is written to the new evidence artifact or build logs.

## Validation

- Service candidate compiled on WIN2022-CODEX in an isolated staging folder with MSVC 14.44.35207 using `Build-Service16.ps1`.
- Service image size: 289,792 bytes.
- SHA-256: `F803BD1606B76E92437234E470A972EDB97C01623487FDA3A59910369AB40FAD`.
- `tests/reconnect_intent.cpp` compiled and ran on the same VM: `RECONNECT_INTENT_TESTS=PASS` (exit 0). It covers fresh idle, restored auto-reconnect, restored manual-disconnect latch, and explicit Connect clearing that latch.
- `git diff --check` passed.
- Candidate executable: `oa2dpsvc-1.6.0.22-candidate.exe` in this directory.

## Scope and limitations

This is a service-only candidate, not an installed or field-tested driver release. The live test VM's service/driver were not changed; no service restart, pairing change, direct IOCTL, or physical-host action was performed. Earbuds were reported in their closed case during this work.

A previous Settings Disconnect was not observed reaching the service/KS queue in telemetry, so persistence cannot fix a request that never reaches this handler. The candidate also retains the current 5-second retry cadence while auto-reconnect intent is armed; behavior, duration, and resource use while the earbuds are asleep in the case must be measured before release. The audio endpoint loss/recreation path is not changed by this patch.

## Next discriminating test

After confirming the test VM is still on its known rollback point and the earbuds are awake, install only the service candidate, then perform one explicit Settings Disconnect and verify that the disconnect counter/latch is recorded. Recreate the service session without unpairing and verify no retry occurs; then issue one explicit Connect and verify retries resume and the audio endpoint becomes active. Separately measure closed-case retry count/cadence/resource use. Do not touch AS-KRM-WS.
