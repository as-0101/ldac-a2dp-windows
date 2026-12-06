# BC1 1.6.0.9 — O2 transport load failure report

Date: 2026-12-07. Status: **runtime rejected; normal rollback completed**.

## Test setup

- Guest: WIN2022-CODEX, Windows Server 2022 build 20348.5870; only the isolated transport package 1.6.0.9 was installed.
- TESTSIGNING was already enabled and was not changed. The guest validated the transport catalog with the existing VM test signer. Guest CAT SHA-256: `6B10C74FEE0D6620DFE380973D2E502CA3CFADDF1811758DB4E152415A775A57`.
- The installed transport SYS exactly matched the local `/O2` artifact SHA-256: `9CF5629E78CF5E7F389FA2C78535095A318646BCD0C8F69E3A145C7E2FAAAF74`.
- Audio package, audio SYS, service binary, Bluetooth pairing and VMX were not changed by this transport-only test.

## Result

PnPUtil staged the INF as `oem18.inf` and returned `3010` (restart required). After reboot, SetupAPI selected `oem18.inf` version 1.6.0.9 for the OPPO A2DP service node. The node failed to start with Code 39 / `CM_PROB_DRIVER_FAILED_LOAD`; Kernel-PnP event 411 and `setupapi.dev.log` both report problem status `0xC0000018` (`STATUS_CONFLICTING_ADDRESSES`). There was no matching Code Integrity rejection in the captured diagnostic set.

This reproduces the same load status seen with 1.6.0.8. Explicit clang-cl `/O2` reduced the linked image relative to 1.6.0.8 but did not solve the load failure. Optimization alone is therefore not a fix; the underlying address-range conflict remains undetermined. This result does not establish that `/O2` caused the failure.

An offline PE comparison against the exact 1.6.0.3 SYS copied from the guest found all three images AMD64, with the same preferred base (`0x1C1000000`), dynamic-base enabled, and a populated relocation directory. The valid DIR64 relocation counts were 22 for 1.6.0.3 and 23 for both 1.6.0.8 and 1.6.0.9. The 1.6.0.8/1.6.0.9 builds additionally carry Guard-CF and Terminal-Server-Aware DLL characteristics, and their section layouts/entry RVAs differ. All three import the same WDFLDR binding entry points. None of these metadata differences has yet been causally tied to `0xC0000018`; the exact SYS files and readobj dumps are preserved as `evidence/oa2dp-1.6.0.3-guest-installed.sys` and `evidence/pe-1.6.0.{3,8,9}.txt`.

## Recovery and current state

The failed package was removed with ordinary `pnputil /delete-driver oem18.inf /uninstall` (no `/force`). PnP immediately selected existing 1.6.0.3 `oem16.inf` for the OPPO A2DP service node; the node reports Status OK / ProblemCode 0, and the `oa2dp` service is Running. `oa2dpsvc` is Running. OPPO pairing was retained.

After rollback, the owner used the native Settings Connect action once. The owner reported no functional change. The submitted screenshot shows the card text “Не удалось отключиться” and a Disconnect button, so Settings now presents a connected-like state but the action/audio result is inconclusive. No post-rollback audio playback is confirmed. Do not mark native Disconnect/Connect or audio as accepted.

Read-only WinRM immediately after that attempt confirmed the paired OPPO PnP node on inbox `bth.inf` was OK; its A2DP service node selected `oem16.inf` 1.6.0.3 and was OK; `OA2DP\Render\840F2A13E3E2` was present and OK; and `oa2dp`, `oa2dpaudio`, `oa2dpsvc`, and `bthserv` were Running. This proves the endpoint stack was enumerated on 1.6.0.3, but does not prove live radio connection or audible playback. The owner’s screenshot still reports a failed Disconnect action, so the Settings control remains unaccepted.

## Evidence

- Guest logs before/after staging and rollback: `evidence/1.6.0.9-transport-20261207-000156/`.
- Guest `postboot-diagnostics.json` records the selected INF, Code 39, problem status, Kernel-PnP event 411, and SetupAPI selection/start failure.
- `rollback-oem18.txt` records successful normal removal.
- Current selected driver was read back from `DEVPKEY_Device_DriverInfPath`: `oem16.inf`, version 1.6.0.3; `oa2dp` service image points into that package's DriverStore directory.

## Carry-forward for 1.7

1. Treat `0xC0000018` as an address-range conflict reported during device start; do not infer that it is specifically PE image mapping or a signature rejection. Keep SetupAPI and Kernel-PnP event 411 output for every candidate.
2. Do not use `/O2` as a presumed fix; this controlled transport-only candidate reproduced the same status.
3. Compare linker inputs, relocation directory contents, section layout/alignment, WDK/CRT libraries and generated image metadata against 1.6.0.3. Add stage-specific logging around DriverEntry, WDF EvtDeviceAdd, EvtPrepareHardware, Bluetooth interface query, BRB calls, and audio-child creation to locate the failing phase.
4. Runtime acceptance still requires native Settings Disconnect → Connect on one paired device, correct card labels, and actual audio playback. PnP Status OK alone is insufficient.
