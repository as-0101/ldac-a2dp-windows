# Render-PDO presence-property A/B candidate — 1.6.0.22

## Question

Does `DEVPKEY_Device_PresenceNotForDevice=TRUE` on the OpenA2DP render PDO
contribute to the observed state where the MEDIA PDO and KS Wave/Topology
interfaces remain enabled but Core Audio has no present OPPO endpoint, leaving
Settings Connect without an observable OpenA2DP BtAudio action?

This is a falsifiable candidate, not an established cause. Public Microsoft
documentation located for this property does not describe its effect on
AudioEndpointBuilder. Existing VM snapshots correlate the property with the
missing endpoint; they do not prove causation.

## Isolated B variant

Branch `research/oppo-presence-hint-ab-1622` starts from PR #7 head
`07835ce1925f27da51847d0db4c0c93dc2a058b6` (1.6.0.21). Its only behavior
change is that `Oa2dpPrepareRender` assigns `DEVPROP_FALSE` instead of
`DEVPROP_TRUE` for `DEVPKEY_Device_PresenceNotForDevice`. Explicit false avoids
carrying a stale true value on the same devnode during an in-place package
update. The transport and audio INF versions are raised to 1.6.0.22 so Windows
can select the candidate. The service source remains byte-identical to the
1.6.0.21 baseline.

## Comparison and decision rule

Keep pairing and service/audio source constant. Compare the baseline TRUE
variant and this FALSE variant in the disposable WIN2022-CODEX guest with the
same paired OPPO device and a confirmed awake peer. Record, in one synchronized
run per variant:

1. `DEVPKEY_Device_PresenceNotForDevice` readback on the render PDO.
2. AudioEndpointBuilder Event 65 state and present Core Audio endpoint count.
3. OpenA2DP Wave/Topology interface presence and BtAudio request/queue/action
   counters after exactly one Settings Connect.
4. Bluetooth ACL, signalling/media setup, Windows PCM running state, and owner
   confirmation of audible output.

If FALSE makes an endpoint present/unplugged and the Settings click now reaches
the registered reconnect handler, the presence property is causally implicated;
then verify that the connected/no-sound and case-disconnect states still behave
correctly before keeping the change. If the endpoint remains absent or the
Settings click still produces no KS counter delta, reject this variable as the
primary Settings-route cause and follow the first observed boundary instead.
An endpoint merely appearing is not acceptance.

## Current gate

## Build result and install gate

The two driver targets compile and link in the isolated local build using
Clang 23.1.6 in MSVC mode and WDK linker libraries 10.0.28000.0. Inf2Cat
completed both ServerFE_X64 signability checks with zero errors and warnings.
This is a locally built, **unsigned** package: the available host did not expose
the test VM's private signing certificate, and no host signing certificate or
trust store was used. It has not been installed or tested in Windows. Header
case/packing warnings came from the shared Bluetooth header and are not driver
source errors.

Package files currently staged locally at
`C:\A2DP-Research\package-presence-ab-1622`:

| File | SHA-256 |
|---|---|
| `drivers/oa2dp/oa2dp.sys` | `8688A6B88B847DB6446B20FD5718A220D90C3209356EEF429EE92F11E5F1354C` |
| `drivers/oa2dp/oa2dp.inf` | `E308F1F1B53BD89B6188D5AD2D5AC5C8CCFAB6F3F17C35C3F104DBA2B0BD292B` |
| `drivers/oa2dp/oa2dp.cat` | `AA82462A62E6E5D3291423CDCC1E20FB59A50ECC0316812A0C61D0AB4487FC7F` |
| `drivers/oa2dpaudio/oa2dpaudio.sys` | `A3C9A0F625E04CB17085893CFAD6C5AB80D9277B6DB7387691E0ED78B87E744C` |
| `drivers/oa2dpaudio/oa2dpaudio.inf` | `2074AB39BC9584DC78FF64FB87950A6A8222E778F5B5CCDF7DD7673B1973759C` |
| `drivers/oa2dpaudio/oa2dpaudio.cat` | `AFC38171C7B2D1FBC7B477DABBA4F02F36709CDE1DC2398538A37EF861B73269` |

The branch is not install-ready until signed with the existing VM-local test
certificate. No Bluetooth action, service restart, pairing change, or physical
host operation occurred. Runtime comparison still requires an awake OPPO peer;
physical AS-KRM-WS remains out of scope.

## Comparability gate correction — 2026-12-17

The VM's installed 1.6.0.21 transport/audio SYS hashes match the recorded MSVC/WDK diagnostic build (`sourceCommit=d51283c`, MSVC 17.14.60, SDK/WDK 10.0.26100). The first 1.6.0.22 package built locally with Clang is **not** suitable for a strict A/B comparison because its compiler differs from the installed baseline. It has not been installed. The relevant driver source at `d51283c` and the 1.6.0.21 source base differ only in package `DriverVer` metadata; this candidate's intended code delta remains the render-PDO presence property. Rebuild 1.6.0.22 inside WIN2022-CODEX with the same MSVC/WDK toolchain, verify source-to-baseline delta and catalog, then consider installation. Current .21 transport and audio packages have been exported to `C:\ProgramData\OpenA2DP\rollback\presence-ab-1622-baseline` before any candidate installation.
