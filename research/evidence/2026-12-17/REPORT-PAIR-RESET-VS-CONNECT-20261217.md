# Pair reset versus Settings Connect — 2026-12-17

## Scope

WIN2022-CODEX only. OpenA2DP transport/audio drivers 1.6.0.21 were selected and the `oa2dpsvc` service was running. The physical host was not accessed. This note compares the current service/PnP observations with the user's report that a failed Disconnect cannot be recovered by Settings Connect, while Remove + pair has restored operation in earlier attempts.

## Read-only VM evidence

- The guest log contains an A2DP interface removal at 02:02:33.980 local time, then an interface arrival at 02:02:37.558. The service ended the prior session and created a new session at 02:02:37.574.
- At 02:02:39.653, the new session reported its audio-control interface ready. Its BtAudio property, reconnect/disconnect, queue and action counters were all zero.
- At 02:07 local, a five-second read-only sample returned Bluetooth API `Connected=False`, `Remembered=True`, `Authenticated=True`; OPPO Bluetooth PnP present; OpenA2DP MEDIA child present; AudioEndpoint count 0; service Running. The service log size and last-write time remained fixed at the 02:02:39.653 initialization snapshot.
- `oa2dpctl status` returned `connecting`, 0 Hz, 0 channels, 0 bits, 0 kbit/s.
- The owner reported that Settings **Connect** failed. That click was not timestamped inside the sample, so the sample cannot be used to attribute it to a particular Bluetooth-stack call. The unchanged service log means no corresponding OpenA2DP BtAudio action was observed after the new session's zero baseline.

Trace: `TRACE-OPPO-POST-FAILED-CONNECT-20261217.jsonl` (booleans and timing only; no Bluetooth address).

## Source relationship

The service subscribes to the OpenA2DP transport-interface PnP arrival/removal events. A newly created `Session` initializes its connection-intent state to reset. A Settings Connect that reaches the audio filter is handled separately as a BtAudio one-shot action; the service clears manual-disconnect suppression and arms the profile retry. The retry loop otherwise attempts only when that intent is armed or Windows reports a live ACL.

This gives a concrete, testable explanation for the user's observation: rebuilding the paired A2DP service node can replace the service session and reset its local suppression state, while the Settings Connect action has not been observed at the OpenA2DP KS/service boundary in prior captures. It does **not** prove that the 02:02 PnP cycle was caused by re-pairing; it could also be another Windows PnP transition. The owner is being asked to identify which action occurred at that timestamp.

## Engineering consequence

The useful comparison is the event ordering produced by the OS pairing/profile-enumeration flow versus the Settings Connect path: BTHENUM A2DP interface arrival/removal, OpenA2DP session creation/reset, audio-child and endpoint arrival/state, Bluetooth ACL state, AVDTP signaling, and KS BtAudio request/queue/dequeue. Pairing itself belongs to the Windows Bluetooth stack; OpenA2DP should react correctly to the resulting interface/PnP/profile events rather than reimplement pairing inside the kernel driver.

No source or driver changes were made from this observation. The next code decision is gated on identifying the 02:02 PnP stimulus and capturing one Connect request with the audio endpoint present, so a missing KS route can be separated from a peer/ACL timeout.

## Superseding PnP evidence (02:12 local)

Subsequent read-only inspection found Kernel-PnP Device Management Event 1010 at 02:01:52 and 02:02:33: the Bluetooth bus reported BTHLE, RFCOMM, and multiple BTHBRB children absent. OpenA2DP's session was removed and recreated during this Bluetooth bus/enumerator churn. DeviceSetupManager/Admin Event 112 at roughly the same times means only that the device container was serviced; it does not prove a pairing action or establish that DeviceSetupManager caused the bus restart. Therefore the earlier proposed identification of the interface cycle as re-pairing is unconfirmed and must be treated as superseded. See `CHECKPOINT-OPPO-CONNECT-AUDIO-20261217.md` for the current interpretation and next test.

## Corrected endpoint target and current closed-case snapshot (2026-12-17)

