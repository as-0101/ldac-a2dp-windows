# OpenA2DP topology callback bugcheck and 1.6.0.23 repair

## Finding

During installation of the 1.6.0.22 transport candidate, Windows selected the new Bluetooth INF for the paired A2DP service device and began reconfiguring it. SetupAPI recorded that the `oa2dp` service image path changed, a device restart was required, and device restart began. The audio package was not selected: the running transport and audio drivers after recovery were both 1.6.0.21, while 1.6.0.22 transport remained only in the Driver Store.

The full guest dump identifies the crash as `DRIVER_IRQL_NOT_LESS_OR_EQUAL (0xD1)` in `oa2dpaudio.sys`. Parameters show IRQL 2 and an execute access. WinDbg resolves the faulting instruction to `EventHandler_Topology`, source line 260 of `mintopo.cpp`; the stack enters through PortCls dispatch. The failure bucket is `AV_PAGED_IP_oa2dpaudio!EventHandler_Topology`.

In the matching 1.6.0.21 audio source, `#pragma code_seg("PAGE")` is active from the miniport initialization code through `EventHandler_Topology`. There is no segment reset before this callback. Microsoft documents that a PortCls `PCPFNEVENT_HANDLER` must reside in nonpaged memory. Thus the event callback was pageable when Windows invoked it at DISPATCH_LEVEL during PnP reconfiguration; executing it caused the crash. The 1.6.0.22 transport package exposed this pre-existing 1.6.0.21 audio-driver defect by initiating device reconfiguration; its transport code is not the faulting module.

## Source repair in 1.6.0.23

`mintopo.cpp` resets the code segment to the default nonpaged section immediately before `EventHandler_Topology`, then restores `PAGE` after the callback so the neighboring helper routines retain their previous placement. The two package INFs now identify 1.6.0.23. No Bluetooth protocol, pairing, reconnect-policy, or physical-host behavior was changed by this repair.

## Build and isolated VM result

The 1.6.0.23 driver-only build completed in WIN2022-CODEX using CMake 3.31.6, MSVC 19.44.35230, SDK 10.0.26100.0, and the Microsoft WDK x64 NuGet package 10.0.26100.6584. The package signature passed `nuget verify -Signatures`; package SHA-256 is `C393D03DFB640B5C92F546B32F6770EF68CD3AAF691956E7D66D8E2C28A1B55E`. WDK files were extracted under the research build cache and selected with `WDKContentRoot`; no system toolchain component was installed.

The source section regression check passed and all five CTest tests passed (`core`, `lifecycle`, `reconnect`, `reconnect_intent`, `playback_retry`). An independent `dumpbin /symbols` lookup places `EventHandler_Topology` in `SECT4`; `dumpbin /headers` identifies section 4 as `.text$mn`, confirming the compiled callback is in the nonpaged code section while other routines remain in `PAGE` sections.

The audio-only 1.6.0.23 package passed Inf2Cat `ServerFE_X64` with zero warnings and errors. Its catalog was signed with the pre-existing VM-local test certificate (thumbprint `CFDFBA12BD90C9718385B4F226D040B90C60FAB5`). SignTool verified both the CAT and SYS catalog membership. SYS SHA-256: `69DCB6EFB30AB1A6F349DBD97E94CEDC88EBE635FFB2EC124BA66C66A812AB62`; INF SHA-256: `9DA12B5B509571AEFE59DA6DCCCF7AE411FF2DBE6AC5173591C53DC6F9ED063E`; CAT SHA-256: `9BAB42C2BDDB85B5DD9E9E68E911B442A7484EE9C5E15629A10DE1AD14D15425`.

Only the audio package was installed, as `oem14.inf`, version 1.6.0.23. PnP reported success; the OpenA2DP render endpoint status is `OK`, the `oa2dpaudio` driver service is `Running`, and `oa2dpsvc` remains running. The transport remains 1.6.0.21 (`oem2.inf`); pairing and Bluetooth settings were not changed. PnP returned success without requiring a reboot. As of the last read-only check, the latest System BugCheck report remained the earlier 0xD1 event at 17:57 VM time; no later bugcheck was present after installing the fix. The successful PnP update is evidence that this audio-driver reconfiguration did not reproduce the crash, not proof of working Bluetooth audio.

The 1.6.0.22 transport installation was not completed as a normal A/B run and must not be repeated. The repair addresses the crash on topology-event dispatch; it does not yet prove manual Connect, automatic wake/reconnect, audible output, or playback stop/resume. Those functional checks remain open in WIN2022-CODEX. No operation was performed on physical AS-KRM-WS.

## Sources

- Exact crash evidence: guest `C:\Windows\MEMORY.DMP`, `0xD1`, source `driver/oa2dpaudio/mintopo.cpp:260`, failure bucket `AV_PAGED_IP_oa2dpaudio!EventHandler_Topology`. The dump is retained only in the disposable guest and is not published because full memory dumps can contain unrelated session data.
- Source commit: `e6c75f712ee2f47567e88810416c70d6f328487f` on `research/oppo-topology-event-nonpaged-1623`.
- Build, Inf2Cat, and PnPUtil logs are retained in `C:\A2DP-Research\presence-ab-1623-src-e6c75f7\build-1.6.0.23-msvc.log` and `C:\A2DP-Research\candidate-1.6.0.23-audio\` in the test VM. The pre-install 1.6.0.21 audio package is backed up at `C:\A2DP-Research\candidate-1.6.0.23-audio\rollback-audio-1.6.0.21-oem10`.
- Matching 1.6.0.21 source/PDB path recorded by WinDbg: `C:\A2DP-Research\build-oppo-reconnect-intent-1621-d51283c-src\driver\oa2dpaudio\mintopo.cpp`.
- [Microsoft PCPFNEVENT_HANDLER documentation](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/portcls/nc-portcls-pcpfnevent_handler) states that the event handler must reside in nonpaged memory.
- [Microsoft PCEVENT_REQUEST documentation](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/portcls/ns-portcls-_pcevent_request) describes the PortCls request and callback dispatch.
