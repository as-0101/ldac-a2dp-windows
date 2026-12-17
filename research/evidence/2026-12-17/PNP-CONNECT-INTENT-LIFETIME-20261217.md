# Connect intent across PnP recreation — source audit (2026-12-17)

## Scope

Static audit of the current OpenA2DP service source after the WIN2022-CODEX
restart. No driver, service, radio, pairing, or playback action was performed
for this audit. This checks whether the service deliberately loses its
Connect/Disconnect preference when Windows removes and recreates the transport
interface; it does not prove that the settings request reaches the service.

## Source path

1. `service/src/session.cpp:110-122` — `Session::start()` joins an exited
   worker, resets volatile fields, and starts a new `main_loop()`.
2. `service/src/session.cpp:159-201` — `reset_runtime_state()` does clear the
   in-memory `connect_intent_`. That reset alone is not the full persistence
   behavior.
3. `service/src/session.cpp:235-258` — the per-handle PnP callback stops the
   session on query-remove/removal; on a canceled query-remove it restarts the
   same object.
4. `service/src/main.cpp:34-47,66-92` — `DeviceManager` subscribes to transport
   interface arrival/removal and starts a session for an arrival. A same-path
   arrival reuses/restarts the existing session; otherwise it creates one.
5. `service/src/session.cpp:908-916` — each `main_loop()` obtains the remembered
   Bluetooth address, loads the persisted `ConnectionPreference`, clears it
   only when Bluetooth confirms the device is no longer remembered, then calls
   `connect_intent_.restore(preference)`.
6. `service/src/session.cpp:1014-1026` — a received KS Disconnect stores
   `UserDisconnected`; a received KS Reconnect stores `AutoReconnect` and
   schedules an immediate attempt.
7. `service/src/settings_store.cpp:88-113` — the preference is stored as a
   per-device DWORD under the service's HKLM device key. Missing means
   `Unspecified`; malformed/unreadable values fail closed as
   `UserDisconnected`.
8. `service/src/reconnect_policy.h:29-88` — restored `UserDisconnected`
   blocks retries; restored `AutoReconnect` arms retries; `Unspecified` leaves
   a paired-but-never-connected device idle. Retries poll every five seconds
   in `session.cpp:1045-1057`.

## Finding

The current source is designed to preserve the user's last explicit profile
preference across both service restart and transport PnP recreation. The
volatile reset does not, by itself, explain a failed reconnect. A successful
Settings Connect must first be received as `Oa2dpBtActionReconnect`, and the
service must successfully persist `AutoReconnect`; a later session reloads
that preference. Likewise, a received Disconnect persists `UserDisconnected`
so a case wake or ACL alone will not reconnect until an explicit Connect is
received.

### Installed runtime differs from this source

A fresh read-only guest check at 2026-12-17 19:25 +03 found the running service
image SHA-256 `1CA1BB6B307CF231F3628D693EB13F3E221B4C1C01C0A09ACCFFFE5DF34B0BD1`,
which matches the checked-in 1.6.0.21 diagnostic manifest, not the uninstalled
1.6.0.22 persistence candidate. The guest's per-device preference registry
root currently has zero subkeys and therefore no saved `AutoReconnect` or
`UserDisconnected` preference. Thus the source-audit finding above describes
the branch/candidate source, not the currently installed 1.6.0.21 service.
The installed service clears its volatile intent on a new session and has no
persisted preference to restore. This is a credible contributor to loss of
case-to-ear reconnect intent across transport PnP recreation, but it does not
explain a Settings Connect that fails before producing a KS action, nor has it
yet been proven as the root cause of the user's exact failure.

The existing 1.6.0.22 service candidate hash is
`D0EC5376797A04AA4ADC5B59E577258AF6CFC51E24292B4290BFD8E7D5336A06` and its
unit test `tests/reconnect_intent.cpp` passed in the recorded candidate
validation. It is uninstalled. Its migration behavior is intentionally idle
for a paired device with no preference; do not seed `AutoReconnect` manually.
The normal Settings Connect or a successful ACL/profile connection must reach
the service and persist the preference before an install can test its
case-to-ear recovery behavior.

The prior captured Settings click had no observed BtAudio property/action
counter delta, and its ETW recorder did not produce a validated Bluetooth
payload. Therefore the runtime persistence value and the Settings→KS request
delivery remain unproven. Do not change reconnect policy on the basis of this
source audit. The decisive runtime evidence is the service log sequence for
`BtAudio action received`, `connection preference saved`, followed by the next
session's loaded intent and Bluetooth ACL result.

## Current VM snapshot

Read-only WinRM snapshot at 2026-12-17 18:14 +02:

