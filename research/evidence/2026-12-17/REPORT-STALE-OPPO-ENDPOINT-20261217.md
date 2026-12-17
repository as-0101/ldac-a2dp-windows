# Stale OPPO PnP endpoint versus live Core Audio endpoint — 2026-12-17

Read-only 10-second snapshot in `WIN2022-CODEX`, after the owner reported both earbuds stored in their closed case. The earlier PnP-only query counted one matching `AudioEndpoint` devnode; checking `DEVPKEY_Device_IsPresent` showed that node is stale (`Status=Unknown`, `IsPresent=false`). A fresh paired sample through the Core Audio enumerator confirmed no live OpenA2DP render endpoint.

- Window: 2026-12-17 14:40:54.699–14:41:04.978 +03:00.
- Samples: 7; Bluetooth API succeeded throughout; ACL connected 0/7.
- OpenA2DP service: Running.
- `oa2dpctl`: `connecting`, 0 Hz, 0 channels, 0 bits, 0 kbit/s.
- Core Audio render endpoint: Absent.
- Matching PnP instance: stale, `Status=Unknown`, `IsPresent=false`.
- Address and raw service log text excluded.

Correction: a PnP enumeration count is not the count of usable Core Audio endpoints. This snapshot proves an old PnP record remains, but does not prove Settings routes audio to it or that it caused Connect failure. No Bluetooth, service, driver, pairing, or physical-host state changed.
