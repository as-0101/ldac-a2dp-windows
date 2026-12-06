# BC1 1.6.0.8 — Windows Settings action candidate report

Date: 2026-12-06. Status: **test candidate; runtime acceptance incomplete**.

## Reproduction and baseline

The owner screenshot shows WIN2022-CODEX (Windows Server 2022 build 20348) with the Settings Bluetooth card for OPPO Enco Buds2 displaying “Не удалось отключиться” after a native Settings Disconnect press. Read-only WinRM inspection confirmed `oa2dpsvc` running and active OpenA2DP transport/audio PnP packages 1.6.0.3 (`oem16.inf`, `oem17.inf`). The paired OPPO PnP node and its endpoint were enumerated, but this baseline does not establish live ACL, AVDTP, or audio state.

## Source findings addressed in 1.6.0.8

The 1.6.0.7 source exposed the documented one-shot Bluetooth profile actions only on Topology, while Windows Settings can dispatch to the endpoint-resolved WaveRT interface before falling back to Topology. The service also consumed queued actions only after `audio_ready_`, which depends on negotiated media/PCM startup; that can prevent a cold-state Connect from being consumed. These are source-level defects consistent with the reproduction, not proven sole causes.

The 1.6.0.8 candidate:

- registers and handles one-shot reconnect/disconnect on both WaveRT and Topology through a shared serialized queue;
- separates control readiness from media/PCM readiness and retries control-interface discovery while the endpoint is present;
- reads pending Settings actions when control is ready, even when streaming is not;
- preserves an explicit disconnect latch and gates stale peer-open/stream-start paths.

No custom radio IOCTL, fake Settings state, pairing reset, or forced PnP removal was added. Windows remains responsible for the radio/ACL phase.

## Build and package evidence

- 10/10 kernel translation units compiled with clang-cl and WDK 10.0.28000.0; both SYS and PDB images linked.
- `oa2dpsvc.exe` and `sbc.dll` compiled using Zig 0.15.2 for x86_64 Windows GNU with the existing SBC 2.1 dependency. This is not an MSVC release build.
- Both catalogs were generated for `ServerFE_X64` and signed inside the authorized test VM with its existing test signer `CFDFBA12BD90C9718385B4F226D040B90C60FAB5`. The private key is not exported.
- CAT-to-SYS verification with SignTool `/pa /c` succeeded for both packages. `/kp` is unsuitable for this VM test certificate because it demands a Microsoft root; that check was not used as a test-signing acceptance test.
- Package `OpenA2DP-BC1-1.6.0.8-test-signed-20261206.zip`, SHA-256 `0514E84C994E1140055825AFFE8DF57E071D51BE7417485EAD45D40D1DEC44FF`.
- Installer now accepts PnP success code 3010 as “reboot required”; initial attempt exposed this script defect after transport package `oem18.inf` had already staged. The audio package later staged as `oem20.inf`, and service was restored to Running.

## Runtime status

After both packages were staged, pre-reboot readback showed transport 1.6.0.8 (`oem18.inf`), audio 1.6.0.8 (`oem20.inf`), and `oa2dpsvc` Running. Windows requested a restart for transport replacement. Before that restart, PnP reported transport `Error` and the MEDIA/audio endpoint `Unknown`; a bounded snapshot and events were saved under the rollback directory.

A guest restart was requested and returned success. Three minutes later, WIN2022-CODEX still answered ping but TCP 5985, 5986, 3389 and 445 were closed. Therefore post-boot driver load, Settings state, button cycles, and audio are **not yet confirmed**. This alone does not prove a boot failure. Owner was asked to run a single-line in-guest status command that starts WinRM only if stopped and reports the service, listeners, driver versions, and PnP state. No power reset or VMX modification was performed.

Rollback record: `C:\ProgramData\OpenA2DP\rollback\BC1-1.6.0-20261206-225251`. It preserves the previous service tree, original package inventory/PnP snapshot, and installation logs. Existing 1.6.0.3 driver packages remain staged; rollback uses ordinary package removal only.

## 1.7 carry-forward

Keep control-plane readiness independent of PCM/media readiness. One-shot action admission is not success: instrument target KS filter, action queue/consumption, AVDTP channel close/open completion, Windows ACL/PnP state, endpoint state, and actual Settings card label. Treat catalog validation, installation, and PnP enumeration separately from verified disconnect/reconnect. Accept 1.6.0.8 only after the same paired OPPO completes Settings Disconnect → Connect → Disconnect → Connect, the card label changes each time, and audio is confirmed after reconnect. Also check no spontaneous reconnect during explicit disconnect.

