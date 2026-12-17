# Static Connect/address and lifecycle map — Server 2019 donor vs OpenA2DP 1.6.x

Date: 2026-12-17. This is source and existing-evidence review only. No VM, radio,
pairing, driver, service, or physical-host state was changed.

## Scope and provenance

- OpenA2DP source reviewed at repository `as-0101/ldac-a2dp-windows`, branch
  `research/oppo-reconnect-intent-1621-sync`, commit `b8a5b892348ae6bc1b81c7c4e2d04f10ec454eb4`.
  This is the uninstalled PR #7 service candidate source; the latest checkpoint
  records WIN2022-CODEX running 1.6.0.21, so source findings below are not a
  claim about every currently installed binary.
- The verified Server 2019 donor is the Microsoft inbox `install.wim`, image
  index 4, build family 17763. The preserved analysis is
  `coordination/server2019-native-reverse-20261206.md` in
  `as-0101/ldac-a2dp-windows` (`coordination/server2019` was reported at
  `d76b7e2bf8dd60b580849826350874ef2157893c`). The donor is Microsoft INF/SYS/DLL
  payload extracted from the genuine image, not original driver source. The
  binary notes record BthA2dp.sys SHA-256
  `34ad76c25f8264ad428c39d868aad7e676b6cc6be3c59ce3842f9f43c16f5ddb` and
  BtaMPM.sys SHA-256
  `4473c3b08145fd3a9a479f06fac0f337c316acb293bc03f2a1614c505acd0250`.
  Versioned INF metadata is 10.0.17763.1; related servicing payloads can have
  later 17763 revisions. This does not identify the live 2019 VM's selected
  file version.
- The separate Settings static analysis uses owner archive `BT-Research.zip`
  and `SettingsHandlers_Devices.dll` SHA-256
  `d04ccbd48d9b23fa716b474550a3f54fbe9fe8a89667f26a277e03e2485c65ce`.
  Its report does not state the source OS build. Treat it as evidence of that
  archived Settings implementation, not proof that both live Server guests use
  byte-identical Settings code.

## One observed Settings Connect and its missing address target

The synchronized 2026-12-17 R2 guest record says the owner clicked Connect once
while the buds were outside the case. At the end, Bluetooth API reported
`fConnected=false`, remembered/authenticated true, and there were zero present
OPPO/OpenA2DP Core Audio render endpoints. The service log did not advance; its
last diagnostics showed only topology BASICSUPPORT queries, with no reconnect
or disconnect property, queue, or consumed action. Bluetooth Policy and
Bluetooth/Kernel-PnP event channels had no event in that window. The capture
cannot establish that the Bluetooth providers were emitting events, and the
missing endpoint means no live MMDevice-to-KS address target was demonstrated.
This is a real marked button failure, but not a trace of an addressed KS
request or evidence that the driver rejected one. See
`TRACE-OPPO-SETTINGS-CONNECT-POLICY-20261217-R2.md` and
`REPORT-STALE-OPPO-ENDPOINT-20261217.md`.

In the archived Settings binary static disassembly, the audio provider matches
a device entry, resolves endpoint properties to a device interface path, then
first attempts `CreateFile` + `IOCTL_KS_PROPERTY` on that path. If that helper
fails, it traverses `IDeviceTopology` / connected `IConnector` and calls
`IKsControl` on the connected filter. The request bytes are
`KSPROPSETID_BtAudio`, ID `ONESHOT_RECONNECT` or `ONESHOT_DISCONNECT`, verb GET,
no value. The same Disconnect handler separately calls
`BluetoothDisconnectDevice`; that radio phase can fail independently of the
KS phase. Static analysis does not prove that this handler ran for the R2
click or identify its target path on the 2019 or current 2022 VM.

## OpenA2DP 1.6.x path map

