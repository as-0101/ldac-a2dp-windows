# OPPO 1.6.0.21: PnP session reset, explicit Connect, and endpoint presence

Date: 2026-12-17
Scope: source audit and reconciliation of existing WIN2022-CODEX evidence. No device, service, driver, pairing, or radio action was performed for this report. Physical host AS-KRM-WS remains out of scope.

## Finding

The current service has two separate gates that match the observed difference between Settings Connect and remove/re-pair, but the Settings-to-KS boundary is still unproven.

`ProfileConnectIntent` is armed by an explicit KS `settings_connect()`, a Bluetooth ACL connection, peer signalling, or active audio demand. `settings_disconnect()` clears the armed state and sets `manually_disconnected_`, which blocks attempts even if Windows later reports a connected ACL. The service's `AudioProfileAction` handler is the point that turns the KS one-shot into `settings_connect()` or `settings_disconnect()`.

When the Bluetooth transport interface disappears, `DeviceManager` stops/removes that `Session`; the next interface arrival creates a session whose `reset_runtime_state()` clears both the armed state and manual-disconnect latch. Therefore a PnP profile/session cycle can restore the service's permission to reconnect, while a Settings Connect that never reaches the KS handler cannot clear the latch. This is a concrete source-level explanation for why re-pair/profile churn may behave differently from the Settings button. It is not proof that the owner's particular re-pair caused the earlier PnP cycle: the timestamped trace showed Bluetooth bus child churn, but did not contain a marker identifying the physical action that initiated it.

## Endpoint behavior is a distinct layer

The audio miniport is installed when the OpenA2DP render child starts. Its topology reports `IsConnected` from the service's `sig_open_` state and advertises jack presence detection. Service jack updates are retried only for transient `ERROR_NOT_READY` responses. The guest has separately shown that a Core Audio endpoint can be absent while `TopologyOa2dp` remains discoverable and accepts a BtAudio BASIC_SUPPORT query. Thus endpoint visibility, KS reachability, Bluetooth ACL, AVDTP signalling, media transport, and audible sound must be recorded separately.

The guest property `DEVPKEY_Device_PresenceNotForDevice=True` is present on the OpenA2DP child, but its effect is not established. This report does not propose toggling it or treating it as the root cause.

## Evidence and limits

- VM installed version was read as OpenA2DP 1.6.0.21 in the 2026-12-17 evidence collection.
- After guest startup, Core Audio enumeration found no OpenA2DP endpoint, while exactly one `TopologyOa2dp` KSCATEGORY interface remained. A no-payload BtAudio BASIC_SUPPORT query succeeded; the service recorded one topology property request and zero queued/taken actions.
- A prior Settings Connect trial showed no service log or counter delta, but that click was not captured in the same marked interval. Other Settings trials likewise do not prove which Windows route was called.
- A direct one-shot KS RECONNECT is only an attempt request. It must not be sent while the earbuds are asleep in the closed case because the current service retains retry intent and can make repeated L2CAP attempts.
- Playback stop/resume recovery is separate: the service idle-suspends after about 3 seconds and retries a failed START only while PCM demand and all channels remain ready. It cannot repair a missing Bluetooth profile/session.

## Next discriminating test

When the owner is back and the OPPO is awake/out of the case, first enumerate all Core Audio ACTIVE+UNPLUGGED render endpoints and record whether an OpenA2DP endpoint maps to its Wave/Topology KS filter. Then capture one timestamped Settings Connect with Bluetooth ACL, OpenA2DP property/queue/action counters, PnP/session transitions, endpoint state, and audible outcome. If an endpoint exists but the Settings click produces no KS/action delta, issue one explicitly confirmed direct-filter RECONNECT as a separate marked action through the same currently available `TopologyOa2dp` interface. If the endpoint does not exist, stop and investigate why PortCls/Core Audio did not publish it before another Settings click. Do not toggle the radio or remove/re-pair during this test. Only then choose whether a 1.6.x code change is warranted.

## Trace-provider validation for the next live click (12:17 local)

Read-only provider metadata inspection on `WIN2022-CODEX` confirmed that the previous GeneralProfile-only strategy would not capture the Bluetooth Policy event provider. The Bluetooth Policy provider is `{0602ECEF-6381-4BC0-AEDA-EB9BB919B276}`; its Operational channel is disabled, and event 9 is successful remote-device connection while event 10 is failed connection. Both event templates contain only `bthAddr` (`UInt64`), so raw ETL and event XML must remain private and the published trace must omit that address. `logman query providers` maps keyword `0x8000000000000000` to the Operational channel and level `0x04` to Informational. The Bthmini provider only exposes events 200–202 for unsupported XDDI/invalid-length packets; it is not the connection-result source. WPR `GeneralProfile` does not list the Bluetooth Policy provider.

No ETW session was started. A tool-policy check rejected a temporary `logman create trace` configuration-validation command before PowerShell launched, so collector-creation syntax is not claimed as validated. No provider channel, driver, service, or pairing setting changed. The next live capture should use a supported short-lived ETW route for the Bluetooth Policy provider and correlate its timestamp with the existing service counter log; sanitize `bthAddr` before any artifact is committed. This is additional setup evidence, not a substitute for the awake-earbud Settings Connect test.

## Scope of OPPO's automatic-connection claim

OPPO's official Enco Buds2 product page says “Instant Auto Connection” after a simple setup through a phone pop-up and says the buds connect automatically once the case is opened. Its footnote limits the quick-connection pop-up to supported ColorOS 11.0+ models. This documents a vendor phone feature; it does not specify Windows Server or guarantee that Windows will initiate an A2DP profile reconnect when the earbuds are removed from a closed case. The Windows test therefore remains a product-specific interoperability test, and must distinguish headset wake/advertising, Bluetooth ACL establishment, OpenA2DP profile channels, endpoint availability, and actual sound. Source: [OPPO Enco Buds2](https://www.oppo.com/en/accessories/oppo-enco-buds2/) (sections “Open Up Flash Connect” and footnote 8).

