# OPPO wake attempt and corrected Core Audio endpoint read — 2026-12-17

## Owner-confirmed wake transition

The owner confirmed one physical case cycle (both buds placed in the case, lid closed for about five seconds, then removed and worn) inside the already-active 90-second Bluetooth ETW window. No Settings Connect click was made in that window. The resulting ETL was 8 KiB and decoded to two EventID 0 session headers, zero payload records, and zero lost events; the ETW session stopped cleanly. Since the trace contains no Bluetooth payload, it cannot show whether the radio or Windows Bluetooth stack observed the case transition.

The immediate read-only guest sample after the case cycle showed `BluetoothGetDeviceInfo.fConnected=false`, pairing/authentication retained, OpenA2DP service running, and all OpenA2DP property/action counters at zero.

## Corrected render endpoint enumeration

The previous sampler reported `Absent` by matching one hard-coded endpoint GUID. That GUID was stale. The sampler now enumerates all Core Audio render endpoints and records state, friendly name, and a short SHA-256 identifier prefix without recording a device address or raw endpoint ID.

A corrected 10-second read-only guest capture ran from 20:02:54.221 to 20:03:04.361 +03 (11 samples). Every sample enumerated exactly one relevant render endpoint, `Наушники (OpenA2DP Bluetooth Headphones)`, in the native `Unplugged` state; zero samples were Active. The sanitized endpoint ID hash prefix was `136AE2201F06`. This means Windows retained the endpoint object but did not report an active audio connection. `Unplugged` must not be described as either `Active` or `Absent`.

The PnP AudioEndpoint node observed separately was stale (`Present=False`, `Status=Unknown`) and its parent chain led through OpenA2DP MEDIA and Bluetooth transport. Its ContainerId did not match the OPPO Bluetooth/transport/render nodes, and its instance ID was not asserted to equal the Core Audio endpoint ID. Do not use ContainerId alone to infer identity here.

Synthetic output checks for the corrected sampler passed in PowerShell 7 and Windows PowerShell 5.1. These verify serialization and state mapping, not a real audio stream. No driver, service, pairing, or Bluetooth configuration changed; the physical host AS-KRM-WS was not touched.

## What this proves and next step

The wake attempt did not establish automatic reconnection: the post-wake ACL state remained false and the render endpoint remained Unplugged. It does not localize the cause because the active Bluetooth ETW capture still contained no payload. The next valid reconnect test requires a verified BTHPORT or Bluetooth Policy payload event during an owner-approved real transition, with endpoint/ACL/service state sampled in the same time window. Until the capture records such a payload, no OpenA2DP behavior should be changed based on this trace.