| Action | Source and recipient | Transition after receipt | What the source does not prove |
|---|---|---|---|
| Connect | `driver/oa2dpaudio/wavtable.h:154-166` and `toptable.h:89-105` register one-shot reconnect on Wave and Topology filters. The corresponding property handlers are `minwavert.cpp:730-778` and `mintopo.cpp:189-210`. A valid GET queues one per-device action in `control.cpp:321-355`; BASICSUPPORT only reports access flags. | `service/src/session.cpp:1005-1026` consumes the action, arms/persists explicit intent and schedules reconnect. `session.cpp:1043-1058` polls Windows `fConnected`; it attempts signaling L2CAP when explicit intent is armed or ACL is up. The low-level request is `Transport::open_channel` in `service/src/driver_io.cpp:133-143`, then the driver L2CAP operation. | The observed R2 click did not produce a recorded KS GET, and no active endpoint was present. The KS action does not itself prove ACL, AVDTP, endpoint readiness, or sound. |
| Disconnect | The same filter property tables register one-shot disconnect. The handlers route the GET to the same queue/action slot. | `session.cpp:1014-1018` marks manual disconnect, persists the preference and tears down media/signaling; later retries are suppressed by the connect-intent predicate. The Settings implementation may then separately ask the Bluetooth stack to disconnect the ACL. | No current click-correlated trace captures both KS result and the separate Settings Bluetooth API result. |
| Play / resume | WaveRT stream `SetState(RUN)` enters the audio ring path at `driver/oa2dpaudio/minwavertstream.cpp:713-767`; `control.cpp:257-280` publishes a format/running event. `AudioEndpoint::wait_format` receives it; `session.cpp:325-343` posts `Cmd::AudioFormat`. | `session.cpp:826-855` treats `Running=1` as audio demand, arms connect if signaling is absent, or attempts AVDTP START if channels/endpoint are ready. `session.cpp:626-687` checks the SEP state and logs reject/timeout/transport outcomes; `session.cpp:1075-1079` retries while PCM demand remains. | A moving Windows meter proves only local PCM activity, not media transmission or audible output. |
| Stop / idle | WaveRT leaving RUN clears the ring running flag and signals the format event (`minwavertstream.cpp:740-766`; `control.cpp:257-280`). | `session.cpp:851-855` records idle; after `kIdleSuspendMs`, `session.cpp:1080-1082` sends AVDTP SUSPEND. This stops media production without intentionally dropping the Bluetooth ACL or signaling session. | A later loss of signaling/media/ACL is a separate teardown/reconnect path, not simply the expected Stop. |
| PnP removal/recreation | `service/src/main.cpp:32-47,66-75` subscribes to arrival/removal of the OpenA2DP transport interface class and creates/removes one `Session` per path. `session.cpp:95-108` registers handle notifications for its transport and audio-control handles. | On ordinary teardown the service clears Jack connected state (`session.cpp:738-765`). On PnP removal, the main loop explicitly avoids issuing teardown while `pnp_quiescing_` (`session.cpp:1100-1114`), closes the handles, and a later interface arrival creates/restarts a session (`main.cpp:78-110`). Candidate source restores a persisted per-address preference in `session.cpp:900-917`; the currently recorded 1.6.0.21 VM has not installed this later persistence candidate. | The 02:02 trace proves a transport-interface removal/arrival and session recreation, but does not identify the action that initiated bus churn, prove the audio PDO survived, or show whether the endpoint property/event subscriber was present. |

## Does the source show a missing notification subscription?

No obvious missing JackInfoChange registration exists in the reviewed 1.6.0.22
candidate. `toptable.h:101-105` advertises
`KSEVENT_PINCAPS_JACKINFOCHANGE`; `mintopo.cpp:164-177` obtains `IPortEvents`;
`EventHandler_Topology` handles ADD by adding the event entry to PortCls's event
list (`mintopo.cpp:259-275`); `SetConnected` changes shared per-device
`ProfileConnected` and generates that event (`mintopo.cpp:73-93`). Jack
Description/Description2 GET handlers read the same state (`mintopo.cpp:213-256`).
The notification is therefore registered in the driver contract and implemented
in source. The existing runtime diagnostics do not count PortCls event ADD/REMOVE
or Jack GETs, so they cannot prove that Windows subscribed to a live topology
instance in the failed test. Adding another subscription without such evidence
would duplicate the documented contract and is not justified.