## Where this code initiates a Bluetooth profile connection

The Microsoft Bluetooth Devices API exposes enumeration, authentication, service enablement and device information, but no `BluetoothConnectDevice` function. Microsoft's documented Bluetooth socket connection path is Winsock `connect()` using a `SOCKADDR_BTH`, addressed either to an RFCOMM/L2CAP port or service UUID. OpenA2DP does not use Winsock: its service calls `IOCTL_OA2DP_OPEN_CHANNEL`; the driver submits a `BRB_L2CA_OPEN_CHANNEL` for the AVDTP PSM to the Bluetooth profile stack. This is the profile-channel open attempt, not a separate request to Windows Settings to establish ACL. See [Bluetooth API header](https://learn.microsoft.com/en-us/windows/win32/api/bluetoothapis/) and [Bluetooth and connect](https://learn.microsoft.com/en-us/windows/win32/bluetooth/bluetooth-and-connect).

In the current source, `settings_connect()` is only reached after the audio miniport queues a BtAudio action and the service consumes it. The service then arms intent and polls `BluetoothGetDeviceInfo().fConnected`; if the ACL is false, it still attempts the driver L2CAP open while that intent remains armed. A successful new pairing can take a different route because Windows brings up transport/PnP children and a new service session resets intent state. This narrows the code-level investigation: do not search for a missing `BluetoothConnectDevice` call or transplant the pairing wizard. First determine why the native Settings click does not generate a BtAudio action, then separately test whether the L2CAP open succeeds when the buds are awake. No live call or device state was changed for this source audit.

Microsoft's contract for `KSPROPERTY_ONESHOT_RECONNECT` specifies a **filter-targeted GET with a null value**; `STATUS_SUCCESS` means the driver attempted connection, not that the peer or audio channel connected. The current driver registers GET+BASICSUPPORT for both Wave and Topology filters and rejects non-GET requests or a nonzero value size before queueing. Thus the implementation matches the documented request shape at source level. Microsoft's separate Kernel Streaming guidance says the legacy Sound Control Panel exposes Connect/Disconnect for the HFP endpoint; that HFP-specific passage is not evidence that the Windows Server 2022 Bluetooth Settings card uses this property for A2DP. The unresolved boundary is whether that Settings click reaches either registered KS filter/property in this VM, especially when the Core Audio endpoint is absent. Sources: [KSPROPERTY_ONESHOT_RECONNECT](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-reconnect), [KSPROPSETID_BtAudio](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/kspropsetid-btaudio), [Kernel Streaming considerations](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/kernel-streaming-considerations).

An independent implementation, [Bluetooth Audio Switch](https://github.com/chrispoulter/bluetooth-audio-switch), reports that it reverse-engineered the Windows Connect button to this same KS mechanism. Its current source enumerates Core Audio endpoints in both ACTIVE and UNPLUGGED states, follows endpoint topology to the connected KS filter, then invokes `IKsControl::KsProperty` with `KSPROPSETID_BtAudio`, `KSPROPERTY_ONESHOT_RECONNECT`, and GET/null. This is corroborating implementation evidence, not Microsoft documentation of the Server 2022 Settings internals. It does make endpoint enumeration the next measurement: if Windows has no OpenA2DP Core Audio endpoint even in UNPLUGGED state, the Settings click may have no endpoint filter through which to issue the one-shot request. Compare [BluetoothAudioService.cs at 73b05d0](https://github.com/chrispoulter/bluetooth-audio-switch/blob/73b05d03b161b206c19d3fa80b6370e18f0b325b/src/BluetoothAudioSwitch/Bluetooth/BluetoothAudioService.cs#L105-L140) and [endpoint enumeration/topology walk](https://github.com/chrispoulter/bluetooth-audio-switch/blob/73b05d03b161b206c19d3fa80b6370e18f0b325b/src/BluetoothAudioSwitch/Bluetooth/BluetoothAudioService.cs#L188-L250).

## Source pointers

- `service/src/reconnect_policy.h`: intent state transitions and `should_attempt()` gate.
- `service/src/session.cpp`: `reset_runtime_state()`, KS action handling, ACL/reconnect polling, jack publication, and playback suspend/resume logic.
- `service/src/main.cpp`: `DeviceManager` session removal/recreation on transport-interface events.
- `service/src/driver_io.cpp`: user-mode `IOCTL_OA2DP_OPEN_CHANNEL` call and timeout.
- `driver/oa2dp/driver.c` and `driver/oa2dp/l2cap.c`: IOCTL dispatch and `BRB_L2CA_OPEN_CHANNEL` submission.
- `driver/oa2dpaudio/toptable.h`, `driver/oa2dpaudio/wavtable.h`, `driver/oa2dpaudio/mintopo.cpp`, and `driver/oa2dpaudio/minwavert.cpp`: KS property registration and GET/null request validation.
- `driver/oa2dpaudio/adapter.cpp`: audio subdevice install on render-child start.
- `driver/oa2dpaudio/mintopo.cpp`: jack state and BtAudio one-shot property handler.
- `research/evidence/2026-12-17/AUDIOENDPOINT-STATE-20261217.md`: endpoint and direct-KS probe evidence.
- `research/evidence/2026-12-17/REPORT-PAIR-RESET-VS-CONNECT-20261217.md`: PnP bus churn, pairing-vs-Connect comparison, and limits.
