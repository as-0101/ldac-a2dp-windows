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

`Microsoft-Windows-Audio/Operational`, Event 65, records show the OpenA2DP endpoint transitioning to state `8` and then state `4` during earlier disconnect windows. Microsoft defines these as `DEVICE_STATE_UNPLUGGED` and `DEVICE_STATE_NOTPRESENT`; state 4 means the endpoint's audio adapter is treated as absent or disabled by Core Audio. That event history is consistent with the current retained-but-not-present MMDevice record.

The key discrepancy is that the KS audio filter interfaces and their parent OpenA2DP MEDIA devnode are still present/enabled while Core Audio has no present endpoint. This gives a concrete boundary to investigate: AudioEndpointBuilder/MMDevice endpoint lifetime versus Bluetooth profile and OpenA2DP filter lifetime. It does not yet prove which component caused the endpoint to become not-present.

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

## Source history of the render-child presence hint — 2026-12-17

`git log -S PresenceNotForDevice` shows that the flag was introduced in 1.6.0.15 by commit `ac87168efb983af35ae534b8111990644cecaf21` (2026-12-14), with commit subject `1.6.0.15: keep render control available without counting PDO as headset presence`. The new `Oa2dpPrepareRender` callback assigns `DEVPKEY_Device_PresenceNotForDevice=TRUE` on every PDO hardware prepare. Its source comment says the goal is a stable KS target even without ACL while not treating the local PDO as proof the remote headset is physically reachable.

That history makes the hint a plausible variable in the current mismatch: the OpenA2DP media PDO and KS interfaces remain present, yet Core Audio enumerates no present render endpoint and Settings Connect failures have not reached the service counter. It does **not** establish that this property causes the endpoint to be absent; the public Microsoft documentation and SDK declarations located so far expose property assignment/key/type but do not document this property's effect on AudioEndpointBuilder.

Do not remove or invert the property based only on correlation. After a positive Bluetooth payload is obtained, the discriminating A/B should compare endpoint presence and the Settings one-shot reconnect/property counter with the same pairing and known awake peer, changing only this property in an isolated 1.6.x VM build. Preserve the current rollback package and leave AS-KRM-WS untouched.

## Event 65 counts and PnP lifecycle correlation — 2026-12-17

A sanitized, read-only extraction of `Microsoft-Windows-Audio/Operational` Event 65 contains 51 endpoint-state records from 2026-12-16 23:21:55 through 2026-12-17 01:02:37 guest local time (+02): 5 Active, 24 NotPresent, 22 Unplugged. Names appear as OPPO Enco Buds2 (37), OpenA2DP Bluetooth Headphones (10), and unknown (4). The largest aligned burst is 14 Event 65 records across 00:59:47–00:59:48 +02, while Kernel-PnP logged Bluetooth-profile events 400/411 at 00:59:47 and OpenA2DP render events 400/410 at 00:59:48. The endpoint records switched among NotPresent and Unplugged in this interval.

Source mapping shows how this can occur: BTHENUM interface removal stops/removes the service session; arrival creates/restarts it. The transport child's hardware prepare creates the render child; release closes L2CAP and posts DeviceGone. Starting/stopping the render child installs/removes the Wave and Topology filters. The topology jack starts disconnected on a new child and follows service `ProfileConnected` updates. This maps the observed PnP/Audio event ordering to concrete lifecycle boundaries, but the event window has no synchronized owner-action marker, so neither causal direction nor the initiating action is established.

This older event history helps target the next analysis toward endpoint and filter lifecycle, but it does not bypass the live-test gate: obtain a verified BTHPORT/Policy payload on one real wake transition before requesting a new Settings Connect. Do not send direct KS RECONNECT while the buds are asleep in the case.

Sanitized event summary: [`TRACE-AUDIO-ENDPOINT-STATE65-20261217.json`](TRACE-AUDIO-ENDPOINT-STATE65-20261217.json). The UTC offsets in the JSON are normalized to the guest's reported +02 clock.
