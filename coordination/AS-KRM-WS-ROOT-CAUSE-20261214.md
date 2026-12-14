# AS-KRM-WS Bluetooth audio false-connected investigation — 2026-12-14

Physical Windows Server 2022 host investigation; read-only system scope. No driver/service/pairing/radio/registry/output changes.

## Findings

- Owner’s Settings card displayed OPPO Enco Buds2 as Connected while the buds were in the closed case. A bounded read-only sample (18:09:30–18:10:00 Europe/Kyiv) returned Bluetooth API `fConnected=FALSE` for the remembered/authenticated OPPO address on every sample; `oa2dpctl` reported no active OpenA2DP session, and Core Audio did not enumerate an OPPO render endpoint. Thus the UI label did not represent a live ACL/A2DP session in that sample. Exact Settings view-model/property source and invalidation notification remain unproven; do not attribute the label to the audio driver without that trace.
- PnP still had the remembered OPPO root, BTHENUM 0x110B A2DP profile PDO, and OpenA2DP MEDIA PDO. PnP presence/ProblemCode=0 means enumerated/started nodes, not a live radio link.
- Physical services: Intel BTHUSB, oa2dp, oa2dpaudio, bthserv, AudioEndpointBuilder Running; **oa2dpsvc Stopped** (Manual). The kernel filter can remain PnP OK without the user-mode A2DP control/session consumer. A Settings KS action cannot be completed by this consumer while stopped. It was not started because host scope is read-only.
- SCM read-only events identify the current service as `OpenA2DP Service (test)`: installed 00:16:20 from the local 1.6.0.13 test-signed candidate, Running 00:16:28, Stopped 00:56:00 (7036). No 7031/7034 unexpected-stop event was found. This establishes the stop transition, not its initiator/cause; do not treat it as proof of driver hang. `Win32_Service.ExitCode=1077` is not interpreted as the cause.
- Active versions are mixed: `oem3.inf`/oa2dp.sys 1.6.0.8 and `oem20.inf`/oa2dpaudio.sys 1.6.0.13. Active SYS hashes: transport `6DDCB03FBEB167203A03645384F20B5C2DFC2DF0164FE1AA5C6FE7B13A3D28ED`; audio `57A837BBEF2A0FD5CF7B7B7F45BAB91DB671C9505586D0605CD1BEEFC5DCE3CF`.
- Archived service log at 00:54:48 recorded AVDTP signaling/media open, then “could not publish current jack connection state”; the same snapshot had zero BtAudio property/action counters. The log predates the live host sample and does not prove a Settings click occurred. Existing code discarded the Jack IOCTL’s Win32 status, so the exact failure was hidden.
- “Audio Sink Service” candidate is `%SystemRoot%\\INF\\bth.inf`, model `BTHENUM\\{0000110b-...}_GENERIC`, install section `BthGenericService`. It only writes `GenericDriverInstalled=1` and uses `AddService = , ... ; null service install`: **no service, ServiceBinary, SYS, KS filter, or audio endpoint**. There is no machine code for this INF candidate to disassemble. It is a generic BthEnum profile/PnP placeholder, not Microsoft’s functioning A2DP driver.
- Windows Server 2019’s separate Microsoft A2DP package uses the 110B profile and `BthA2dp.sys`; BtaMPM is a dependency payload, not the profile service. Its preserved 10.0.17763.1 payload has no established signed/applicable Server 2022 20348 install path; it was not installed.
- Intel USB adapter is independently PnP OK on `oem25.inf`, Intel 23.50.0.2, service BTHUSB Running. The Settings “Driver unavailable” text does not match this physical devnode; its exact UI-to-instance mapping is not yet traced.
- OPPO devnode capabilities are 196 (0xC4), including `CM_DEVCAP_REMOVABLE` (0x04). This explains why legacy Safe Remove can list the Bluetooth child; it does not mean USB storage or a live audio stream.
- Static disassembly of the actual Settings DLL shows Connect sends KS `KSPROPSETID_BtAudio/KSPROPERTY_ONESHOT_RECONNECT`; Disconnect sends `ONESHOT_DISCONNECT` and then separately calls `BluetoothDisconnectDevice(NULL,address)`. The overall failure can come from either phase. Static analysis does not establish which branch a particular click took or the source of the Connected label.
- 1.6.0.8/1.6.0.13 source has BtAudio one-shot properties on Wave and Topology and action queueing, unlike the older 1.6.0.5 snapshot. Source registration alone does not prove installed binary route or service consumption.

