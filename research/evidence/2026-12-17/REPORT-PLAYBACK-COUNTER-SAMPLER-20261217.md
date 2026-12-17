# Playback counter sampler checkpoint — 2026-12-17

## Purpose

Extend the existing read-only Settings/Bluetooth sampler so a later owner-approved playback transition can distinguish endpoint presentation from a live PCM/A2DP data path. New cumulative fields cover PCM format running/stopped, PCM-triggered START outcome, PCM_START and PCM_READ failures, and media TX submission/completion/queue counters. They are parsed from newly appended service-log lines and added to each JSONL sample; the script does not issue Bluetooth, KS, PnP, or audio commands.

## Validation

- Script SHA-256: `70A94973284EFFB40904402A10A36BCEF034AB4ABD93FAC899E1A03F5A4C1774`.
- Copied the script to a unique temporary directory and ran `pwsh.exe -NoProfile -File <copy> -Synthetic`.
- Result: `SYNTHETIC_TEST=PASS rows=3`; synthetic assertions covered PCM START/READ failures, media TX totals, known and unavailable completion baselines, plus JSONL ordering.
- Temporary synthetic output was created under `%TEMP%`, outside the repository.

This validates parser/serialization behavior only. It contains no physical playback or VM trace and does not prove the sound path. The live sampler has not been run during the owner’s reboot/listening check. Keep the installed baseline at audio .23 / transport+service .21 and do not infer behavior from this script-only change.
