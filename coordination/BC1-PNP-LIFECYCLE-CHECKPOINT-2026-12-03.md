# TASK011 BC1 lifecycle checkpoint — 2026-12-03

## Source and build

The exact project archive `TASK011-Windows-source-BC1.zip` was verified (SHA-256 `EBA01614AF3FF36C775A72076AC9E88D77973D5D899D1107C536865F061DB586`). The candidate preserves the original extraction; all 77 source-manifest entries match.

The service now registers Configuration Manager notifications for each transport/audio handle. On `DEVICEQUERYREMOVE`, it stops new session work, cancels pending I/O, drains workers and closes handles before returning success. `DEVICEQUERYREMOVEFAILED` restarts the session; removal actions drain it and interface re-arrival can start a new session. Source patch SHA-256: `93508CD45DDC36C7AEC770C7AF56B5363847E39B6ECABF348681D31551D0D4DF`.

Full x64 RelWithDebInfo build succeeded using MSVC 19.44 and SDK/WDK 10.0.26100 targeting Windows 10.0.20348. The package contains the two SYS drivers, service, SBC DLL, tools, INF files and PDBs. CTest passed 4/4 (core, lifecycle, reconnect, encoders). Outputs are unsigned; no CAT was generated. The MSVC SBC compatibility change is limited to project CMake configuration; upstream SBC source is unchanged.

## Controlled VM result

Only the new `oa2dpsvc.exe` and `sbc.dll` were installed in the isolated test VM, after preserving and verifying rollback copies. Kernel drivers, pairing, TESTSIGNING and other security settings were not changed.

One controlled Configuration Manager API eject returned `CR_SUCCESS`; service logs show query-remove session drain, closure, and interface removal. This exercises the PnP callback path. The non-removable transport then reported Code 47 (prepared for eject). Re-enumeration did not clear it; one reboot of the test VM restored the transport (ProblemCode 0), OPPO/audio PnP nodes and running service. Microsoft describes Code 47 as a device prepared for removal but not yet physically removed.

## Acceptance still open

No Windows Settings Disconnect/Connect/Remove/re-pair cycle has yet been completed with the updated service, and the owner has not confirmed audible playback after this update. The API eject is not proof that the Settings controls work. Point B is therefore **not reached**.

## Artifacts

Drive project folder:
- Evidence archive: [TASK011-BC1-EVIDENCE-20261203.zip](https://drive.google.com/file/d/1qaEoWhf8rgqwRqxpsCnC1kqpUzUHoqpN/view)
- Runtime report: [TASK011-BC1-PNP-RUNTIME-RESULTS.md](https://docs.google.com/document/d/1_Hc-upAXhQ1Tkxtz3f15CjVhCsA0C8Vb/edit)
- Built source patch: [TASK011-BC1-PNP-LIFECYCLE-BUILT.patch](https://drive.google.com/file/d/1RZTYPNAYl8svZvwW_2Yj6k1gsqMdfq62/view)
- Patch manifest: [TASK011-BC1-PNP-LIFECYCLE-BUILT-MANIFEST.json](https://drive.google.com/file/d/1nWeYhO3aFV5BfRbcESwjqHjo8t1Sz3QS/view)

Evidence archive SHA-256: `1B195EC4B6CF306C73A2555F6357CD3C4C34F5CD53942359A352833E74B772A9`; all 22 entries in its internal hash list verify. Local result: `C:\\A2DP-Research\\TASK011-BC1-PNP-RUNTIME-RESULTS.md`.

## References

- Microsoft [CM_PROB_HELD_FOR_EJECT](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/cm-prob-held-for-eject)
- Microsoft [CM notification actions](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/ne-cfgmgr32-cm_notify_action)
- Microsoft [services interacting with devices](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/best-practices-win32services-interacting-with-devices)


## Owner-reported UI results and next diagnostic

The owner reports that Windows Settings now removes the paired OPPO entry successfully; it can be rediscovered/re-paired, and audio is audible when it initially connects. After volume notification sounds stop, output goes silent in about 2–3 seconds and did not return in the reported attempt. Settings Disconnect leaves the item displayed as connected; Bluetooth on/off toggling appears not to interrupt Bluetooth operation. These are owner observations, not independently captured guest telemetry.

Source correlation: BC1 `session.cpp` deliberately sends AVDTP SUSPEND after 3000 ms when the audio endpoint reports not RUNNING. A subsequent RUNNING event should trigger AVDTP START when the service is not streaming. Thus the observed delay matches intended idle suspension; resume failure remains unproven until the guest log captures a fresh RUNNING event, START accept/reject and media packets. The BC1 source does not implement Bluetooth radio toggling; the Settings radio switch is an adapter/radio-management path, separate from this A2DP service. Disconnect and radio behavior need guest state/log evidence. No new pairing reset was performed.


## KS controls and radio evidence

Static BC1 source review finds no `KSPROPSETID_BtAudio`, `KSPROPERTY_ONESHOT_DISCONNECT` or `KSPROPERTY_ONESHOT_RECONNECT` support; the custom Wave filter registers only the two PIN proposed-format properties. Microsoft Kernel Streaming guidance says Bluetooth audio filters should implement one-shot disconnect/reconnect; the Microsoft SysVAD HFP sample forwards those properties to BTHHFP disconnect/connect IOCTLs. This is a credible compatibility gap, but no trace yet proves the Windows Settings A2DP card uses that property, and HFP IOCTLs are not applicable to the BC1 A2DP transport. Next step: capture the KS request for one Settings Disconnect before designing an A2DP-specific service bridge.

BC1 also contains no radio-management implementation. The Bluetooth master switch uses the separate Windows radio/adapter path; read back Radio.State and Intel adapter PnP state around one switch action. BC1's 3000 ms idle SUSPEND matches the owner's observed delay; resume remains unproven until sustained playback after idle is traced through endpoint RUNNING, AVDTP START accept/reject and media packets. No pairing reset was run.

References: https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/kernel-streaming-considerations ; https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-disconnect ; https://learn.microsoft.com/en-us/uwp/api/windows.devices.radios.radio?view=winrt-22000
