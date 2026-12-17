# WIN2022-CODEX post-reboot state — 2026-12-17

## Read-only confirmation

A read-only WinRM inspection of the authorized test guest confirmed a restart. `Win32_OperatingSystem.LastBootUpTime` was 2026-12-17 16:57:05 guest time. System event 41 and WER event 1001 were recorded at 16:57:07 and 16:57:14; WER reports bugcheck `0xD1` and a guest-local `C:\Windows\MEMORY.DMP`. A fresh CDB pass resolves the active stack through `oa2dpaudio!EventHandler_Topology` and `Oa2dpDispatch`; the available kernel symbols are mismatched, so its `ntoskrnl` bucket is not used. The exact source mapping and build/install history remain in `REPORT-TOPOLOGY-EVENT-BUGCHECK-0xD1.md`.

The screenshot's driver properties dialog identifies **OpenA2DP Bluetooth Audio Transport**, which is still 1.6.0.21. The current guest's OpenA2DP render MEDIA driver is 1.6.0.23 (`oem14.inf`); transport remains 1.6.0.21 (`oem2.inf`). `oa2dp` and `oa2dpsvc` are running. The only System/WER bugcheck report found since the 1.6.0.23 installation is the earlier 0xD1 event. No post-install crash has been observed in the checked event window.

## Current device and audio state at 18:55 +03

- OPPO Bluetooth, OpenA2DP transport, and OpenA2DP render MEDIA nodes are present and report `OK`.
- The retained OPPO AudioEndpoint devnode is `Present=False`, `Status=Unknown`; no present OPPO/OpenA2DP Core Audio endpoint is available.
- The render MEDIA node reports `DEVPKEY_Device_PresenceNotForDevice=True`.
- The OpenA2DP source checked on branch `research/oppo-topology-event-nonpaged-1623` does not set or clear this property. Its persistence is plausible because Microsoft documents that device properties written with `IoSetDevicePropertyData` persist across restarts on Windows 8 and later; this does not identify which component last set this value or prove that it suppresses this endpoint.

At 18:38 guest time, Kernel-PnP events 400/410 configured and started the OpenA2DP render child on 1.6.0.23; DeviceSetupManager event 112 reported generic servicing for OPPO. The OpenA2DP service log records a PnP query-remove and session teardown in the same minute. This establishes a PnP lifecycle transition, not its initiating user action or audible output. At the later snapshot the Core Audio endpoint was still absent.

## Limits and next discriminator

No pairing, Bluetooth toggle, playback, driver/service change, or operation on physical AS-KRM-WS occurred during these reads. The buds were last reported stored in the closed case; no live Bluetooth ACL or audio playback is inferred from their remembered PnP records. Existing candidate BTHPORT/Policy traces still lack a fresh payload event, so a Settings Connect test is not armed. The next useful runtime comparison requires an awake peer and a synchronized, validated capture of the Bluetooth transition, endpoint state, property counters, service/session state, and user-confirmed sound. Do not claim that the property value is the cause until an isolated, reversible A/B demonstrates that changing only that property restores the endpoint or Settings path.

## Microsoft reference

Microsoft documents that `IoSetDevicePropertyData` stores an internal copy of device property data and that Windows 8/Server 2012 and later treat the flags as persistent: [IoSetDevicePropertyData](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iosetdevicepropertydata).

## Endpoint state events in the PnP window

A remote-side query of `Microsoft-Windows-Audio/Operational` Event 65 over the same guest PnP setup window returned 12 endpoint-state changes from 18:38:24 to 18:38:25: ten `DEVICE_STATE_NOTPRESENT` (4) and two `DEVICE_STATE_UNPLUGGED` (8), with no Active state. Kernel-PnP 400/410 configured and started the .23 render child in that window, and the service logged query-remove/session teardown. This confirms brief endpoint state churn during PnP setup but does not establish that `PresenceNotForDevice` caused it or identify the initiating action.

A read-only recorder readiness check found no active `DotOPPO`/`DotCase` ETW session. The guest has the synchronized Bluetooth ETW and audio/ACL sampler scripts at the expected hashes; no trace window was started because the buds were last reported closed in the case.
