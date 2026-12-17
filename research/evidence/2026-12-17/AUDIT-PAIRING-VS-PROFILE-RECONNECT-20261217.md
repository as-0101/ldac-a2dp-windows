# Pairing path versus profile reconnect — source audit

Date: 2026-12-17. Scope: `WIN2022-CODEX`, OpenA2DP 1.6.x. No runtime Bluetooth, service, driver, pairing, or physical-host state was changed.

## What the code proves

- `driver/oa2dp/oa2dp.inf` binds OpenA2DP to the Bluetooth enumerator's A2DP Audio Sink service node (`BTHENUM` UUID `0x110B`). The installer/`oa2dpctl` selects which profile driver Windows uses for that PnP node; it is an installation and binding operation.
- `service/src/main.cpp` listens for arrival/removal of OpenA2DP's transport device interface. A session opens its audio-control interface and receives profile actions through the registered KS/BtAudio controls. Outgoing AVDTP signalling uses `BRB_L2CA_OPEN_CHANNEL` in `service/src/driver_io.cpp`.
- The exact service source used for the installed diagnostic 1.6.0.21 package (`d51283c`) has in-memory `ProfileConnectIntent`: Settings Connect arms retries; Settings Disconnect suppresses them; otherwise the loop attempts only with that intent armed or a live Bluetooth ACL. A new service/session starts with reset intent. The later 1.6.0.22 candidate adds persisted preference, but an old paired device with no preference remains `Unspecified` until it has a successfully observed Connect/ACL/profile event.
- The live 1.6.0.21 journal shows two BtAudio `BASICSUPPORT` queries only; no reconnect/disconnect property request, queue action, or consumed action was recorded. This confirms the profile handler has not seen a Connect in that service-log interval. It does not prove whether Settings failed before KS dispatch or whether another Windows route rejected the request.

## Interpretation and limit

The user's distinction is technically meaningful: adding/pairing makes Windows discover and bind the remote A2DP service node; reconnecting an already-paired device must cause a profile/ACL connection. The pairing/install sequence should not be copied into the kernel driver as a substitute for the profile connection request. Microsoft documents `BluetoothSetServiceState` as enabling/disabling a service by installing/removing its device driver, and lists no supported server platform; it is not a documented A2DP reconnect API: https://learn.microsoft.com/en-us/windows/win32/api/bluetoothapis/nf-bluetoothapis-bluetoothsetservicestate.

The previous PnP event 1010 shows Bluetooth bus child removal/arrival and OpenA2DP session recreation, but does not establish that pairing caused the event. No synchronized, identity-safe capture of the full successful pairing sequence exists yet. Therefore no pairing-related driver patch is justified from this audit.

## Next evidence gate

With the earbuds awake, first capture a positive BTHPORT/Policy event from case removal without pressing Connect. If the device/ACL comes up, start a synchronized marked Settings Connect capture and compare Policy/HCI, ACL, PnP/session, BtAudio request/queue/action, L2CAP result, endpoint, and audible output. Keep the current installed 1.6.0.21 set until that boundary is measured; do not seed 1.6.0.22 preference by hand. Physical `AS-KRM-WS` remains out of scope.