- Last boot: 2026-12-17 16:57:05 +02; no further reboot since the recorded
  `0xD1` recovery.
- OpenA2DP render driver: 1.6.0.23 (`oem14.inf`).
- OpenA2DP Bluetooth transport: 1.6.0.21 (`oem2.inf`).
- `oa2dpsvc` is Running, but its image matches the older 1.6.0.21 diagnostic
  package; the 1.6.0.22 preference-persistence candidate is not installed.
- The per-device preference key root has zero subkeys; there is no persisted
  connection preference to restore after PnP/session recreation.
- Retained endpoint `Наушники (OPPO Enco Buds2)`: `Present=False`,
  `Status=Unknown`.
- No `DotOPPO` or `DotCase` ETW session active.

No private address, endpoint GUID, credential, or registry data value is
included. This snapshot does not prove the value currently stored for
`ConnectionPreference`.

## Trace-channel readiness check — 2026-12-17 18:18 +02

Read-only provider/log inspection found:

- The bounded recorder's first provider GUID resolves on the guest to
  `Microsoft-Windows-BTH-BTHPORT`; its registered keywords include the HCI and
  HCI/HCIRAW paths. The second GUID resolves to
  `Microsoft-Windows-Bluetooth-Policy`.
- The built-in `Microsoft-Windows-Bluetooth-Policy/Operational` channel exists
  but is disabled. The `Microsoft-Windows-BTH-BTHPORT/HCI` channel also exists
  but is disabled. The separate HCIRAW *channel* is absent; HCIRAW remains a
  keyword on the BTHPORT provider, so it is not itself evidence that the ETW
  provider is missing.
- Since this boot, the available event-log query returned two
  Kernel-PnP/Configuration records and 12 Audio/Operational event 65 records;
  no Bluetooth event-log channel supplied a positive control.
- No target ETW session is active. The previous BTHPORT trace decoded only
  session-header records, so it remains an unvalidated capture for payload
  purposes. Provider registration and correct GUID selection are confirmed;
  successful event delivery is not.

This establishes that existing logs cannot provide the required known-good
Bluetooth event without a real Bluetooth transition. Enabling a channel or
starting another trace without that transition would not validate payload
capture and was not done.

## Audio endpoint transition detail — 2026-12-17 guest time (+03)

The 12 Audio/Operational event 65 records occurred from 18:38:24.744 to
18:38:25.019, immediately around Kernel-PnP Configuration events 400
(`oa2dp` render child configured at 18:38:24.705, version 1.6.0.23) and 410
(started at 18:38:24.774). Reading only the named `DeviceName` and numeric
`NewState` fields (dropping endpoint IDs) gives ten state 4 notifications and
two state 8 notifications. For the OpenA2DP endpoint specifically, the order
was:

```text
18:38:24.744  state 4
18:38:24.753  state 4
18:38:24.817  state 4
18:38:24.928  state 8
18:38:24.938  state 4
18:38:24.945  state 4
18:38:24.972  state 4
18:38:25.019  state 8
```

The four other/unknown device-name notifications were all state 4. Microsoft
defines endpoint state 4 as `DEVICE_STATE_NOTPRESENT` and 8 as
`DEVICE_STATE_UNPLUGGED`; these are endpoint-builder state notifications, not
proof of Bluetooth ACL state or audible output. No `DEVICE_STATE_ACTIVE`
notification was found in this boot's Audio/Operational event 65 set. The
later read-only snapshot still found the retained OPPO endpoint absent.
[Microsoft's DEVICE_STATE_XXX definitions](https://learn.microsoft.com/en-us/windows/win32/coreaudio/device-state-xxx-constants)
describe 4 as the connecting adapter being removed/disabled and 8 as the
endpoint being unplugged while its adapter is present. The MEDIA child was
configured and started during this interval, so this is a short endpoint
enumeration/liveness sequence correlated with PnP, not enough evidence to
attribute the cause to `PresenceNotForDevice`, jack reporting, Bluetooth, or
the audio service. Preserve it as a separate endpoint lifecycle issue.

## Next discriminator

When a live test is authorized and the earbuds are awake, capture one Settings
Connect with the synchronized sampler and a Bluetooth ETW provider that has
first demonstrated a real payload record. Correlate: property counter/action,
preference-save result, Bluetooth `fConnected`, session reopen, endpoint
presence, and audible output. A zero-payload ETW capture is inconclusive. If
the service receives and persists Reconnect but ACL remains down, investigate
the Windows Bluetooth/VM transport boundary; if action/property counters stay
flat, investigate Settings/PnP/KS delivery; if ACL and signaling succeed but
the endpoint remains absent or silent, isolate the endpoint lifecycle and
audio stream path.
