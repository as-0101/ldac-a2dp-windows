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

## Same-toolchain VM build and signing — 2026-12-17 update

The candidate source was archived at commit `2bd61ee` and built in WIN2022-CODEX with the same MSVC toolchain as the installed 1.6.0.21 baseline (MSVC 19.44.35230, MSBuild 17.14.60, SDK/WDK 10.0.26100). The initial build exposed a repository build-script omission: `oa2dp_reconnect_intent_tests` and `oa2dp_playback_retry_tests` were registered in CTest but missing from the target list. `BUILD-WINDOWS.ps1` now includes both; the full driver-only build completed and CTest passed 5/5 (`core`, `lifecycle`, `reconnect`, `reconnect_intent`, `playback_retry`). The build emitted one existing signed/unsigned comparison warning in `core/src/media.c`; both drivers compiled and linked.

Inf2Cat passed both ServerFE_X64 packages with zero errors/warnings. Both catalogs were signed inside the VM with the existing test certificate thumbprint `CFDFBA12BD90C9718385B4F226D040B90C60FAB5`; SignTool `/pa /c` verified each SYS and INF. The staged package is at `C:\A2DP-Research\presence-ab-1622-msvc-package` in the guest:

| Artifact | SHA-256 |
|---|---|
| `oa2dp.sys` | `BA18BDAB774A920F181D32F932720976E2E2EBC706C18E25B78AD511FEE4768C` |
| `oa2dp.inf` | `E308F1F1B53BD89B6188D5AD2D5AC5C8CCFAB6F3F17C35C3F104DBA2B0BD292B` |
| `oa2dp.cat` | `8156F886635DBF5CAA041E88D8D15C5C4B985A1C0731DEAE56131D5DA3FB88AF` |
| `oa2dpaudio.sys` | `843455DE35C03CDE14A5EB742916658F9D6C6909D447A2E8AD6952FD223D6C51` |
| `oa2dpaudio.inf` | `2074AB39BC9584DC78FF64FB87950A6A8222E778F5B5CCDF7DD7673B1973759C` |
| `oa2dpaudio.cat` | `B7D30894DAB47BDF620B133994B4196E137245BFA4BBEAFC1CE185FF0BA40F6E` |

Immediately before installation, the guest readback was driver 1.6.0.21, `PresenceNotForDevice=True`, zero present AudioEndpoints, and `oa2dpsvc=Running`. The old .21 transport/audio packages were exported to `C:\ProgramData\OpenA2DP\rollback\presence-ab-1622-baseline`.

A driver-only install was then launched after stopping `oa2dpsvc`. WinRM dropped during the `pnputil` stage, before the client received per-package exit codes or the post-install readback. Since then TCP 5985 is unreachable; VMware logs show the Tools heartbeat timing out and repeated E1000 receive-ring-full messages. The remote session ended without confirming whether either or both packages were applied, or whether the service restarted. Do not repeat installation or restart the VM until its visible state and package/service readback are recovered. No physical host was touched.