## Diagnostic source change and build

Local isolated 1.6.0.13 candidate only: changed `AudioEndpoint::set_connected` to return the original Win32 IOCTL status and made all four callers log status plus requested Jack state. Added 2-line comments to the declaration/implementation. This is diagnostic; no speculative retry/order change was made because the actual failure code was previously discarded. Zig service build compiled all 12 translation units and linked successfully. New service SHA-256: `8ECF1D48159AB73F6312355401BCA2252E00318D1B2887B100ACCD4769812C71`; SBC DLL: `49EF9208988FC72E5A8CB29C8A63FA10B281D089D338A9A7496878F77001FA21`. Not installed or run.

## 1.6 / 1.7 decisions

For 1.6.x, validate only in a disposable Server 2022 VM with oa2dpsvc running: trace one Settings Disconnect/Connect across direct KS target, Wave/Topology property and result, queue accepted/rejected, service dequeue, Bluetooth API ACL, BTHENUM arrival/removal, AVDTP, endpoint/jack state and the separate BluetoothDisconnectDevice phase. Then fix only the failed stage. Keep the physical host untouched.

For 1.7.x, maintain distinct Paired, ACL, AVDTP signaling, media, endpoint Jack, and stream states. Never derive Connected from remembered pairing or PDO presence. Publish Jack only after transport/endpoint readiness and clear it on failed setup, ACL loss, manual Disconnect and PnP removal. Route KS actions through one asynchronous per-device state machine; acknowledge success only after stack/session observation. Keep radio toggle separate from A2DP. Preserve PnP query-remove drain and release.

## Evidence and limits

