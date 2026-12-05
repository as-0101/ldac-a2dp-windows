# BC1 service PnP lifecycle validation

Manual isolated-VM test plan for the service's device-handle notification
change. Do not claim a pass until every applicable row has a log or device
state capture. Keep the existing driver package and pairing baseline; do not
repeat pairing/reset loops as a substitute for a Settings test.

| Case | Action | Required evidence |
|---|---|---|
| Query-remove accepted | With service active and endpoint idle, use Windows Settings to disconnect OPPO | PnP query-remove log; service closes transport/audio handles before Settings succeeds; no stale endpoint handle |
| Query-remove cancelled | Initiate Settings removal while a separate authorized open handle vetoes it | `DEVICEQUERYREMOVEFAILED`; service reopens I/O and remains healthy |
| Complete unpair | Use Settings > Bluetooth > OPPO > Remove device | Settings completes; interface/device removal observed; service retains no device handles |
| Re-pair | Pair OPPO again from Settings | Interface arrival creates/restarts one session; no duplicate worker or stale endpoint |
| Physical adapter removal | Remove the passed-through adapter while service is active | Removal-pending/complete or interface-removal log; all I/O is cancelled and handles close |
| Adapter return | Reattach adapter without rebooting the guest | Interface arrival opens a fresh session and endpoint |
| Audio | Play a local test tone after reconnect | Windows endpoint is present and owner confirms sound in OPPO |

The callback waits for the session owner to drain I/O because the query-remove
response must be returned only after blocking handles are closed. Measure
callback completion and retain PnP, SetupAPI, and service logs. Build the
service before running this test.
