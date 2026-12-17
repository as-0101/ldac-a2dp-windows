# AudioEndpointBuilder state discriminator for OPPO

Date: 2026-12-17

Scope: static source/documentation comparison against the existing read-only
WIN2022-CODEX snapshots. No VM, audio endpoint, Bluetooth, pairing, driver,
service, or physical-host state was changed.

## Existing observed state

The latest closed-case VM snapshots recorded the OpenA2DP render MEDIA devnode
and Wave/Topology `KSCATEGORY_AUDIO` interfaces present/enabled, while the
OPPO `SWD\\MMDEVAPI` AudioEndpoint node was `Present=false` and Core Audio had
no present render endpoint. The audio child had
`DEVPKEY_Device_PresenceNotForDevice=True`. These are correlations; none alone
identifies why AudioEndpointBuilder did not expose a live endpoint.

## Microsoft endpoint-builder contract

Microsoft documents that AudioEndpointBuilder watches for
`KSCATEGORY_AUDIO` interface arrivals/removals, examines the topology, and
creates endpoints for unconnected bridge pins. It activates an endpoint when
an audio path exists. If a path exists and jack detection reports the jack
unplugged, the endpoint state is **Unplugged**. **Not present** means the path
was not found and jack detection is not supported by that endpoint.

Source cross-check in the current 1.6.x candidate:

- `driver/oa2dpaudio/toptable.h:40-79` declares the topology input/output
  bridge pins; the output bridge is categorized as `KSNODETYPE_HEADPHONES`.
- `driver/oa2dpaudio/toptable.h:82-105` describes a direct filter-node
  topology connection and advertises `KSEVENT_PINCAPS_JACKINFOCHANGE`.
- `driver/oa2dpaudio/mintopo.cpp:73-93` changes the shared connected state and
  generates JackInfoChange only when that state changes.
- `driver/oa2dpaudio/mintopo.cpp:213-256` returns Jack Description with
  `IsConnected` from that state and Jack Description2 with
  `JACKDESC2_PRESENCE_DETECT_CAPABILITY`.
- `driver/oa2dpaudio/adapter.cpp:476-490` initializes the new audio child as
  disconnected.

The topology-table comment saying “no jack” means there is no physical jack
socket. It does not mean jack-presence reporting is absent: this driver exposes
a logical jack for the Windows audio endpoint and maps its connected state to
the A2DP signalling link (`driver/oa2dpaudio/mintopo.cpp:73-93`). That logical
state is not a sensor for whether the earbuds are in the closed case. In
particular, the source alone does not establish that the headset's case/sleep
transition will be reflected in Windows until the Bluetooth signalling link
actually changes.

Thus, **if** AudioEndpointBuilder is seeing this topology instance and its
bridge-to-host path, the source advertises jack detection and should let the
endpoint remain represented as Unplugged while the profile is disconnected.
That is a useful discriminator, not proof that this Windows Server build
honors the property identically or that the runtime topology graph is valid.

## What the NotPresent result narrows

The absent Core Audio endpoint is not explained just by `IsConnected=false`:
the implemented jack-detection contract represents that as an unplugged jack
when the audio path exists. The remaining candidate boundaries are:

1. AudioEndpointBuilder cannot form a usable graph path for the live Wave and
   Topology filters, or the relevant pin/connection descriptors differ from
   the intended topology at runtime.
2. The audio-filter interfaces/PDO are being removed or recreated while the
   endpoint is enumerated, so no persistent MMDevice endpoint remains.
3. The unsupported-by-public-documentation
   `DEVPKEY_Device_PresenceNotForDevice=True` hint changes endpoint visibility
   or presence behavior.

The current snapshots show the audio PDO and interfaces present at snapshot
time, which weighs against a simple sustained PnP absence, but does not rule
out short interface churn or prove the filter graph. Public Microsoft docs
found for this pass define the property key and type but not its effect on
AudioEndpointBuilder; do not infer causality from its name.

## Next evidence to collect

When the owner is available and the buds are awake, capture one transition
with synchronized timestamps for:

1. PnP arrival/removal of the render MEDIA PDO and Wave/Topology interfaces.
2. AudioEndpointBuilder/Audio Operational endpoint creation and state events.
3. The live Jack Description / Jack Description2 values on that same filter
   instance, plus JackInfoChange event ADD/REMOVE and generation.
4. Core Audio MMDevice endpoint ID/state and associated KS interface identity.
5. For a marked Settings Connect only after a valid Bluetooth-event capture,
   the one-shot property request/queue/action counters.

Interpretation: endpoint **Unplugged** with jack false shows a live topology
and supports an endpoint-targeted Connect route; endpoint **NotPresent** while
the same filter is live points first to AudioEndpointBuilder topology or
presence semantics; interface removal preceding either state points to PnP
lifetime. Only the latter two outcomes justify an isolated 1.6.x A/B of the
corresponding topology or presence behavior. No property change or install is
authorized by this static discriminator alone.

## Sources

- Microsoft, [Audio Endpoint Builder Algorithm](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/audio-endpoint-builder-algorithm)
- Microsoft, [KSJACK_DESCRIPTION2 structure](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksjack-description2)
- Project evidence, [`AUDIOENDPOINT-STATE-20261217.md`](AUDIOENDPOINT-STATE-20261217.md)
- Project evidence, [`STATIC-CONNECT-ADDRESS-MAP-2019-2022-20261217.md`](STATIC-CONNECT-ADDRESS-MAP-2019-2022-20261217.md)
