# TASK-011 BC1 — Windows x64 build candidate (compile only)

Pinned upstream OpenA2DP commit `167ebc0e2c89fec570eec535fefdade72bd9e416`, plus R0, R1, R3, integrated R2 ownership subset and media-close renegotiation. This directory contains every translation unit and project header referenced by the two kernel-driver targets, the service and management tools. FindWDK source + BSD license pinned at `068618358d27e9e7ea528cdca3091d7c180be6e9` is included. Windows SDK/WDK/MSVC are not bundled. Source manifest verifies exact bytes. No install or signing script is supplied. Upstream install directions do not apply to this authorized task.

## Compile both drivers independently of codecs
Use an existing Visual Studio 2022 x64 + compatible SDK/WDK environment (or supported EWDK with CMake configured for that environment). Verify actual kit selected in CMake output; no copied/fabricated headers or stub libraries. In an isolated source directory, run:

```powershell
.\BUILD-WINDOWS.ps1 -Rate 48000
```

Equivalent raw commands (for EWDK or troubleshooting):

```powershell
cmake -S . -B build-drivers -G "Visual Studio 17 2022" -A x64 -DOA2DP_BUILD_DRIVERS=ON -DOA2DP_BUILD_USERMODE=OFF -DOA2DP_BUILD_TESTS=ON -DOA2DP_MVP_RATE=48000
cmake --build build-drivers --config RelWithDebInfo --target oa2dp oa2dpaudio oa2dp_tests oa2dp_lifecycle_tests oa2dp_reconnect_tests
ctest --test-dir build-drivers -C RelWithDebInfo --output-on-failure
```

Driver targets use KMDF 1.15 and PortCls/WaveRT, audio minimum NTDDI 19041; target Server 2022 build 20348. The transport and audio target linker options set preferred kernel image bases to 0x1C1000000 and 0x1C2000000. Both package INFs use revision 1.6.0.1 so Windows stages and selects the corrected images over the earlier 1.6.0.0 package. The prior LLVM default x64 EXE base caused the test VM to reject oa2dp.sys with STATUS_CONFLICTING_ADDRESSES / Win32 487 before DriverEntry. Confirm PE headers and relocation tables, then check imported API closure, WDF descriptors and InfVerif/Inf2Cat with ServerFE_X64 using genuine tools; collect logs, SYS/PDB/INF/CAT. A catalog is not a trusted signature.

## Matching user-mode service (after driver-only compile)
Fixed SBC only, no AAC Media Foundation, aptX or LDAC. Fetch official SBC 2.1 source if absent: https://www.kernel.org/pub/linux/bluetooth/sbc-2.1.tar.xz . Expected SHA256 from https://www.kernel.org/pub/linux/bluetooth/sha256sums.asc : `426633cabd7c798236443516dfa8335b47e004b0ef37ff107e0c7ead3299fcc2`. Verify hash and original LGPL license, extract to `third_party/sbc` so `third_party/sbc/sbc/sbc.c` exists. Prefer dynamic `sbc.dll` and preserve its source/license. Archive not bundled; Windows-specific compilation of this release remains to be tested. If GNU-specific compiler errors occur, diagnose and record a source-only portability delta or use a compatible ClangCL build; do not silently change codec version, architecture or ABI.

```powershell
.\BUILD-WINDOWS.ps1 -Rate 48000 -WithService
```

All three components must use this exact revision (IOCTL ABI v2) and same fixed rate. Preserve separate 44.1 kHz build if needed; don't mix binaries. Host-only test source in `tests/build-candidate/`; real Windows compile and radio tests not performed in cloud. `BUILD-WINDOWS.ps1` itself is reviewed but not executed here (no PowerShell/WDK). It is a convenience wrapper; use raw CMake commands if the local kit requires a different generator. Do not run any install-dev script from upstream. No paid resources, new CI or physical host changes.

## BC1 PnP query-remove lifecycle delta

The service now registers `CM_NOTIFY_FILTER_TYPE_DEVICEHANDLE` notifications for both its transport and audio-endpoint handles. On `DEVICEQUERYREMOVE`, the callback signals stop, cancels in-flight IOCTLs, joins the session-owned I/O workers, and returns success only after the owner thread has closed the handles. `DEVICEQUERYREMOVEFAILED` reopens the session; removal-pending/complete stops it. Re-arrival of an already-known interface asks the session to start, which is a no-op while healthy and reopens an exited session. This is a source implementation, not proof that the Windows Settings disconnect/remove path works. Validate `service/PNP-LIFECYCLE-TEST.md` on the isolated Server 2022 VM before claiming compatibility.

## Known open gates before actual installation
The new service query-remove behavior, callback lifetime, cancellation progress, failed-remove recovery, power transitions, stale event ordering, and driver KMDF remove rundown still require successful compile diagnostics and isolated Windows tests. Portable tests do not exercise this CM callback path or KMDF. Service media-only disconnect tears down both channels for renegotiation, but real reconnect and audio-child replacement are unproven. No HFP in this candidate. A source patch without a successful build and test is not a validated handoff. Signing via applicable legitimate Microsoft process, isolated guest with adapter, then explicitly authorized physical test remain necessary. Preserve compile diagnostics and corrections in a distinct local source delta and return via project Drive.
