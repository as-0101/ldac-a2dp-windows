# OpenA2DP 1.6.x — OPPO reconnect route and endpoint state (2026-12-16)

## Scope and safety
- Test guest: WIN2022-CODEX / Windows Server 2022.
- Installed audio package: 1.6.0.20. Service `oa2dpsvc` running.
- Physical AS-KRM-WS was not changed.
- No driver, pairing, radio, or service changes were made in this investigation.

## Evidence
1. One Settings “Connect” click returned the retry error. A 60-second BTHPORT/Policy ETW run contained only two ETW session-header records; it cannot establish whether Bluetooth events were emitted.
2. The service log had no changed BtAudio request/action counters following that click. To verify the telemetry itself, a non-mutating direct `KSPROPERTY_TYPE_BASICSUPPORT` query (flag 0x200, no GET) to the enabled OA2DP topology interface returned Win32 success, 40 bytes, access flags 0x201. The service then logged topology request count 1, verb 0x200, status 0, and no queued action. Thus the counter path is live, while this Settings click did not reach this KS handler.
3. Read-only guest PnP state while OPPO was in the case: the OpenA2DP MEDIA node and one OA2DP topology interface were present; OPPO/OpenA2DP AudioEndpoint nodes were phantom (`Present=False`). AudioSrv, AudioEndpointBuilder, and oa2dpsvc were running.
4. The synchronized 75-second sample shows Bluetooth API `fConnected=0` throughout, service running, and unchanged service-log length. The owner’s physical removal of the buds during this sample is unconfirmed. Therefore this is not a valid auto-connect pass/fail result.
5. The trace contains only UTC, Bluetooth connection/pairing flags, service state, and service-log byte count; no device address or other personal data.

## Source correlation
The exact 1.6.0.20 source is commit [3382009b](https://github.com/as-0101/ldac-a2dp-windows/commit/3382009b6366a8c435cf51656b0210883f7a9b44), parent [995ebfeb](https://github.com/as-0101/ldac-a2dp-windows/commit/995ebfeb39d237523d91d4e667a94ce9111f9d9c). Both Wave and Topology register Bluetooth one-shot Reconnect/Disconnect as GET+BASICSUPPORT. The service logs consumed actions. The explicit-reconnect code consumes its one-shot intent before attempting L2CAP; when the attempt fails, it does not retain that request for another attempt unless a later ACL connection is observed. This is a source-level recovery limitation consistent with the prior L2CAP timeout observations, but changing retry policy is not yet justified without a synchronized live request and retry trace.

## Current conclusion
The latest Settings failure is reproduced, but its exact boundary remains open. The Settings click was absent from valid KS/action telemetry. No present Core Audio endpoint was registered in the case-state snapshot, which is a plausible reason that Settings did not resolve the KS target; it is not proven to be the cause. The invalid first probe (Win32 87) was corrected; it was a probe-format error, not a driver failure.

## Next discriminating test
After confirming the buds are physically removed from the case and awake, collect one synchronized sample of AudioEndpoint PnP arrival, Bluetooth `fConnected`, the KS topology request counter, service action/return code, and endpoint state. If the endpoint appears but no automatic ACL/profile connection occurs, test one Settings Connect with that endpoint present. Do not remove/re-pair or change the physical host.


## Follow-up physical-state window
A second 90-second synchronized sample completed with 76 periodic rows: Bluetooth `fConnected=0`; OPPO/OpenA2DP AudioEndpoint nodes remained not-present; the OpenA2DP MEDIA node remained present; service stayed running and the log did not change. The owner had been asked to remove and wear the buds during the active capture, but no confirmation was received. Therefore this still cannot be classified as an automatic reconnect failure. No Settings click or adapter action occurred in this window.
