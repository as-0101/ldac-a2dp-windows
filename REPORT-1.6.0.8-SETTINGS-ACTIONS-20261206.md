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

After restart, read-only WinRM confirmed transport 1.6.0.8 (`oem18.inf`) selected for the OPPO A2DP child but not loaded: PnP Code 39 / `CM_PROB_DRIVER_FAILED_LOAD`. `setupapi.dev.log` records `problem status 0xC0000018` (`STATUS_CONFLICTING_ADDRESSES`) after the normal query-remove/start sequence. The transport service is stopped. Code Integrity has no matching rejection, so this is not evidenced as a signature block. OPPO's paired PnP node remains `OK` with ProblemCode 0; no pairing reset was made. The render child continued to use 1.6.0.3 (`oem17.inf`); 1.6.0.8 audio (`oem20.inf`) was staged but not active. Render and AudioEndpoint nodes were `Unknown` while transport failed.

The actual guest DriverStore image hashes were read back: 1.6.0.8 transport `8A2BEAA6086E28697B4E785DF6191EE47231285614DC3A17A2E41A931420DE93` (29,696 bytes), and staged 1.6.0.3 transport `340634240D400356C3A4761062F7085BFE0D777BB6A4529AA30A23CE25129B46` (22,016 bytes). The 1.6.0.3 image was copied to the local `evidence` folder; it is AMD64, relocatable, dynamic-base, preferred ImageBase `0x1C1000000`, SizeOfImage 45,056, `.text` VirtualSize `0x2E26`. The failed 1.6.0.8 image is also relocatable/dynamic-base and uses the same preferred ImageBase, so the shared base alone is disproven as the cause. Its SizeOfImage is 53,248 and `.text` VirtualSize `0x4816`. Exact root cause of `STATUS_CONFLICTING_ADDRESSES` remains undetermined.

The Kernel-PnP Driver Watchdog log has earlier 10-second event-queue/start processing warnings for `oa2dp` and `oa2dpaudio` (Dec 5); these are a separate, potentially relevant stall signal, not proof they caused the Dec 6 load failure.

The packaged normal rollback was then executed against `C:\ProgramData\OpenA2DP\rollback\BC1-1.6.0-20261206-225251`. Preflight checked the marker and exact new-package list. Windows successfully removed only `oem18.inf` and `oem20.inf` using ordinary `/uninstall` package removal; no `/force` was used. Original `oem16.inf`/`oem17.inf` 1.6.0.3 and OPPO pairing remain. The backed-up service tree and registry configuration were restored. After reboot, `oa2dpsvc` is Running, 1.6.0.3 packages remain staged, OPPO is paired/OK, and the render and audio endpoint nodes are `Unknown` pending a live profile connection. Post-rollback audible playback and Settings button behavior have not yet been reverified.

As a compile-only hypothesis probe, all 10 driver translation units were rebuilt with explicit clang-cl `/O2` in isolated `build-o2-1.6.0.9`; both SYS/PDB images linked. The transport image is 49,152 bytes with `.text` VirtualSize `0x3256`, smaller than 1.6.0.8 but still larger than the 1.6.0.3 image. It has not been packaged, signed, installed, or runtime tested. This does not establish optimization or image layout as the cause.

## 1.7 carry-forward

Keep control-plane readiness independent of PCM/media readiness. One-shot action admission is not success: instrument target KS filter, action queue/consumption, AVDTP channel close/open completion, Windows ACL/PnP state, endpoint state, and actual Settings card label. Treat catalog validation, installation, and PnP enumeration separately from verified disconnect/reconnect. Accept 1.6.0.8 only after the same paired OPPO completes Settings Disconnect → Connect → Disconnect → Connect, the card label changes each time, and audio is confirmed after reconnect. Also check no spontaneous reconnect during explicit disconnect.