A read-only COM check earlier today found the retained `OpenA2DP Bluetooth Headphones` Core Audio endpoint in `DEVICE_STATE_UNPLUGGED` (8), with a container ID matching the paired OPPO, and `IDeviceTopology` connector 0 connected to `TopologyOa2dp`. This is distinct from `Get-PnpDevice -PresentOnly -Class AudioEndpoint`, which returned zero. Thus the endpoint target still exists for a user-mode client that enumerates unplugged MMDevices, even though the audio endpoint PnP node is not currently present. The KSPROPSETID_BtAudio contract is documented by Microsoft as audio-driver filter properties; that documentation alone does not establish that the Bluetooth Settings card calls them.

At 2026-12-17 11:07:11.829 +03, a new read-only snapshot while the owner reported the earbuds in the case showed `oa2dpsvc` Running, OPPO Bluetooth node present/OK, OpenA2DP MEDIA child present/OK, and OpenA2DP transport present/OK; `PresentOnly` AudioEndpoint count was zero. This snapshot did not sample Bluetooth ACL or repeat the COM MMDevice query. No driver, service, adapter, pairing or physical-host state was changed. Sanitized artifact: [`TRACE-OPPO-READONLY-STATE-20261217-R1.json`](TRACE-OPPO-READONLY-STATE-20261217-R1.json).

This also sharpens the user’s pairing-versus-Connect hypothesis. The evidence supports a difference at Windows profile/PnP/session lifecycle: pairing or profile re-enumeration can remove/recreate the BTHENUM transport interface, causing a new service session, while an ordinary Settings Connect may leave the existing session and its explicit-disconnect latch untouched if no KS action arrives. The observed PnP restart was not action-marked, so it is not proven to have been caused by re-pairing. No pairing implementation should be copied into the kernel driver; instead compare the same unplugged MMDevice connector’s KS one-shot route with Settings Connect after the OPPO is awake. Microsoft documents the KS property as a filter-targeted attempt and explicitly says success does not guarantee the Bluetooth connection itself succeeded ([KSPROPERTY_ONESHOT_RECONNECT](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-reconnect)).

`BluetoothSetServiceState` was checked as a possible shortcut and excluded: Microsoft documents it as installing/removing the device driver associated with a Bluetooth service, and lists no supported Windows Server version. It is not documented as a connection request and risks another PnP cycle ([BluetoothSetServiceState](https://learn.microsoft.com/en-us/windows/win32/api/bluetoothapis/nf-bluetoothapis-bluetoothsetservicestate)).

## Direct filter route after the MMDevice endpoint disappeared

The VM System log records user-initiated shutdown at 02:19:24, EventLog stop at 02:19:30, and EventLog startup at 10:30:30. `oa2dpsvc` then started at 10:30:42 local time. At 11:14:28, a new Core Audio enumeration over ACTIVE, DISABLED, NOTPRESENT and UNPLUGGED render endpoints found no OpenA2DP MMDevice endpoint. This brackets the endpoint record's disappearance to the guest shutdown/start interval; it does not explain why Windows failed to recreate the endpoint while the headset was disconnected. However, `KSCATEGORY_AUDIO` still exposed exactly one present `TopologyOa2dp` filter. A direct no-payload BtAudio BASIC_SUPPORT query succeeded; the service counter incremented to topology property count 1 (`id=0`, `verb=0x00000200`, `value=64`, success), with zero queued or taken actions. This proves a user-mode client can reach the reconnect property handler even when the endpoint enumeration route has vanished; it does not yet establish what native Settings uses on this Server build.

The probe and sanitized output are committed as [`BtAudioFilterProperty.ps1`](../../../tools/BtAudioFilterProperty.ps1) and [`TRACE-OPPO-DIRECT-KS-PROBES-20261217-R1.json`](TRACE-OPPO-DIRECT-KS-PROBES-20261217-R1.json). While the owner has the earbuds inside the closed case, no RECONNECT or DISCONNECT one-shot has been sent. Later, with them awake, compare one Settings Connect against a separate, confirmed direct-filter RECONNECT. The latter is not a replacement claim for Settings; it is a controlled discriminator to show whether endpoint selection or lower Bluetooth/profile setup is the remaining boundary.
