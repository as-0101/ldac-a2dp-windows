# Codex checkpoint — R2 teardown status preservation (2026-12-05)

Current live queue was reread from branch `coordination/server2019`. It rejects 1.5.0 lifecycle behavior and requires development from the exact verified audible 1.3.0 source. The local 0.1.3.0 rollback set contains INF/SYS/CAT but no matching source/PDB; accessible source snapshots identify base `167ebc0e2c89fec570eec535fefdade72bd9e416`. The candidate below is diagnostic, not a 1.3.0 rebuild or release candidate.

## R2 change

Isolated source: `C:\A2DP-Research\TASK011-167EBC0E-PNP-BASE-R1-CANDIDATE-20261205`.

- `Oa2dpUnregisterServer` now returns the first NTSTATUS failure and retains `ServerHandle` / `PsmRegistered` unless the relevant unregister BRB succeeds.
- Re-registration avoids duplicating retained state; an accepted server-register response without a handle is treated as failure.
- `Oa2dpCloseAllChannels` tries media and signaling close and reports failure.
- `EvtReleaseHardware` logs cleanup failures and returns a failed cleanup status rather than unconditional success.
- No BRB timeout followed by early memory release was added. WDF documents that timeout triggers cancellation and a target can complete in the race before cancellation; the BTHPORT BRB buffer/request lifetime remains unproven.

## Verification

- `driver.c` and `l2cap.c`: clang-cl 23.1.6 x64 COFF compile succeeded with WDK 10.0.28000.0, SDK 10.0.26100.0, KMDF 1.15 and `/W4`. Zero warnings were attributed to project source; WDK/SDK headers produce 117 warnings per translation unit.
- Portable AVDTP harness: 137 checks, zero failures (custom process exit 137 encodes check count; 1000+failure count encodes failure).
- Source manifest: 77 entries, zero mismatches.
- WIN2022-CODEX WinRM TCP 5985 failed. No VM install/test or system/security changes occurred. No full SYS/EXE/CAT package or runtime/audio result is claimed.

Local evidence: `TASK011-REWORK-CHECKPOINT-20261205.md`, `HANDOFF.md`. Next: obtain exact 1.3.0 source lineage, transplant only verified deltas, then controlled PnP remove/reconnect and idle-resume tests in the authorized VM when available.
