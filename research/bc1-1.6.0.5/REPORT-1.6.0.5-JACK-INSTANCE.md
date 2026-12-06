# BC1 1.6.0.5 — Jack property instance decoding

Date: 2026-12-06  
Status: isolated source candidate; all driver translation units compiled, both SYS images linked, both ServerFE_X64 catalogs generated. Catalogs unsigned. No install or Windows runtime test. Findings are published under 1.6.x.x so the separate 1.7.x.x architecture can selectively reuse them.

## Defect evidence

The 1.6.0.4 audio topology handler treated the Jack property instance as a complete KSP_PIN and rejected requests whose Request->InstanceSize was less than sizeof(KSP_PIN). Microsoft SYSVAD's PropertyHandlerJackDescription and PropertyHandlerJackDescription2 instead check for sizeof(ULONG) and read the first ULONG as PinId. Jack property dispatch supplies a pin ID in the instance payload; rejecting payloads that contain the valid PinId but not the entire KSP_PIN structure can prevent Jack Description/Jack Description2 requests from returning, and can suppress Windows endpoint presence/state refresh. This is a source-contract mismatch supported by direct comparison with the current Windows-driver-samples implementation; we have not yet observed the exact failing request in this VM, so runtime causality remains unproven.

Reference: [Microsoft SYSVAD mintopo.cpp](https://github.com/microsoft/Windows-driver-samples/blob/main/audio/sysvad/EndpointsCommon/mintopo.cpp), methods PropertyHandlerJackDescription and PropertyHandlerJackDescription2.

## Minimal source change

In driver/oa2dpaudio/mintopo.cpp, the Jack-property path now:

1. validates that the instance buffer is at least sizeof(ULONG);
2. reads PinId from the first ULONG;
3. retains the existing output-pin check, supported property IDs, BASIC_SUPPORT handling and result payloads.

Bluetooth one-shot property dispatch, service action handling, transport, PCM ring and the version 1.6.0.4 audio-state/idle changes are not changed by this fix. DriverVer in both INFs is 1.6.0.5. Updated source manifest covers the changed source and INFs.

## Build evidence

- BUILD-MANUAL-WDK.ps1: all 10 driver source translation units compiled with clang-cl/WDK 10.0.28000.0.
- LINK-MANUAL-WDK.ps1: both AMD64 SYS images linked with distinct bases and debug PDBs.
- Inf2Cat for each INF using ServerFE_X64: exit code 0, "Catalog generation complete". Catalogs remain unsigned.
- A local unsigned staging package for 1.6.0.5 was generated; its absolute local path is intentionally kept out of GitHub.

| Artifact | SHA-256 |
|---|---|
| oa2dp.sys | F587C06709036747C93460DC66652D86186DA0B2F43DEF54879F31896E1585F1 |
| oa2dpaudio.sys | 5F6D1896235598C4DBD022FD0BAA166BB8C9F16EE4BF830AE52E4908587FD258 |
| oa2dp.pdb | 7A9BA0D3916BCDD1FD69A226DD45F016504C2943A817CCF408987C8E17E551AC |
| oa2dpaudio.pdb | 9D6B752A812B3642D7493268595D45BAB486E2D07ED64F01C56411A9A7A6A3F8 |
| oa2dp.cat | 023801A52F040567BC41EB31A509323163040AE20AFC07DA171E3622B7FCEFBB |
| oa2dpaudio.cat | 36F0F5F8E460271C041A5DD31CA10131ABE3DDD7CBECBA50849F114D19289D06 |

The service source is unchanged from the 1.6.0.4 candidate. Its alternate Zig GNU-linked EXE/DLL artifacts are documented in the 1.6.0.4 report, but are not yet integrated into a release-compatible package. Do not install a mixed package or replace any file in the working guest on the basis of the compile results.

## Runtime gate / current environment

The owner shared a screenshot of the guest desktop while temporarily opening the VMware console, then clarified that the console was closed immediately after capture. In the executor's separate host observation, vmrun list returned zero and no VMware window remained exposed; the vmware-vmx process metadata did not identify its guest. Thus the screenshot confirms that Windows Server had booted at capture time, but no guest command ran during this build cycle and no VM, host, certificate store or security setting was changed. Therefore Settings Jack Description GET/BASIC_SUPPORT, JackInfoChange notifications, Settings Disconnect→Connect, paired-device removal/re-add, audio playback and >3 s idle/resume remain untested for 1.6.0.5.

## Acceptance sequence

After the approved WIN2022-CODEX VM is available and the candidate is correctly test-signed/trusted in that VM: query JACK_DESCRIPTION and JACK_DESCRIPTION2 using both the ordinary PortCls instance payload and the minimum ULONG PinId; verify correct output-pin payload and JackInfoChange on connection transitions; press Settings Disconnect once, verify audio and PnP/profile state, then Settings Connect once and verify reconnect. Only after lifecycle passes, validate audible playback, two distinct endpoints, and Play→idle >3 s→Play. Preserve existing 1.3 audible baseline and rollback. No pairing loop is needed to validate the Jack property fix.

## 1.7.x.x handoff

Transfer only the independently supported decode contract and the WDK compile evidence. The source mismatch is confirmed; its causal effect on the observed Settings disconnect failure is not confirmed. Keep property instance decoding separate from the one-shot Bluetooth control path, and validate both against actual PortCls requests before treating 1.6.0.5 as fixed. Candidate branch: codex/bc1-1.6.0.5-jack-instance-20261206.
