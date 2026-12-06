# BC1 1.6.0 — reconstructed test candidate

Status: experimental. The x64 kernel modules and user-mode components compile from this source tree; Inf2Cat accepted both driver packages for Windows Server 2022 x64. Runtime installation and hardware acceptance are still pending.

## Provenance

This candidate is an independently edited copy of the recovered BC1 archive at base commit `167ebc0e2c89fec570eec535fefdade72bd9e416`. The archive/manifest is hash-checked. It is not proven to be the exact historical source used for audible 0.1.3.0. Version 1.6.0 names this new candidate, and the package INFs use `DriverVer=12/06/2026,1.6.0.0`.

## Included engineering changes

- Preserves the recovered A2DP transport and adds the bounded idle-resume retry previously exercised against the actual `Session::start_stream()` body in a mocked/core probe.
- Adds a service-to-audio-miniport connected-state IOCTL, Jack Description and Jack Description2 properties, and a `KSEVENT_PINCAPS_JACKINFOCHANGE` event to reflect the AVDTP profile connection state.
- Tracks Bluetooth ACL liveness with three consecutive one-second `BluetoothGetDeviceInfo` samples before treating a connection as lost.
- Carries forward the published WaveRT `SetState` transition fix from `experiment/v160-wave-state` commit `f6e38e5e8aeae6d183bf1c81e878cc310bebdbc6`.

## Build and checks

- WDK 10.0.28000 / LLVM Clang x64 manual kernel compile and link succeeded. First test-VM activation failed with `STATUS_CONFLICTING_ADDRESSES` (SetupAPI 0xC0000018; `sc start` Win32 487). The generated PE had the default x64 executable ImageBase 0x140000000; the corrected build now assigns explicit per-driver preferred bases 0x1C1000000 and 0x1C2000000 and retains relocation tables. Runtime re-test is pending.
- Zig 0.15.2 user-mode build: service, CLI, GUI and SBC library succeeded; SBC round-trip passed.
- Candidate `Session::start_stream()` harness using Zig C/C++ compiler: SUSPEND timeout/reject recovery paths and guarded cases passed. This is a bounded source-level simulation, not Windows kernel/service execution.
- Inf2Cat `ServerFE_X64`: both packages completed with no errors or warnings.
- Static/compile checks do not demonstrate that Windows Settings, PnP removal, endpoint events, streaming, or either named Bluetooth device works.

## Signing and deployment

Only an isolated-VM test-signed package is in scope. Its test signing certificate is not a Microsoft production signature. Do not publish a private key. Normal-mode/WHQL signing is not provided. Install only in the authorized WIN2022-CODEX test guest with its already-enabled TESTSIGNING and guest-local test trust. Keep a pre-install rollback record and use ordinary package removal; never force-remove an in-use driver.

## Outstanding acceptance

Re-test corrected driver image bases; prove driver load and PnP bindings in Server 2022 build 20348; verify endpoint presence/state notifications; run explicit Settings Connect/Disconnect, Remove/re-pair, play-idle-play, and orderly adapter disconnect/reconnect; then test OPPO Enco Buds2 and Xiaomi Soundbar independently and in sequence. Capture actual return codes, endpoint/driver versions, audio stream state and owner-confirmed sound. Until these pass, 1.6.0 is not a working release.
