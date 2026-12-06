# BC1 1.6.0.6 candidate — KS BASIC_SUPPORT descriptors

## Purpose

This candidate follows 1.6.0.5 and changes only topology `KSPROPERTY_TYPE_BASICSUPPORT` responses for the Bluetooth one-shot reconnect/disconnect properties and Jack Description properties. When the caller supplies a `KSPROPERTY_DESCRIPTION`-sized buffer, the handler now fills that descriptor; with an `ULONG`-sized buffer it returns access flags. Short/zero buffers report the required `ULONG` size with the corresponding buffer status. This mirrors the response shape already used by the project's WaveRT handlers.

The change is motivated by a source audit, not yet by a captured Settings request. It is a plausible control-discovery defect, not a proven explanation for the failed Disconnect action or the VM bugcheck.

## Build evidence

- Ten transport/audio kernel translation units compile with clang-cl and WDK 10.0.28000.
- Both x64 SYS images link successfully; PDBs are produced.
- Inf2Cat `ServerFE_X64` accepts both packages with no errors or warnings.
- The package is unsigned. Existing in-VM test certificate signing and install scripts are retained; no protection setting was changed.
- User-mode service and SBC DLL are reused unchanged from the 1.6.0.5 candidate; this patch changes neither transport nor service behavior.

## Artifact hashes (SHA-256)

- `oa2dp.sys`: `53FDD1DA7D8170FB4E36F6644C8D0008706B211173DF69DD20AB05FB536D83DC`
- `oa2dpaudio.sys`: `FCBF786AFF3465D32898749FD2DDA6AFC6A8C638ECAED9AAB2EE27552B35340C`
- `oa2dp.pdb`: `A66F86332796E834C2BA710DD074212540FE32B9FEBF9266FBC446025896D3B2`
- `oa2dpaudio.pdb`: `839DB348D289869569823ED3C2F985B9A65FBBE61F85244D612FB7C39A0344A5`
- `oa2dp.cat` (unsigned): `D63B4283674490B14000F29DD3E4F29C841CF60634F9CB5D1B3917D738F166B0`
- `oa2dpaudio.cat` (unsigned): `0C562E181988D978923B71F0F8CFFFDC3A7DAA9DFADE1D94F8238BB58DF45021`
- Reused `oa2dpsvc.exe`: `749E8EF5C5EB0A544149B653F1A14A650A64AD9269DC85AD2180AA6BC8C6FB46`
- Reused `sbc.dll`: `49EF9208988FC72E5A8CB29C8A63FA10B281D089D338A9A7496878F77001FA21`
- Unsigned install package ZIP: `8BE19097CA58D9094CA0B6876E6D046AED2429FC2CB1933259ED1350BD350CAD`
- Full source/build ZIP: `59061CCAD906972EFE8119BE9171C52ECD5120FA0870B39A689D60B9BA9AA8D8`

## Runtime status

Not installed or runtime-tested. The test VM currently shows `SYSTEM_THREAD_EXCEPTION_NOT_HANDLED`; the screenshot does not identify the faulting module. WinRM/TCP 5985 is unreachable from this executor. The next VM action must first preserve and inspect the crash dump and bugcheck event, then establish a clean boot before considering installation. Do not infer this candidate fixes the crash.

## Required 1.7 handoff checks

1. Query both `KSPROPERTY_ONESHOT_DISCONNECT` and `KSPROPERTY_ONESHOT_RECONNECT` using zero, `ULONG`, and `KSPROPERTY_DESCRIPTION` buffer sizes. Record NTSTATUS, returned size, flags, and descriptor fields.
2. Repeat for `KSPROPERTY_JACK_DESCRIPTION` and `KSPROPERTY_JACK_DESCRIPTION2` with the correct pin instance. Verify JackInfoChange event registration and notification.
3. Capture the actual Settings Disconnect request and prove the driver handler and service action are reached. Verify the tile changes to disconnected, then connect and verify the reverse transition.
4. Only after connection control works, test remove/re-pair and normal PnP query-remove/resource teardown.
5. Test Play → Stop → idle >3 s → Play, then repeat with both OPPO Enco Buds2 and Xiaomi Soundbar. Human hearing is the audio acceptance check.
6. Preserve the complete crash dump/event trail from the current bugcheck before another experimental installation.

## Limits

Build/catalog validation does not prove Settings integration, device lifecycle behavior, audible audio, or safe unload. Version 1.6.0.6 remains experimental and is not a release.
