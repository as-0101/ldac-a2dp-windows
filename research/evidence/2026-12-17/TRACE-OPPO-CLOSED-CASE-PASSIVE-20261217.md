# OPPO closed-case passive baseline — 2026-12-17

## Scope

Read-only 90-second sample on WIN2022-CODEX. The owner reported that the OPPO earbuds were in their closed case and was away from the workstation. No Settings click, playback action, radio toggle, pairing action, service change, or driver change was part of this capture. This is a passive baseline, not a connect test and not a test of wake behavior.

## Capture

- Guest file: `C:\A2DP-Research\TRACE-OPPO-RESUME-CONNECT-20261217.jsonl`
- Window: 2026-12-17 07:35:16.47Z–07:36:46.05Z (about 89.6 seconds; 88 samples)
- OpenA2DP transport/audio drivers: 1.6.0.21; `oa2dpsvc` remained Running.
- Bluetooth API state remained `Connected=False`, `Remembered=True`, `Authenticated=True`.
- OPPO Bluetooth node and OpenA2DP MEDIA child remained present.
- AudioEndpoint remained absent (count 0).
- `oa2dpsvc.log` remained 199,337 bytes with last write at 07:30:42.988Z; no service-side event was observed during the sample.

## Interpretation and limits

There was no observed connection transition, endpoint creation, or audio session during this interval. Because the earbuds stayed in the closed case and no user action occurred, this says only that the VM stayed in its disconnected baseline; it does not test whether the driver reconnects to awake earbuds, nor does it identify the failed Settings Connect route. Do not use this passive capture as evidence for or against the previous manual Disconnect behavior.

The next discriminating runtime test still requires the owner present, earbuds awake/out of the case, and one timestamped Settings Connect while sampling the Bluetooth ACL, OpenA2DP BtAudio counters/actions, signaling result, and endpoint state. Until then, continue with local source review only.
