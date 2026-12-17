# OpenA2DP topology callback bugcheck and 1.6.0.23 repair

## Finding

During installation of the 1.6.0.22 transport candidate, Windows selected the new Bluetooth INF for the paired A2DP service device and began reconfiguring it. SetupAPI recorded that the `oa2dp` service image path changed, a device restart was required, and device restart began. The audio package was not selected: the running transport and audio drivers after recovery were both 1.6.0.21, while 1.6.0.22 transport remained only in the Driver Store.

The full guest dump identifies the crash as `DRIVER_IRQL_NOT_LESS_OR_EQUAL (0xD1)` in `oa2dpaudio.sys`. Parameters show IRQL 2 and an execute access. WinDbg resolves the faulting instruction to `EventHandler_Topology`, source line 260 of `mintopo.cpp`; the stack enters through PortCls dispatch. The failure bucket is `AV_PAGED_IP_oa2dpaudio!EventHandler_Topology`.

In the matching 1.6.0.21 audio source, `#pragma code_seg("PAGE")` is active from the miniport initialization code through `EventHandler_Topology`. There is no segment reset before this callback. Microsoft documents that a PortCls `PCPFNEVENT_HANDLER` must reside in nonpaged memory. Thus the event callback was pageable when Windows invoked it at DISPATCH_LEVEL during PnP reconfiguration; executing it caused the crash. The 1.6.0.22 transport package exposed this pre-existing 1.6.0.21 audio-driver defect by initiating device reconfiguration; its transport code is not the faulting module.

## Source repair in 1.6.0.23

`mintopo.cpp` resets the code segment to the default nonpaged section immediately before `EventHandler_Topology`, then restores `PAGE` after the callback so the neighboring helper routines retain their previous placement. The two package INFs now identify 1.6.0.23. No Bluetooth protocol, pairing, reconnect-policy, or physical-host behavior was changed by this repair.

## Validation state

This report records dump analysis and the source-level repair. A same-toolchain MSVC/WDK 1.6.0.23 build, CTest, section-placement verification, package signing, and a PnP restart test in WIN2022-CODEX are still required before the candidate can be treated as safe. The exact 1.6.0.22 install was not completed as a normal A/B run and must not be repeated. The VM remains on the recovered 1.6.0.21 drivers until the 1.6.0.23 package passes those gates. No operation was performed on physical AS-KRM-WS.

The next functional gate, after the fixed package survives PnP reconfiguration, is one synchronized Connect test with an awake OPPO peer, followed by audible output and playback stop/resume checks. The current guest screenshot shows only `Сопряжено`; the user does not need to touch the earbuds until this build and install gate is clear.

## Sources

- Exact crash evidence: guest `C:\Windows\MEMORY.DMP`, `0xD1`, source `driver/oa2dpaudio/mintopo.cpp:260`, failure bucket `AV_PAGED_IP_oa2dpaudio!EventHandler_Topology`. The dump is retained only in the disposable guest and is not published because full memory dumps can contain unrelated session data.
- Matching 1.6.0.21 source/PDB path recorded by WinDbg: `C:\A2DP-Research\build-oppo-reconnect-intent-1621-d51283c-src\driver\oa2dpaudio\mintopo.cpp`.
- [Microsoft PCPFNEVENT_HANDLER documentation](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/portcls/nc-portcls-pcpfnevent_handler) states that the event handler must reside in nonpaged memory.
- [Microsoft PCEVENT_REQUEST documentation](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/portcls/ns-portcls-_pcevent_request) describes the PortCls request and callback dispatch.
