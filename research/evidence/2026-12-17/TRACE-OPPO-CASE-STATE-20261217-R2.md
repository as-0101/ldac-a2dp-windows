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

## Test implication

The next useful physical test still requires the owner present and the earbuds awake. First record the current counter baselines, then use exactly one native Settings Connect. Only if no BtAudio action appears should a separate direct-filter RECONNECT be considered, followed by ACL, endpoint, AVDTP/media, and owner-confirmed audible checks. Do not send a one-shot while the buds remain asleep in the closed case.
