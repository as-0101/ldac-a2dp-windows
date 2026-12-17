# OPPO idle snapshot with earbuds in closed case — 2026-12-17

Read-only 10-second sampler run in guest `WIN2022-CODEX` after owner reported placing both OPPO Enco Buds2 in their case and closing the lid. No UI action, Bluetooth operation, pairing change, service restart, driver change, or physical host change was performed during this sample.

- Window: 2026-12-17 14:17:51.904–14:18:02.727 +03:00
- Samples: 8; Bluetooth API succeeded in 8/8.
- Bluetooth state: remembered/authenticated; ACL connected in 0/8.
- OpenA2DP service: Running.
- Core Audio render endpoint: Absent at end of sample.
- `oa2dpctl`: unavailable to this sampler because no executable path was found in the guest; this field is not used to infer transport state.
- Address and raw service log text are excluded from the JSONL artifact.

This is an idle-state baseline only. It does not test wake-up, reconnect, or audio recovery. The sanitized raw sample is `oppo-idle-in-case-20261217.jsonl`.
