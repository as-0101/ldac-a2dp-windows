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
- Retained endpoint `Наушники (OPPO Enco Buds2)`: `Present=False`,
  `Status=Unknown`.
- No `DotOPPO` or `DotCase` ETW session active.

No private address, endpoint GUID, credential, or registry data value is
included. This snapshot does not prove the value currently stored for
`ConnectionPreference`.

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
