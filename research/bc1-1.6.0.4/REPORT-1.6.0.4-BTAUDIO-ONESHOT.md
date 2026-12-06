# BC1 1.6.0.4 — Bluetooth audio one-shot control finding

Date: 2026-12-06  
Status: source candidate; kernel compile/link and catalog generation passed, and an alternate Zig/GNU service build linked. A release-compatible full package and VM runtime test remain pending. This is a 1.6.x.x defect/fix report for review and transfer into the separately developed 1.7.x.x architecture.

## Observed failure

In WIN2022-CODEX, Windows Settings showed OPPO Enco Buds2 as connected. The owner clicked **Disconnect** once; Settings changed the card to **Не удалось отключиться**. No Remove action was taken in this test. Previous read-only guest evidence showed `BluetoothGetDeviceInfo.Connected=False` while the Settings card remained connected; the OPPO container had `DEVPKEY_DeviceContainer_AlwaysShowDeviceAsConnected=True`. Therefore the visual Connected label is not yet a trustworthy radio/profile-state measurement.

The read-only `IKsControl` probe on the active BC1 audio topology queried `KSPROPSETID_BtAudio` IDs 0 and 1 using `KSPROPERTY_TYPE_BASICSUPPORT`. Both returned `0x80070492` (`ERROR_SET_NOT_FOUND`). This establishes that the current BC1 topology filter does not expose the documented Bluetooth audio control property set. The probe made no connection or pairing changes.

Microsoft documents `KSPROPSETID_BtAudio` with `KSPROPERTY_ONESHOT_RECONNECT` and `KSPROPERTY_ONESHOT_DISCONNECT` as filter GET requests. A successful return means that the audio driver attempted the requested transition, not that the remote device necessarily completed it. Microsoft’s HFP design uses separate BTHHFP IOCTLs; those are not the A2DP transport control contract. Relevant docs:

- https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/kspropsetid-btaudio
- https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-disconnect
- https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-reconnect
- https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/kernel-streaming-considerations

## 1.6.0.4 source change

The isolated source tree is based on the 1.6.0.3 source snapshot. The change:

1. Adds both Bluetooth one-shot filter properties to the PortCls topology automation table and validates GET/BASIC_SUPPORT requests in `driver/oa2dpaudio/mintopo.cpp`.
2. Enqueues a per-endpoint action without doing Bluetooth I/O in the KS callback. A conflicting pending action is rejected; control stop clears a stale action.
3. Adds `IOCTL_OA2DP_AUDIO_TAKE_BT_ACTION` for the service to consume the one-shot request.
4. Adds service handling for Connect/Disconnect: a manual Disconnect latch suppresses the existing ACL-based automatic reconnect loop; Connect clears the latch and schedules a signaling attempt. The audio endpoint connection state continues to be reported through the existing jack property/event path.
5. Increments the INF package revision to 1.6.0.4. The transport and PCM ring protocol ABI are unchanged; the new IOCTL is additive.

## Build evidence

- All 10 kernel driver translation units compiled with `clang-cl` and WDK 10.0.28000 headers.
- `oa2dp.sys` and `oa2dpaudio.sys` linked; both are AMD64 native drivers with distinct preferred image bases `0x1C1000000` and `0x1C2000000` and a base relocation directory.
- `Inf2Cat` targeting `ServerFE_X64` generated both catalogs with zero errors and zero warnings.
- Artifacts, object/PDB output, and logs are under `build-manual-wdk` and `package-1.6.0.4-unsigned`.

### Artifact identity (SHA-256)

| Artifact | SHA-256 |
|---|---|
| `oa2dp.sys` | `6F76F8459A236B4277B5CC7786638FAC2C525B1F761F1CE49DD383D1DE18BC37` |
| `oa2dp.pdb` | `873A08CD514821206FEF8C7C3BCC7F8702E11EEC878799DB7FD31D225A77D442` |
| `oa2dp.cat` | `71A5AEDCD5EBDCD6EB692AC080A15772DF1F477DDB9FD1C5E7B53DED61DFE717` |
| `oa2dpaudio.sys` | `04A8B80CC21468596EE864EE2AF47D9485422E0AB2F0AFCCD5C6A54DAECBFAF4` |
| `oa2dpaudio.pdb` | `1E94E8F61B42C6BD82F9E009C1D5C26C8807A4C158EC48E69E1D78C8AF152C11` |
| `oa2dpaudio.cat` | `F243DCCF6CC17B607D45E135B433AC8D97BC430A9D0863749CF2819DFC79DFBD` |

The CATs are generated package catalogs but are not signed. A successful Inf2Cat run does not make either package installable under normal signature enforcement.

## Not yet verified / blockers

- The matching updated `oa2dpsvc.exe` and `sbc.dll` compiled and linked with the alternate Zig/GNU build documented below, but not with the intended MSVC/WDK release toolchain. They are not yet staged in a matched signed package or validated on Windows. Existing 1.6.0.3 service binaries cannot consume the new action IOCTL and must not be paired with this driver candidate for functional testing.
- The current WinRM DPAPI credential import failed cryptographically before any remote command ran. The owner’s VM settings were not changed.
- No candidate driver was installed. No claim is made that Settings Disconnect/Connect works, that the card state updates, or that audio is working on 1.6.0.4.

## Acceptance sequence

After staging a matched test-signed package in the authorized guest: verify KS BASIC_SUPPORT for both property IDs; issue exactly one Settings Disconnect and confirm action-consumption log, AVDTP/session teardown, disconnected jack event, PnP/Settings state and no automatic reconnect; then issue one Settings Connect and confirm the reconnect attempt, connected jack event and subsequent audio endpoint state. Use owner-confirmed sound only after the UI lifecycle succeeds. Do not use unpair/re-pair as a substitute for this test.

