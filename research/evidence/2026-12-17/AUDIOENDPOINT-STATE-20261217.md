# Audio endpoint state while OPPO is in the case — 2026-12-17

## Scope

Read-only inspection of `WIN2022-CODEX` while the owner reported the earbuds were in the closed case. No Bluetooth action, pairing, playback, service operation, driver operation, or physical-host access was performed.

## Live observations

- `AudioEndpointBuilder`, `Audiosrv`, and `oa2dpsvc` were all running.
- The present OpenA2DP render MEDIA devnode was `Status=OK`, `ProblemCode=0`, and bound to `oa2dpaudio`.
- The OpenA2DP Wave and Topology interfaces under `KSCATEGORY_AUDIO` were both enabled.
- No `AudioEndpoint` devnode was present. A retained `Наушники (OPPO Enco Buds2)` `SWD\\MMDEVAPI` record existed only as `Present=False`, `Status=Unknown`.
- The same read found `DEVPKEY_Device_PresenceNotForDevice=True` on the OpenA2DP audio child. This value is being recorded as a correlation, not asserted as the cause.

## Historical endpoint transitions

`Microsoft-Windows-Audio/Operational`, Event 65, records show the OpenA2DP endpoint transitioning to state `8` and then state `4` during earlier disconnect windows. Microsoft defines these as `DEVICE_STATE_UNPLUGGED` and `DEVICE_STATE_NOTPRESENT`. The Audio Endpoint Builder algorithm distinguishes them: Unplugged means it can trace a path from the endpoint bridge to a PCM host pin, while NotPresent means that path was not found (when jack detection is unsupported for that endpoint). This transition is consistent with the current retained-but-not-present MMDevice record.

The key discrepancy is that the KS audio filter interfaces and their parent OpenA2DP MEDIA devnode are still present/enabled now, while Core Audio has no present endpoint. Earlier logs show real device churn as well: on 2026-12-16 at 22:11:17 the Kernel-PnP/Configuration log recorded removal of the OpenA2DP render devnode; at 22:11:27 it recorded configuration/start of that devnode. Audio Operational Event 65 around this cycle records the endpoint as Unplugged and then NotPresent. This is more specific than a Bluetooth status-label change: the OpenA2DP audio function was removed and recreated, and the audio endpoint path ceased to be exposed. The exact initiating action at that timestamp was not synchronized, so causality is not assigned to case closure or Settings Disconnect.

Source review explains how the churn can affect the endpoint: `Oa2dpEvtPrepareHardware` creates the render audio child under the enumerated A2DP transport node; `Oa2dpEvtReleaseHardware` stops channels and posts DeviceGone, and PnP tears down the child when its parent profile node is removed. The current `PresenceNotForDevice` property keeps a child from claiming physical-device presence; it does not make that child independent of the BTHENUM profile node's PnP lifetime. The reconnect KS target is therefore stable across a Bluetooth ACL drop only while Windows keeps that profile devnode enumerated.

The next source/runtime check should follow the registered wave-to-topology physical connection and its lifetime across transport/PnP churn. It does not yet prove which component caused the endpoint path to disappear.

## Why this matters to Settings Connect

The public `bluetooth-audio-switch` implementation selects Core Audio endpoints in Active or Unplugged states and sends the one-shot reconnect property to the endpoint's connected KS filter. A retained endpoint in NotPresent state is excluded by that implementation, so it cannot provide a target through that route. This is a useful independent comparison, not proof that the current Windows Server Settings build uses exactly the same route. Microsoft's one-shot reconnect contract is filter-targeted and `STATUS_SUCCESS` only confirms an attempt, not a successful Bluetooth connection.

Thus endpoint disappearance is a strong candidate explanation for why a Settings Connect click may fail to reach the OpenA2DP property handler after disconnect. The direct KS reconnect test bypasses that endpoint lookup and is not equivalent to clicking Settings.

## Next discriminating test

When the owner is available and the earbuds can be awakened, take a short synchronized trace across one ordinary Settings Connect: endpoint state and AudioEndpointBuilder events, enabled KS interfaces, BtAudio property/action counters, Bluetooth ACL, and OpenA2DP signalling result. First record the endpoint as present/active after a successful pair; then capture the transition caused by the single Disconnect and subsequent Connect without deleting/re-pairing or toggling the radio. This will tell whether the endpoint vanishes before Connect and whether the Settings click causes any KS action. Do not alter `PresenceNotForDevice` or install a candidate until that comparison is captured.

## Sources

- Microsoft, [Audio Endpoint Builder Algorithm](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/audio-endpoint-builder-algorithm)
- Microsoft, [DEVICE_STATE_XXX constants](https://learn.microsoft.com/en-us/windows/win32/coreaudio/device-state-xxx-constants)
- Microsoft, [KSPROPERTY_ONESHOT_RECONNECT](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-reconnect)
- Independent route comparison: [bluetooth-audio-switch `BluetoothAudioService.cs`](https://github.com/chrispoulter/bluetooth-audio-switch/blob/main/src/BluetoothAudioSwitch/Bluetooth/BluetoothAudioService.cs)
