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

## Recovered A/B candidate provenance

Read-only revalidation found the existing signed transport-only candidate for the `PresenceNotForDevice` comparison at `C:\A2DP-Research\presence-ab-1622-msvc-package\oa2dp`. Its INF declares 1.6.0.22 and its only intended behavioral delta is the render-child property set to `DEVPROP_FALSE`; its MSVC/WDK build is documented in `PRESENCE-HINT-AB-CANDIDATE-1622.md`. Current package hashes are transport SYS `BA18BDAB774A920F181D32F932720976E2E2EBC706C18E25B78AD511FEE4768C`, INF `E308F1F1B53BD89B6188D5AD2D5AC5C8CCFAB6F3F17C35C3F104DBA2B0BD292B`, and CAT `8156F886635DBF5CAA041E88D8D15C5C4B985A1C0731DEAE56131D5DA3FB88AF`; SignTool verified SYS membership in the CAT. The .21 transport rollback export exists. This package is staged for a future isolated test only; it was not installed. The currently installed audio driver .23 must be retained so the earlier topology-callback bugcheck is not reintroduced by the older .22 audio package.

## 2026-12-17 19:25 +03 — CLI path correction for the next sampler

A further read-only guest check confirmed that the service uses the versioned installation at `C:\Program Files\OpenA2DP\1.6.0\`. The matching sibling `oa2dpctl.exe` is SHA-256 `B0E86BFD137FB0BBF90DC41776A40438916B04D38903E5107954479BCE0A951D` (298,496 bytes). A different `C:\Program Files\OpenA2DP\oa2dpctl.exe` exists with SHA-256 `F86EE574D955E123C2CD3559C2B04B0CD5946DAF6BF14E807CFEADA70F14B726` (856,576 bytes); it does not match the installed service package. The prior sampler could fall through to that root copy and report the wrong control-plane view. `Trace-SettingsBluetoothAudio.ps1` now resolves the CLI adjacent to the registered service executable and refuses cross-version fallback when the service path is known but its sibling CLI is missing. It also emits only numeric counts of new service-log actions (Settings reconnect/disconnect, saved preference, signalling open success/failure), never raw log lines or the device address. Synthetic checks exercise split/incomplete log lines, service action counters, mismatched CLI rejection, and JSONL output; they pass in PowerShell 7 and Windows PowerShell 5.1. This only validates sampler logic; no live capture, Settings action, Bluetooth change, or driver/service change was made.