The separate Configuration Manager registrations are scoped: `main.cpp:36-47`
observes only OpenA2DP transport-interface arrival/removal; `session.cpp:99-107`
observes events for the exact open device handle. They are PnP lifetime/rundown
notifications, not Bluetooth ACL or user Connect notifications. The service
currently observes ACL with `BluetoothGetDeviceInfo` polling and transport
channel opens/closes with the OpenA2DP event IOCTL (`session.cpp:295-322,
1028-1058`). This is a different mechanism from the audio filter's one-shot KS
request.

The Jack value is intentionally a profile/signaling-link indicator, not proof
of the remote earbuds' physical wake state or sound output. During audio device
initialization it is set false (`driver/oa2dpaudio/adapter.cpp:476-490`). On a
transport PnP stop while `pnp_quiescing_` is true, the session skips its normal
teardown/JACK false publication. If the audio device survives that transport
recreation, a stale Jack value is a source-level possibility; the available
2022 trace does not prove this lifetime combination. The minimal future
discriminator is to read `KSPROPERTY_JACK_DESCRIPTION` on the same live
endpoint immediately before/after a marked transport PnP removal and check
whether the AudioEndpoint device instance itself was removed/recreated. Do not
patch the state reset until that survival sequence is observed.

## Server 2019 vs 2022 control

The genuine 2019 donor's BthA2dp is an AVStream filter/service driver, not the
PortCls WaveRT miniport used by OpenA2DP. Static imports/call sites in the
preserved binary report show BthA2dp calls BtaMPM `Register`, `RegisterPnp`,
`ConnectionRequest`, and connection/suspend/play status updates; BtaMPM imports
PnP registration APIs. Those are Microsoft private interfaces: there is no
available source or matching public PDB here to map the private callback
arguments to a supported notification contract. The reverse report explicitly
does not claim an executed Connect trace. Do not clone or call the private ABI.

The usable architectural difference is clear: native 2019 routes A2DP profile
ownership through BthA2dp/BtaMPM and AVStream; OpenA2DP 2022 routes the Settings
audio request through filter-targeted KS one-shot GET to its own Wave/Topology
miniport, then a per-device service action and L2CAP. The binary evidence alone
does not prove that Windows 2019 generates an extra Connect event that 2022
misses, nor that the 2019 stack auto-connects under the same asleep-peer
conditions.

## Runtime access gap and next proof

The owner authorized a read-only Server 2019 VM check through the existing saved
route only. The documented local helper/inventory
`coordination/server2019/Test-GuestWinRM.ps1` and
`coordination/server2019/vm-inventory.private.json` are absent from the current
local checkout. `Get-PSSession` returned no live session, and `vmrun` is not
available as a command in this execution context. No address, VM name, account,
or credential was guessed; no remote command was attempted. Thus the live
Server 2019 hostname/build, selected Bluetooth/audio driver versions, adapter
presence, and present audio endpoint are not currently verified. The donor
binary report is the only present 2019 control evidence.

Once the already-authorized saved route is restored, the first read-only 2019
check should record only hostname/build, selected BthA2dp/BtaMPM versions and
hashes, Bluetooth adapter PnP identity/status, Bluetooth ACL/paired flags, and
live render endpoint presence/filter interface. Compare those before a
Connect/Disconnect test. On 2022, only test the failed boundary when a live
Core Audio endpoint and its associated filter path are present; record exact
KS target kind/path hash, property ID/verb/status, queue/action counters, ACL,
PnP/session generation and audio endpoint. The current failed click had no live
endpoint, so there is no supported “missed subscription” or driver rejection
finding yet.

## References

- Microsoft, [KSPROPERTY_ONESHOT_RECONNECT](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-reconnect): filter GET, no value; success means an attempt was made, not that it connected.
- Microsoft, [KSEVENTSETID_PinCapsChange](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/kseventsetid-pincapschange): the set communicates format/jack/property changes, including JackInfoChange.
- Microsoft, [device-interface/device-handle notification lifecycle](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/registering-for-notification-of-device-interface-arrival-and-device-removal): distinguishes interface arrival/removal from notifications scoped to an open device handle.