## 1.7.x.x handoff

The high-value transferable result is the proven 1.6.0.3 defect discriminator: missing `KSPROPSETID_BtAudio` on the active filter (`BASIC_SUPPORT` → `0x80070492`) together with the documented Microsoft one-shot contract. The service action bridge is an unvalidated 1.6.0.4 candidate, not a mandate to copy its structure into 1.7. Preserve the evidence and reimplement the control contract within the chief’s 1.7 lifecycle/state architecture.

## Comparison with the checksum-verified audible 0.1.3.0 audio source

The saved 0.1.3.0 audio SYS embeds RSDS GUID `{3D130B86-8056-BFD4-4C4C-44205044422E}`, Age 1. Its matching PDB C13 MD5 checksums match 12/12 audio-driver/PCM source records in the current `BC1-source` copy (eight unique audio source/header files plus `core/src/pcm_ring.c`; duplicate header entries represent multiple object records). This is an exact source-input identity check for these records, not a claim that the entire old package is reproduced.

Comparing `driver/oa2dpaudio/minwavertstream.cpp` shows a concrete audio-state delta: the 0.1.3.0 implementation only handles STOP and PAUSE explicitly; ACQUIRE does nothing, and state publication is not consistently coupled to the position lock. Therefore direct RUN→ACQUIRE leaves the prior RUN state/timer/ring-running indication in place. The 1.6.0.4 source validates all four KS states, publishes state under the timer's position spinlock, and performs common timer/ring/report shutdown whenever leaving RUN. This is a source-level correction relevant to stale endpoint/audio state and teardown.

The 1.6.0.4 `Session::start_stream` also detects SEP STREAMING with the local producer stopped, sends one bounded SUSPEND request, and sends START only after observing SEP OPEN. This targets the observed idle-loss mechanism where rejected/lost SUSPEND leaves protocol state STREAMING after the producer stops. These fixes are code differences only: the matching service was not built and neither transition was runtime-tested on Windows or with OPPO. Do not claim the idle/playback issue is fixed until a matching full build passes the VM RUN→ACQUIRE→RUN and play→idle (>3 s)→play tests.

## 2026-12-06 — alternate Zig service build (compile/link only)

The earlier statement that the matching service was not built is superseded for source compilation/linking only. Using the already-present Zig 0.15.2 Windows GNU toolchain, all five service C++ translation units, five core C units, two codec units and the pinned libsbc 2.1 units compiled. `oa2dpsvc.exe` linked against the matching service objects, `cfgmgr32`, `bthprops`, `shell32`, `advapi32`, `ole32`, and an explicit libsbc import library. Outputs are under `build-zig-service/` (`oa2dpsvc.exe`, `sbc.dll`, objects, PDBs, logs and generated build config). This proves an alternate toolchain can produce a linked service and codec DLL; it does not prove equivalence to the intended MSVC/WDK release build.

The GNU-target SBC build required a generated local dispatcher copy in `build-zig-service/sbc_primitives_generic.c` with x86 CPU auto-dispatch disabled, selecting upstream generic C primitives because this Zig target lacked GCC CPU-dispatch runtime symbols. The pinned dependency itself was not edited. The DLL is therefore a build-route artifact, not yet accepted for distribution. Its import library was generated from the explicit libsbc public exports to avoid importing unrelated auto-exported CRT symbols.

Do not replace files in the signed driver package with these outputs: the SYS images/catalogs were built separately, the catalogs do not sign updated user-mode files, and this GNU-target build has not been staged, signature-checked, executed on the VM, or exercised through Windows Settings/audio. In particular, no claim is made that 1.6.0.4 fixes Bluetooth disconnect/reconnect, device removal, or >3 s idle audio. Next gate remains native/compatible release packaging plus verified guest execution, followed by a single Settings Disconnect→Connect cycle with state/event/log readback.

Build output SHA-256:
- `oa2dpsvc.exe`: `749E8EF5C5EB0A544149B653F1A14A650A64AD9269DC85AD2180AA6BC8C6FB46` (re-linked after explicitly defining `OA2DP_MVP_RATE=48000` for core/codecs).
- `sbc.dll`: `49EF9208988FC72E5A8CB29C8A63FA10B281D089D338A9A7496878F77001FA21`.

## Independent implementation comparison — Settings action contract

A read of the public MIT-licensed `chrispoulter/bluetooth-audio-switch` repository provides an independent implementation of the same classic Bluetooth audio Connect/Disconnect path used by Windows Settings. Its README describes enumerating Core Audio endpoints (including disconnected ones), following each endpoint to its KS filter, correlating it to a paired device by container ID, then issuing `KSPROPERTY_ONESHOT_RECONNECT` or `KSPROPERTY_ONESHOT_DISCONNECT` through `IKsControl`; it explicitly lists classic A2DP and Hands-Free support. Source: https://github.com/chrispoulter/bluetooth-audio-switch (README, “How it works”). No source code was copied.

This supports the 1.6.0.4 choice to expose `KSPROPSETID_BtAudio` one-shot properties on the audio topology filter: the mechanism is not limited to HFP in practical Windows Settings-compatible implementations. It also makes the runtime discriminator precise: query the exact OpenA2DP KS filter associated with each endpoint, including the disconnected endpoint, verify BASIC_SUPPORT, then send one action and observe its service consumption and resulting connection-state/event update. The candidate currently queues the action and returns success before the user-mode service performs AVDTP work; that is consistent with an asynchronous request path but remains unverified against Settings on Server 2022. This evidence validates interface selection only, not the 1.6.0.4 candidate or actual device behavior.

