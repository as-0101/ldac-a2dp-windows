# OPPO idle transport baseline in closed case — 2026-12-17

Read-only 10-second sampling in guest `WIN2022-CODEX` after the owner reported both earbuds in the closed case. This sample adds the installed OpenA2DP control-plane status to the previous baseline. No pairing, connection, radio, service, driver, or playback operation was issued during the window; the physical host was untouched.

- Window: 2026-12-17 14:20:16.183–14:20:27.547 +03:00.
- 8 samples; Bluetooth API success 8/8; ACL connected 0/8; remembered/authenticated true.
- `oa2dpsvc`: Running; installed transport/render drivers: 1.6.0.21.
- `oa2dpctl`: `connecting`, 0 Hz, 0 channels, 0 bits, 0 kbit/s; quality level 0.
- Core Audio render endpoint: Absent at end of sample.
- Address is redacted in each JSON row; raw service log text is not recorded.

This is a closed-case idle baseline, not a reconnect attempt. It confirms that the control-plane word `connecting` does not mean a Bluetooth ACL, configured media stream, endpoint, or audible output exists. Raw guest trace remains on `WIN2022-CODEX`; only this sanitized JSONL is published.
