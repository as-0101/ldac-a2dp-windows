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

When the owner is back and the OPPO is awake/out of the case, capture one timestamped Settings Connect with Bluetooth ACL, OpenA2DP property/queue/action counters, PnP/session transitions, endpoint state, and audible outcome. If the Settings click produces no KS/action delta, issue one explicitly confirmed direct-filter RECONNECT as a separate marked action through the same currently available `TopologyOa2dp` interface. Stop after the first result that distinguishes the boundary. Do not toggle the radio or remove/re-pair during this test. Only then choose whether a 1.6.x code change is warranted.

## Source pointers

- `service/src/reconnect_policy.h`: intent state transitions and `should_attempt()` gate.
- `service/src/session.cpp`: `reset_runtime_state()`, KS action handling, ACL/reconnect polling, jack publication, and playback suspend/resume logic.
- `service/src/main.cpp`: `DeviceManager` session removal/recreation on transport-interface events.
- `driver/oa2dpaudio/adapter.cpp`: audio subdevice install on render-child start.
- `driver/oa2dpaudio/mintopo.cpp`: jack state and BtAudio one-shot property handler.
- `research/evidence/2026-12-17/AUDIOENDPOINT-STATE-20261217.md`: endpoint and direct-KS probe evidence.
- `research/evidence/2026-12-17/REPORT-PAIR-RESET-VS-CONNECT-20261217.md`: PnP bus churn, pairing-vs-Connect comparison, and limits.
