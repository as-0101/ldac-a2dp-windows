# WIN2022-CODEX read-only snapshot — OPPO in closed case (R2)

Observed: 2026-12-17 11:31 guest local time.
Physical state: owner reported OPPO Enco Buds2 in the closed case.
Scope: read-only WinRM snapshot. No Bluetooth operation, audio playback, pairing, service change, driver change, or host access.

## Guest state

- Guest: WIN2022-CODEX.
- Bluetooth Support, Windows Audio, Windows Audio Endpoint Builder, and `oa2dpsvc`: Running.
- Present PnP devices: `OPPO Enco Buds2` (Bluetooth, OK), `OpenA2DP Bluetooth Audio Transport` (Bluetooth, OK), and `OpenA2DP Bluetooth Headphones` (MEDIA, OK).
- Installed OpenA2DP transport and audio signed-driver versions: 1.6.0.21.
- Present Core Audio `AudioEndpoint` PnP count: 0.
- No Bluetooth ACL API sample was taken in this read.

## Service diagnostics

At 11:18:09 the service log recorded:

- BtAudio topology properties: count 1; property ID 0; verb `0x00000200` (BASIC_SUPPORT); value bytes 64; status success.
- BtAudio RECONNECT requests: 0; DISCONNECT requests: 0.
- Queue accepted: 0; rejected: 0; actions taken: 0.
- Diagnostic take polls: 26,043.

This is consistent with the earlier direct-filter BASIC_SUPPORT probe. It contains no connect/disconnect action. At the 11:31 snapshot, the endpoint remained absent while the audio miniport's parent PnP device stayed present and OK. The capture does not explain why AudioEndpointBuilder has not enumerated a render endpoint, and it does not test wake or sound.

## Follow-up point sample at 11:38 +03

At 11:38:18 +03, while the owner reported the buds in the closed case, a read-only Bluetooth API query returned `fConnected=false`, `remembered=true`, and `authenticated=true`. The OPPO Bluetooth node, OpenA2DP transport, and OpenA2DP MEDIA child were present and OK. The Core Audio MMDevice API enumerated one render endpoint total and returned `MATCH_COUNT=0` for OpenA2DP. A generic registry scan found one render `DeviceState=8` entry, but it was not correlated with OPPO and is not evidence of a retained OpenA2DP endpoint. `oa2dpsvc` was Running, and its log remained at 199,761 bytes with last write 11:18:09. No Bluetooth action was issued. This records a single in-case snapshot only; it is not an auto-connect or playback test. Sanitized JSON: [`TRACE-CASE-STATE-1138-20261217.json`](TRACE-CASE-STATE-1138-20261217.json).

### Correction to the initial 11:38 summary

The first note inferred an OpenA2DP `UNPLUGGED` endpoint from a registry `DeviceState=8` value. A direct Core Audio MMDevice enumeration in the immediate follow-up returned `MATCH_COUNT=0 RENDER_ENDPOINTS_ENUMERATED=1`; the generic registry entry could not be mapped to OPPO. The endpoint claim is withdrawn. Current evidence is that no OpenA2DP render endpoint was enumerated by MMDevice after the VM restart.

## Direct KS reachability after correction

At 11:44:57 +03 the read-only Bluetooth API still returned `fConnected=false`, `remembered=true`, and `authenticated=true`; Core Audio again returned `MATCH_COUNT=0 RENDER_ENDPOINTS_ENUMERATED=1`. A single `BASIC_SUPPORT` query to the one present `TopologyOa2dp` KSCATEGORY_AUDIO interface returned Win32 0 and 40 bytes. The service's subsequent diagnostics snapshot at 11:43:12 recorded topology property count increasing from 1 to 2, with id 0, verb `0x00000200`, value size 64, and status success. Reconnect/disconnect request counts, accepted/rejected queue counts, and actions taken all remained 0. Thus direct KS filter reachability is proven without a Core Audio endpoint; the native Settings route remains unproven. No Bluetooth action was sent. The corrected sanitized JSON has been extended with this follow-up.

## Test implication

The next useful physical test still requires the owner present and the earbuds awake. First record the current counter baselines, then use exactly one native Settings Connect. Only if no BtAudio action appears should a separate direct-filter RECONNECT be considered, followed by ACL, endpoint, AVDTP/media, and owner-confirmed audible checks. Do not send a one-shot while the buds remain asleep in the closed case.

## Same-minute endpoint vs KS confirmation (11:35 guest local time)

Two additional read-only probes ran sequentially in the same WIN2022-CODEX session:

- Core Audio/MMDevice probe: `MATCH_COUNT=0 RENDER_ENDPOINTS_ENUMERATED=1`.
- Direct KSCATEGORY_AUDIO topology probe: `TOPOLOGY_MATCHES=1 PATH_ENUMERATION=OK`.

This confirms at the current snapshot that Windows does not enumerate the OpenA2DP render endpoint through MMDevice, while the OpenA2DP topology KS interface itself remains present. Neither command issued a BtAudio property action. No Bluetooth ACL sample was taken; no connect/disconnect, playback, pairing, service, or driver action occurred.