Local detailed report: `C:\\A2DP-Research\\A2DP-CAUSE-ANALYSIS-AS-KRM-WS-20261214.md`. Host snapshot/script: `HOST-OPPO-A2DP-READONLY-20261214.md` and `Read-HostOppo-20261214.ps1`. Settings static analysis: [settings-button-native-analysis-20261206.md](https://github.com/as-0101/ldac-a2dp-windows/blob/coordination/server2019/coordination/settings-button-native-analysis-20261206.md). Exact provider for stale Connected and exact Jack IOCTL error remain open; successful native Disconnect/Connect and restored sound are not yet demonstrated. Microsoft references: [Bluetooth driver stack](https://learn.microsoft.com/en-us/windows-hardware/drivers/bluetooth/bluetooth-driver-stack), [BluetoothGetDeviceInfo](https://learn.microsoft.com/en-us/windows/desktop/api/bluetoothapis/nf-bluetoothapis-bluetoothgetdeviceinfo), [KSPROPERTY_ONESHOT_DISCONNECT](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-disconnect), [CM_DEVCAP_REMOVABLE](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/troubleshooting-the-implementation-of-container-ids).


## Why Settings can report Disconnect failure while nothing is connected

In the measured sample the Bluetooth API already reported ACL disconnected. Settings’ static Disconnect path calls the Bluetooth stack disconnect function after the KS request; Microsoft documents its lower `IOCTL_BTH_DISCONNECT_DEVICE` can complete with `STATUS_DEVICE_NOT_CONNECTED`. This strongly fits the screenshot: Settings tries to disconnect an already-down ACL, receives failure, and retains a stale Connected presentation. The exact returned API HRESULT and view-model refresh were not captured on the physical host, so this is a supported causal explanation, not yet a click-correlated proof. Independently, the stopped `oa2dpsvc` cannot consume the queued KS action on this host.


## Reproducible read-only synchronized trace collector

Added [Trace-SettingsBluetoothAudio.ps1](https://github.com/as-0101/ldac-a2dp-windows/blob/coordination/server2019/coordination/Trace-SettingsBluetoothAudio.ps1). It records timestamped JSONL samples of Bluetooth API state, service/PID/process activity, optional read-only OpenA2DP CLI status, Core Audio endpoint presence/state, and last service-log activity. A separate manual marker records requested Connect/Disconnect and owner-observed Settings label. It does not inject UI input, start/stop services, or change devices/settings.

Validation: PowerShell parser PASS; synthetic trace PASS (Settings says Connected while API false, service stopped and endpoint absent, followed by DisconnectError); manual marker PASS. Local SHA-256: `DB983CB8E9F05442CC9ECBEFD60C9B67425916A1EE33A245A7FCE01093DFD967`. No physical live capture was run. One diagnostic stimulus is needed: with the existing Settings Connected card visible, run a 90-second capture, manually mark Disconnect immediately before one Settings Disconnect click, then wait for capture completion without changing pairing or radio state.


Convenience launcher: [Run-SettingsDisconnectTrace.ps1](https://github.com/as-0101/ldac-a2dp-windows/blob/coordination/server2019/coordination/Run-SettingsDisconnectTrace.ps1). It starts the read-only sampler in a background PowerShell job, places the manual marker, asks the owner to click once, and waits for the bounded capture. PowerShell parser validation PASS; local SHA-256 `FB26CEF69F0DEC679770CE5BCFADA40D8A78447BEFE56F82756CEDE8577228AE`. It does not modify driver/service/radio/pairing state.


## Owner's one Disconnect attempt — follow-up

Owner pressed Disconnect once with OPPO in the closed case. Settings changed from Connected to “Не удалось отключиться” and continued offering Disconnect. Manual marker: 2026-12-14 19:44:44 +02. A subsequent simple read-only snapshot at 19:49:21 returned Bluetooth API success with `Connected=False`, `Remembered=True`, `Authenticated=True`; `oa2dpsvc` was still Stopped; present AudioEndpoint PnP nodes were only local speakers/monitor audio, no OPPO endpoint. The UI did not transition to Connect. This supports stale Settings state after an already-down ACL, but the snapshot was not synchronized to the screenshot because the trace worker failed before writing events; exact `BluetoothDisconnectDevice` HRESULT is not known. The sampler wrote the marker but no `events.jsonl`; its worker was stopped. No driver/service/device changes were made and no repeat click is requested.


## Failed collector review and one minimal discriminator

The 90-second setting bounded only the outer loop. A single sample called BluetoothGetDeviceInfo, CIM service lookup, process lookup, Core Audio COM endpoint enumeration, optional oa2dpctl status and log reads before writing its first JSONL row. None has a per-call deadline, cancellation, or stage breadcrumb. A stall therefore leaves only the separately written marker and no `events.jsonl`; observed CPU usage does not identify which call stalled. The visible console was separately waiting on its explicit `Read-Host` confirmation prompt.

Two explanations remain: (1) the Bluetooth AEP provider reports stale `System.Devices.Aep.IsConnected=true` while `BluetoothGetDeviceInfo.fConnected=false`; (2) AEP/API state is false but the Settings page fails to refresh after Disconnect reports an error. The previous Settings static route includes both a KS action and `BluetoothDisconnectDevice`; `oa2dpsvc` was stopped, and the remote ACL was already down. Exact API HRESULT is unrecorded.

Minimal discriminator with no new button press: read `System.Devices.Aep.IsConnected` and `System.Devices.Aep.IsPaired` for OPPO at the same instant as Bluetooth API `fConnected`. AEP true/API false isolates stale Bluetooth AEP/provider state; both false while Settings retains its error isolates Settings presentation/refresh. Microsoft documents these as distinct AEP properties and warns cached paired endpoints remain discoverable: [Device information properties](https://learn.microsoft.com/en-us/windows/apps/develop/devices-sensors/device-information-properties). This read has not yet been performed. No new physical-host script/action or driver/service change was made after the broken trace.


## Bounded live reads: Bluetooth API and AEP projection

Saved independently under `C:\\A2DP-Research\\AEP-ACL-READONLY-20261214`. Bluetooth API completed at `2026-12-14T18:49:41.8959362Z`: return 0, `fConnected=0`, remembered=true, authenticated=true. The AEP `DeviceInformation` read failed immediately because `Windows.Devices.Enumeration.DeviceInformation` cannot be resolved by the available WinRT projections; bounded probes in PowerShell 7.6.9/.NET 10 and Windows PowerShell 5.1/.NET 4.8 both failed, despite `Windows.Devices.winmd` existing. This is a tooling limitation, not an AEP state result. The safe alternative for actual Bluetooth ACL state is the successful Bluetooth API read. A later PnP endpoint/service check had no OPPO endpoint and `oa2dpsvc` Stopped; it was not simultaneous with the screenshot/click.

Established: Bluetooth API reports no live ACL while Settings still presents Connected/error. Unresolved: whether AEP `IsConnected` itself is stale or only Settings' view-model. Do not change OpenA2DP code based on this card-state mismatch alone. No physical host driver/service/settings changes were made.
