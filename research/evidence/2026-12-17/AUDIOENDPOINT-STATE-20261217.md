# Audio endpoint state while OPPO is in the case — 2026-12-17

## Scope

Read-only inspection of `WIN2022-CODEX` while the owner reported the earbuds were in the closed case. No Bluetooth action, pairing, playback, service operation, driver operation, or physical-host access was performed.

## Live observations

- `AudioEndpointBuilder`, `Audiosrv`, and `oa2dpsvc` were all running.
- The present OpenA2DP render MEDIA devnode was `Status=OK`, `ProblemCode=0`, and bound to `oa2dpaudio`.
- The OpenA2DP Wave and Topology interfaces under `KSCATEGORY_AUDIO` were both enabled.
- `Get-PnpDevice -PresentOnly -Class AudioEndpoint` returned no endpoint. The separate retained `Наушники (OPPO Enco Buds2)` `SWD\\MMDEVAPI` devnode was `Present=False`, `Status=Unknown`.
- Crucially, the Core Audio `MMDevice` API still enumerated `OpenA2DP Bluetooth Headphones` as `DEVICE_STATE_UNPLUGGED` (`8`). Its container ID matched the paired OPPO device. Read-only `IDeviceTopology` inspection of connector 0 returned success and a connected target classified as `TopologyOa2dp`.
- The same read found `DEVPKEY_Device_PresenceNotForDevice=True` on the OpenA2DP audio child. This value is being recorded as a correlation, not asserted as the cause.

## Historical endpoint transitions

`Microsoft-Windows-Audio/Operational`, Event 65, records show the OpenA2DP endpoint transitioning to state `8` and then state `4` during earlier disconnect windows. Microsoft defines these as `DEVICE_STATE_UNPLUGGED` and `DEVICE_STATE_NOTPRESENT`. The Audio Endpoint Builder algorithm distinguishes them: Unplugged means it can trace a path from the endpoint bridge to a PCM host pin, while NotPresent means that path was not found (when jack detection is unsupported for that endpoint). This transition is consistent with the current retained-but-not-present MMDevice record.

This corrects the earlier endpoint-boundary inference: absence from the current PnP-present list does **not** mean there is no Core Audio endpoint target. The MMDevice `UNPLUGGED` endpoint remains associated with the OPPO container and its topology connector resolves to the OpenA2DP topology filter. A client enumerating Active|Unplugged endpoints can address this filter without the radio ACL being connected. This is consistent with Microsoft’s endpoint states and the independent `bluetooth-audio-switch` route.

Earlier logs still show real PnP churn: on 2026-12-16 at 22:11:17 the Kernel-PnP/Configuration log recorded removal of the OpenA2DP render devnode; at 22:11:27 it recorded configuration/start of that devnode. That timestamp was not synchronized to a user action and cannot be attributed to case closure or Settings Disconnect. Source review shows `Oa2dpEvtPrepareHardware` creates the render child under the enumerated A2DP transport node and `Oa2dpEvtReleaseHardware` stops channels and posts DeviceGone. Parent profile PnP removal can therefore recreate the audio function, but the current live MMDevice endpoint target is available despite the separate stale PnP node.

This weakens the earlier hypothesis that Settings failed simply because it had no KS target. The next discriminator is to compare one Settings Connect with an equivalent user-mode one-shot KS request while this `UNPLUGGED` endpoint is present: verify whether Settings increments the OpenA2DP request/action counters, then verify whether the explicit one-shot does. Neither path’s acceptance alone proves the earbuds physically connected or produced audible audio.

## Why this matters to Settings Connect

The public `bluetooth-audio-switch` implementation selects Core Audio endpoints in Active or Unplugged states, matches them to paired devices by container ID, obtains the connected KS filter from topology connector 0, and sends the one-shot property. The live endpoint meets those criteria. Its README/source says this is the same mechanism Windows Settings uses; that is independent project evidence, not Microsoft confirmation of the route in this specific Server build. Microsoft's one-shot reconnect contract is filter-targeted and `STATUS_SUCCESS` only confirms an attempt, not a successful Bluetooth connection.

The endpoint lookup itself is not currently a sufficient explanation for Settings Connect failure. The prior Settings clicks still showed no service action/ACL transition, while a direct KS request reached the handler in a different test. The test to isolate the remaining boundary must use the same live unplugged endpoint and capture both request paths separately.

## Next discriminating test

