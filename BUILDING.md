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

Driver targets use KMDF 1.15 and PortCls/WaveRT, audio minimum NTDDI 19041; target Server 2022 build 20348. Check actual imported API closure, WDF descriptors and InfVerif/Inf2Cat with ServerFE_X64 using genuine unmodified tools; collect output logs, SYS/PDB/INF and CAT if generated. A catalog is not a trusted signature. No install, staging, load or protection changes.

## Matching user-mode service (after driver-only compile)
Fixed SBC only, no AAC Media Foundation, aptX or LDAC. Fetch official SBC 2.1 source if absent: https://www.kernel.org/pub/linux/bluetooth/sbc-2.1.tar.xz . Expected SHA256 from https://www.kernel.org/pub/linux/bluetooth/sha256sums.asc : `426633cabd7c798236443516dfa8335b47e004b0ef37ff107e0c7ead3299fcc2`. Verify hash and original LGPL license, extract to `third_party/sbc` so `third_party/sbc/sbc/sbc.c` exists. Prefer dynamic `sbc.dll` and preserve its source/license. Archive not bundled; Windows-specific compilation of this release remains to be tested. If GNU-specific compiler errors occur, diagnose and record a source-only portability delta or use a compatible ClangCL build; do not silently change codec version, architecture or ABI.

```powershell
.\BUILD-WINDOWS.ps1 -Rate 48000 -WithService
```

All three components must use this exact revision (IOCTL ABI v2) and same fixed rate. Preserve separate 44.1 kHz build if needed; don't mix binaries. Host-only test source in `tests/build-candidate/`; real Windows compile and radio tests not performed in cloud. `BUILD-WINDOWS.ps1` itself is reviewed but not executed here (no PowerShell/WDK). It is a convenience wrapper; use raw CMake commands if the local kit requires a different generator. Do not run any install-dev script from upstream. No paid resources, new CI or physical host changes.

## Known open gates before actual installation
Kernel request cancellation progress and exact PnP/remove rundown (including incoming callback/work-item lifetime, power transitions, failed close recovery and stale event ordering) require WDK review and isolated Windows tests. The new header is integrated, but portable state tests do not exercise KMDF. Service media-only disconnect now tears down both channels for renegotiation, but real reconnect and audio-child replacement are unproven. No HFP in this candidate. Build-only handoff, not production-ready or ready for actual driver loading. Signing via applicable legitimate Microsoft process, isolated guest with adapter, then explicitly authorized physical test remain necessary. Preserve compile diagnostics and corrections in a distinct local source delta and return via project Drive.
