# Bounded Bluetooth ETW recorder readiness — 2026-12-17

Target: `WIN2022-CODEX` only. No Bluetooth device, radio, pairing, service, driver, or playback action was issued.

## Recorder validation

- The reusable PowerShell recorder parsed with zero syntax errors on the research host.
- A 10-second guest smoke (`DotOPPO-Smoke20261217A`) started at 2026-12-17 11:47:25.873 UTC (14:47:25.873 +03) and stopped at 11:47:36.340 UTC. `logman query -ets` confirmed the session active before and after; it was absent after stop.
- ETL size was 8 KiB. `tracerpt` decoded two EventID 0 session headers, zero payload records, and zero lost events. This idle smoke validates bounded start/stop and decode only; it does not count as a Bluetooth event positive control.
- The existing historical positive control remains the only positive payload proof so far: `ETW-POSITIVE-CONTROL-OPPO-BTH-20261217.md` records BTHPORT EventID 244 and Bluetooth Policy EventID 10 from a prior ETL on this guest.

## Current awake-peer capture

A fresh 90-second `DotOPPO-Wake20261217A` session was then started at 2026-12-17 11:48:01.143 UTC (14:48:01.143 +03). `logman query -ets` independently confirmed it active. It is intended to capture the owner taking the earbuds out of the closed case and wearing them, without a Settings click. The capture must be stopped and decoded before interpreting ACL, HCI, or Policy results. If it produces no payload, that is inconclusive; do not repeat Connect or infer absence of a stack event from an empty trace.

Raw ETL and decoded XML remain on the guest because their payload may contain device identity. Only sanitized event counts and state snapshots should be published.