When the owner is available and the earbuds can be awakened, record endpoint state/container/filter mapping and counters, then capture one Settings Connect. If it produces no KS action, run one user-mode one-shot through that same connector target as a separate marked event. Compare Bluetooth ACL, L2CAP result, endpoint state, and audible output. Do not alter `PresenceNotForDevice` or install a candidate until this route comparison is captured.

## Sources

- Microsoft, [Audio Endpoint Builder Algorithm](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/audio-endpoint-builder-algorithm)
- Microsoft, [DEVICE_STATE_XXX constants](https://learn.microsoft.com/en-us/windows/win32/coreaudio/device-state-xxx-constants)
- Microsoft, [KSPROPERTY_ONESHOT_RECONNECT](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-reconnect)
- Independent route comparison: [bluetooth-audio-switch `BluetoothAudioService.cs`](https://github.com/chrispoulter/bluetooth-audio-switch/blob/main/src/BluetoothAudioSwitch/Bluetooth/BluetoothAudioService.cs)

## Endpoint absence and direct KS control check after VM restart

At 2026-12-17 11:14:28 +03, the Core Audio COM probe enumerated one render endpoint in all four device states, but found no `OpenA2DP Bluetooth Headphones` match. System events show a user-initiated guest shutdown (1074 at 02:19:24; EventLog stopped at 02:19:30) and EventLog startup at 10:30:30. `oa2dpsvc` then started at 10:30:42. The prior `UNPLUGGED` MMDevice record was not present after this guest shutdown/start cycle. This explains the timing of its disappearance from enumeration, but it does not establish why Core Audio did not recreate the endpoint during boot while the headset remained disconnected.

The KSCATEGORY_AUDIO filter remains independently addressable. A new no-behavior probe found exactly one present interface whose path identifies `TopologyOa2dp`. Sending `KSPROPSETID_BtAudio` BASIC_SUPPORT (property id 0) directly to that filter returned success, 40 bytes. The service then recorded `topology(count=1, id=0, verb=0x00000200, instance=0, value=64, status=0x00000000)`, while `queue(accepted=0)` and `actions=0` remained unchanged. This proves the filter property handler is reachable without a Core Audio MMDevice endpoint. It does **not** prove that Windows Settings can reach it, nor does it test an actual Connect or sound. The owner reported the earbuds in the closed case; no one-shot action was sent.

The direct-filter diagnostic is [`tools/BtAudioFilterProperty.ps1`](../../../tools/BtAudioFilterProperty.ps1). Its default `Status` only enumerates interfaces. `BasicSupport` is an explicit no-payload capability query. `Reconnect` and `Disconnect` each issue exactly one GET and require `ShouldProcess` confirmation. The Core Audio route probe is [`tools/BtAudioEndpointProbe.ps1`](../../../tools/BtAudioEndpointProbe.ps1), which reports ACTIVE/UNPLUGGED/NOTPRESENT state and validates the topology connector before acting.

Sanitized evidence: [`TRACE-OPPO-DIRECT-KS-PROBES-20261217-R1.json`](TRACE-OPPO-DIRECT-KS-PROBES-20261217-R1.json). The next useful awake-device discriminator is: one marked native Settings Connect; check the service counters; if unchanged, send one confirmed direct-filter reconnect through `BtAudioFilterProperty.ps1` and observe ACL, endpoint creation, channel setup, streaming and audible sound separately. Do not issue the one-shot while the buds are asleep in the case because its existing retry intent can continue polling failed L2CAP opens.

## Refreshed closed-case snapshot

At 2026-12-17 11:54 +03, the owner again reported the earbuds in the closed case. A read-only query of `WIN2022-CODEX` confirmed both installed OpenA2DP drivers are 1.6.0.21; the OPPO Bluetooth node, OpenA2DP Bluetooth Audio Transport, and OpenA2DP MEDIA device all reported PnP `OK` with problem code 0. `BtAudioEndpointProbe.ps1 -Action Status` returned `MATCH_COUNT=0 RENDER_ENDPOINTS_ENUMERATED=1`: one render endpoint was enumerated, but it was not the named OpenA2DP endpoint. The service remained Running. Its last logged BtAudio telemetry at 11:43:12 showed the earlier two topology BASIC_SUPPORT requests, zero reconnect/disconnect requests, zero queued actions, and zero consumed actions. No Bluetooth command or pairing change was sent in this snapshot.

This is a current in-case baseline only. PnP `OK` on the render MEDIA device is not evidence of a Core Audio endpoint or physical Bluetooth connection, and the absent Core Audio endpoint does not identify why Settings Connect failed. The next code-path discriminator remains a timestamped Settings Connect with the earbuds awake, correlated against BtAudio counters and Bluetooth/endpoint state; do not trigger it while they sleep in the closed case.

## Diagnostic boundary for the next Settings click

The service already provides a sharper discriminator than the earlier empty provider ETW trace. `Session::start()` polls `IOCTL_OA2DP_AUDIO_GET_BT_DIAGNOSTICS` once per second while its audio control handle is ready. It logs a snapshot on first success and logs again whenever any BtAudio property, queue, or action counter changes. The 2026-12-17 guest log confirms session `OPPO Enco Buds2` and `audio control interface ready for Bluetooth profile actions` at 10:30:42.988, followed by successful diagnostics snapshots at 11:18:09 and 11:43:12.803. Thus, for a future timestamped native Settings click, a ready service session plus no new BtAudio counter log means the request did not reach the driver's registered handler; a request-counter change but no accepted/taken action localizes it inside the handler/queue boundary; an accepted/taken reconnect action with `fConnected` still false localizes it below the action queue at Bluetooth signalling/ACL. The service control handle is opened with share mode 0 (`service/src/driver_io.cpp::DriverHandle::open`), so a second process cannot reliably query this IOCTL in parallel; use the service log as the authoritative counter record.

This instrumentation does not identify which internal Windows component receives the Settings button when the driver counter stays unchanged. It also does not replace checking the subsequent ACL, L2CAP result, endpoint, media stream, and audible output. Keep the earbuds awake for the marked click; do not send direct RECONNECT while they sleep in the closed case.

## Bluetooth API confirmation while the case is closed

At 2026-12-17 12:04:54 +03, a no-inquiry Bluetooth API read found exactly one OPPO name match with `remembered=true`, `authenticated=true`, and `fConnected=false`. PnP and driver versions remained unchanged; the service was Running; Core Audio still enumerated one render endpoint but no OpenA2DP-named endpoint. Sanitized snapshot: [`TRACE-OPPO-CASE-STATE-1204-20261217.json`](TRACE-OPPO-CASE-STATE-1204-20261217.json). The repeatable read-only helper is [`tools/Get-BluetoothPeerState.ps1`](../../../tools/Get-BluetoothPeerState.ps1); it explicitly sets `fIssueInquiry=false` and never emits the device address. This confirms the current in-case state is paired but ACL-disconnected; it says nothing about what will happen when the earbuds wake.

## Refreshed closed-case snapshot — 12:15 local

After the owner again reported the earbuds inside the closed case, a read-only guest query at 12:15:06 found exactly one remembered/authenticated OPPO entry with `fConnected=false`. Both OpenA2DP drivers were 1.6.0.21 and `oa2dpsvc` was Running. The OPPO Bluetooth node, OpenA2DP MEDIA node, and OpenA2DP transport node all remained present with `CM_PROB_NONE`. Core Audio enumerated one unrelated render endpoint and no named OpenA2DP endpoint. The service log had not changed since 11:43:12; its last diagnostic snapshot still showed zero reconnect/disconnect requests, zero queued actions, and zero actions taken. Sanitized snapshot: [`TRACE-OPPO-CLOSED-CASE-STATE-1215-20261217.json`](TRACE-OPPO-CLOSED-CASE-STATE-1215-20261217.json).

This narrows the *current* state: the Bluetooth bus has not removed the OPPO/OpenA2DP PnP nodes, but the A2DP ACL is down and Core Audio has no OpenA2DP endpoint. It does not resolve what Windows does at case ejection or prove why earlier Settings Connect attempts failed. Next useful live step remains a synchronized awake-earbud action window; no action was sent while they were in the case.

## Recheck with earbuds in the closed case — 12:40 local

At 12:40:49 +03, a read-only WinRM query reconfirmed OPPO Bluetooth and OpenA2DP transport/render PnP nodes as OK (problem code 0), `oa2dpsvc` Running, and the retained OPPO `SWD\\MMDEVAPI` endpoint as `Unknown` with `IsPresent=false`. Running `BtAudioEndpointProbe.ps1 -Action Status` in memory on the guest again returned `MATCH_COUNT=0 RENDER_ENDPOINTS_ENUMERATED=1`. The Audio Operational log is enabled (558 records), but this query did not read or correlate event payloads. No Bluetooth property, reconnect request, pairing operation, playback action, service change, or driver change was made. The refreshed details are in [`TRACE-COREAUDIO-ENDPOINT-MISSING-1235.json`](TRACE-COREAUDIO-ENDPOINT-MISSING-1235.json).

The new check confirms the discrepancy persists: the OpenA2DP render MEDIA devnode is started, but Core Audio exposes no OpenA2DP endpoint; only the stale OPPO endpoint record remains. Since the earbuds are asleep in the closed case, this cannot tell whether waking/re-pair enumeration will recreate the endpoint, nor whether that endpoint loss caused the earlier silent stream. Keep the next owner interaction for one synchronized awake-device capture. Before that, inspect the Audio Operational events around endpoint removal/recreation after boot and correlate their endpoint/container identifiers with the current driver’s jack and PnP lifecycle. Do not issue a one-shot reconnect while the buds are in the case.

## Event 65 endpoint-state history — 00:21 to 02:02 guest time

The Audio Operational event message resource was not rendering text in PowerShell, so I parsed Event 65 XML `EventData` directly. From 00:00 through the latest record at 02:02:37 guest local time there are 51 endpoint-state records: 5 transitions to state 1 (Active), 24 to state 4 (NotPresent), and 22 to state 8 (Unplugged). Names were `OPPO Enco Buds2` on 37 records, `OpenA2DP Bluetooth Headphones` on 10, and `UNKNOWN` on 4. The latest record is OpenA2DP state 8 (Unplugged); the later 12:42 read-only Core Audio enumeration finds no OpenA2DP endpoint and the retained OPPO endpoint PnP record has `IsPresent=false`.

This proves substantial endpoint state churn during the earlier interactive testing window and gives a concrete path to investigate: compare the AudioEndpointBuilder/PortCls endpoint notifications and jack-presence state as the A2DP function appears/disappears. It does not identify which of the user's actions caused each transition because their timestamps were not captured alongside every event, and the current closed-case snapshot cannot test wake behavior. Sanitized counts and timestamps are in [`TRACE-AUDIO-ENDPOINT-STATE65-20261217.json`](TRACE-AUDIO-ENDPOINT-STATE65-20261217.json). Microsoft documents state 4 as NOTPRESENT and state 8 as UNPLUGGED; these describe endpoint visibility/path state, not a physical sound measurement.

The highest churn burst is particularly informative but still not causal proof: at 01:59:47 the Bluetooth profile PnP node was configured/started under OpenA2DP 1.6.0.21; at 01:59:48 the OpenA2DP render node was configured/started under 1.6.0.21. Fourteen Audio Event 65 records for OPPO/OpenA2DP/unknown endpoints occurred across those same two seconds, switching among states 4 and 8. This strongly links endpoint churn to a Bluetooth profile/render PnP transition. The logs do not reveal what initiated that PnP transition, so correlate it with an explicitly timestamped case ejection, Settings Connect/Disconnect, or playback event before changing the jack reporting or endpoint lifecycle code.

## Source audit of the correlated PnP path

The code has distinct lifecycle boundaries that fit the log ordering. A BTHENUM transport interface arrival calls `DeviceManager::add()` and creates or restarts a `Session`; interface removal stops and removes that session (`service/src/main.cpp`). `Oa2dpEvtPrepareHardware` queries the Bluetooth profile interface and creates the static `OA2DP\\Render` audio child; `Oa2dpEvtReleaseHardware` stops accepting work, closes L2CAP channels, and posts `DeviceGone` (`driver/oa2dp/driver.c`). When the child starts, `StartDevice` installs its Wave and Topology filters; when stopped, `StopDevice` disables its control interface and removes both filters (`driver/oa2dpaudio/adapter.cpp`). The topology jack's `IsConnected` comes from service-maintained `ProfileConnected`, initialized false on a new render-child start and changed with a pin-capability notification when the service updates it (`driver/oa2dpaudio/mintopo.cpp`).

Thus PnP restart/re-pair can recreate the session, filters and Core Audio endpoint while manual Settings Connect depends on a persistent endpoint/KS path and a live service session. The timestamped PnP/Audio burst matches this lifecycle sequence but cannot establish what initiated it. `DEVPKEY_Device_PresenceNotForDevice=True` was introduced in commit `ac87168` (1.6.0.15) with the stated purpose of keeping a stable KS reconnect target without treating the local render PDO as remote headset presence. That property remains a plausible interaction point, but its effect on Server 2022 endpoint lifecycle is not documented or isolated; it should not be toggled or removed without a controlled before/after test. Next owner-present capture should mark one case ejection and, separately, one Settings Connect while awake; correlate the exact Bluetooth profile interface arrival/removal, render child start/stop, service session log, Event 65 state, and audible result.
