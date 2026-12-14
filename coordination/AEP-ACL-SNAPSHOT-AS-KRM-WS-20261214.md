# AS-KRM-WS AEP/ACL read-only snapshot — 2026-12-14

## Result
A paired-device AEP read and an independent Bluetooth API read completed in separate watchdog-bounded processes within the same ~70 ms window on AS-KRM-WS. No full Bluetooth address was emitted or stored in the result.

- AEP at 2026-12-14T19:28:05.0033028Z: OPPO Enco Buds2, IsConnected=false, IsPaired=true, IsPresent=true.
- BluetoothGetDeviceInfo at 2026-12-14T19:28:04.9633247Z: API result 0, fConnected=false, remembered=true, authenticated=true.
- Both calls exited successfully in under 0.3 seconds; each had an 8-second parent process timeout. No driver, service, adapter, pairing, or Settings state was changed.

## Interpretation
The live AEP connection property and Bluetooth ACL flag agree: at this sample there was no active Bluetooth connection. The paired device remains enumerated (IsPaired=true, IsPresent=true); that does not mean it has a live radio connection. This rules out the specific hypothesis that AEP IsConnected was true while fConnected was false.

The owner’s latest Settings screenshot still showed “Не удалось отключиться” and the Disconnect button. Together with both underlying connection values being false, the evidence supports a stale Settings card/view-model after the failed Disconnect operation. It does not prove whether the link was already down before the click, nor capture the exact failure HRESULT or when Settings should refresh. Therefore it explains the current mismatch, but not the original failure boundary.

## Tooling and artifacts
No additional package was installed: the existing .NET Framework C# compiler and Windows SDK WinMD references were sufficient for the typed WinRT harness. The initial C++/WinRT build route was abandoned because the host had no vcruntime.h; the C# route succeeded without changing system state.

- Source: C:\A2DP-Research\_aep-cxx-readonly-20261214\AepAclSnapshot.cs
- Executable: C:\A2DP-Research\_aep-cxx-readonly-20261214\AepAclSnapshot.exe
- Results: C:\A2DP-Research\_aep-cxx-readonly-20261214\snapshot-results-v3.jsonl
- Executable SHA-256: 290919DBBFD11BFB0CB9E6AA53F5DFF426F3A3110C9AA757A809343695DC0BA7
- Parent-side hard timeout: 8 seconds per read; AEP itself also used a 6-second async wait.
- Code path is read-only: enumerate paired Bluetooth AEP by selector and read AEP properties; independently enumerate remembered/connected Bluetooth records by the OPPO name and call BluetoothGetDeviceInfo. There are no connect, disconnect, install, service-control, or settings APIs in the harness.

Microsoft documents AEP paired/present/connected state as distinct properties and describes cached paired endpoints: [Device information properties](https://learn.microsoft.com/en-us/windows/apps/develop/devices-sensors/device-information-properties).

## Next engineering boundary
Do not change OpenA2DP state reporting based on this sample: its driver did not supply either of these two values in the harness, and the sample does not identify a driver-originated cause. The next useful diagnosis requires correlating the exact Disconnect operation and Settings refresh path with the API result at the moment of the click, or a clean paired-device reconnect followed by the same two reads. The previously failed collector is not suitable for that correlation.
