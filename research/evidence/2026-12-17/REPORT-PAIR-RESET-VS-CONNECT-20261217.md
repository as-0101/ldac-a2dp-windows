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
