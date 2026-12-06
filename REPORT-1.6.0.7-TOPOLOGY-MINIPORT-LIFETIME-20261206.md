# BC1 1.6.0.7 — topology miniport reference lifetime

## Finding

The 1.6.0.6 source candidate protected `OA2DP_AUDIO_DEVICE::TopoMiniport` inconsistently. `IOCTL_OA2DP_AUDIO_SET_CONNECTION` dereferenced it under `ControlLock`, while `RemoveFilters` released and cleared it under `FilterLock`. Those locks do not serialize each other. If a connection-state IOCTL overlaps filter re-registration/removal, the caller can observe a released miniport pointer. This is a source-level use-after-release race; no runtime crash attribution is claimed.

## Change

- Publish and detach the owned `TopoMiniport` reference under `ControlLock`, while retaining `FilterLock` as the outer filter-lifecycle lock.
- `SET_CONNECTION` takes a temporary COM reference under `ControlLock`, releases the lock before calling PortCls event code, then releases the temporary reference.
- A missing/detached miniport now returns `STATUS_DEVICE_NOT_READY` instead of reporting success without updating endpoint state.
- No Bluetooth transport, AVDTP, PCM, codec, service, registry, or VMX behavior was changed. The earlier 1.6.0.6 BASIC_SUPPORT descriptor change remains in this candidate's source base.

The local lock-order audit found the nesting `FilterLock -> ControlLock`; the SET_CONNECTION path releases ControlLock before any PortCls call and does not acquire FilterLock. This is a source audit, not a kernel concurrency proof.

## Build and package evidence

- All 10 transport/audio translation units compiled with clang-cl and WDK 10.0.28000.0.
- Both x64 SYS images linked and PDBs emitted.
- Inf2Cat accepted both ServerFE_X64 catalog inputs with zero errors and zero warnings.
- Unsigned candidate package is under `package-1.6.0.7-unsigned`. Audio INF version is 1.6.0.7; unchanged transport package remains at 1.6.0.6 to avoid replacing its binary for an audio-lifetime fix.
- The prior Windows crash has not been captured/analyzed in this pass. Nothing here establishes that this fix addresses the `oa2dp.sys` bugcheck shown earlier.

## Runtime status and gate

Not signed, installed, or runtime-tested. Do not install until the existing VM crash dump is preserved and analyzed and the VM is confirmed boot-stable. No VM, host, VMX, pairing, security, or physical Bluetooth state was changed.

This candidate is not a release and does not establish the primary 1.3.0-derived audio/lifecycle acceptance goal. It records one independently actionable 1.6.x defect/fix for review and possible transfer into the 1.7 architecture.

## SHA-256

Build outputs:

- `oa2dp.sys`: `D56D058BA04CA1012418853EF92F34418F34B2A2A77F392D7FD3A58C95C135CD`
- `oa2dpaudio.sys`: `3179AEF6C0F5412FF44A7B6ED888583F0FBB2CE0EB1C2DB10F860267B77ACE0B`
- `oa2dp.pdb`: `616A64A9F0FED4A268651FB757BB6018D8C7347632DEA2AFB04A54099676B23B`
- `oa2dpaudio.pdb`: `91AD0F34554C89940F2B9D3335BEFECFB246D809376D50F1EBDA3F722E8CCE8C`

Unsigned catalogs:

- `oa2dp.cat`: `C765CB67E7061703CABAE05D7D0863F8C3888287B9D98F1BFEE05472FAE0C596`
- `oa2dpaudio.cat`: `9BA36F69693B117B644144F5DEDC33ED92FB9A12D9EDF4D8A5CE7DE043E33325`
