# 1.6.0.10 — native Settings Disconnect failure and KS route probes

Date: 2026-12-07 (Europe/Kyiv)

## Owner action

The owner pressed the native Windows Settings **Disconnect** button once for the existing OPPO Enco Buds2 pairing. Settings showed **“Не удалось отключиться.”** No device removal, re-pair, service restart, reboot, or direct connect/disconnect test command was issued by this diagnostic pass.

## Read-only WIN2022-CODEX observations

- Guest: Windows Server 2022, build 20348. The test guest was reached through the already-authorized owner-profile DPAPI/WinRM route; no credential material was displayed.
- Installed versions: OpenA2DP audio endpoint `1.6.0.10` (`oem18.inf`); Bluetooth transport `1.6.0.3` (`oem16.inf`). Both OpenA2DP PnP nodes and the OPPO Bluetooth node reported `Status=OK`; `oa2dpsvc`, `oa2dpaudio`, `AudioSrv`, and `AudioEndpointBuilder` were Running.
- The paired OPPO node, the BTHENUM A2DP service node, and `OA2DP\RENDER\…` share the same PnP ContainerId. Container grouping is therefore not the observed mismatch.
- Bluetooth API enumeration after the failed UI operation reported OPPO `Remembered=True`, `Authenticated=True`, `Connected=False`. There is no pre-click radio API sample, so this cannot establish whether the click disconnected the radio, whether the radio was already down, or why Settings returned an error.
- The render MMDevice endpoint currently has `DeviceState=8` (`DEVICE_STATE_UNPLUGGED`). Its property store lacks `{233164C8-1B2C-4C7D-BC68-B671687A2567},1` (`PKEY_Device_InterfaceKey`), so the native direct resolver cannot obtain its normal first lookup key from this endpoint. The endpoint property store also lacks `{13E004D6-B066-43BD-913B-A415CD13DA87},3` (`DEVPKEY_KsAudio_Controller_DeviceInterface_Path`); because the first lookup key is absent, this pass did not resolve the target device and did not establish whether that property is present on the object the resolver would query. Wave and Topology interfaces are nevertheless published by PnP under the render endpoint.
- Read-only `IOCTL_KS_PROPERTY` BASIC_SUPPORT probes were sent to the published Wave and Topology KS interfaces for both `KSPROPERTY_ONESHOT_RECONNECT` (ID 0) and `KSPROPERTY_ONESHOT_DISCONNECT` (ID 1). All four returned Win32 success, 40 output bytes, and access flags `0x201` (`GET | BASICSUPPORT`). This proves both filter interfaces expose the properties; it does not prove the Settings click reached a handler or that the service executed an action.
- The service log shows the current OPPO session and “audio control interface ready for Bluetooth profile actions.” It contains no consumed Disconnect action after that session start. The service only logs after taking an action, so log silence does not distinguish a missing Settings route, KS dispatch/admission failure, or an action that was never consumed.

## Diagnosis boundary

The click was not successful by the Windows Settings UI criterion. Current radio and endpoint state is disconnected/unplugged, but absent a pre-click `Connected`/endpoint-state sample the actual effect of the click is not established. The normal direct KS resolver path is unavailable from the endpoint property store. The topology fallback remains a plausible path because the topology filter is registered and answers BASIC_SUPPORT, but its `IKsControl` call path was not probed. The error could also be produced by the separate Windows Bluetooth radio-disconnect phase even if the KS request was accepted.

No source change or package install is justified by these observations alone. Next diagnostic gate: capture paired radio state immediately before and after one native Settings action, instrument/trace the actual `IKsControl` or direct KS dispatch and the service action-consumption/result, then record the Bluetooth API result and endpoint-state transition. The next owner-driven step is a single native Settings **Connect** attempt on the same pairing, with no removal or re-pairing; read back the UI label, Bluetooth `Connected` flag, endpoint state, and service log before starting the next cycle.

## References

- Owner’s static Windows Settings analysis: `coordination/settings-button-native-analysis-20261206.md` on `coordination/server2019`.
- Microsoft documents `KSPROPSETID_BtAudio` and states that the one-shot Disconnect property is filter-level GET with a null value; success means an attempt was made, not necessarily that Bluetooth disconnected: https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-disconnect
- WDK `ksmedia.h` documents `DEVPKEY_KsAudio_Controller_DeviceInterface_Path` as a symbolic link to a separately published controller interface for extended endpoint information. It is not the BtAudio action interface.

## Result

**Not passed:** native Disconnect displayed an error. No repeated button cycle or sound recovery is claimed. This report is an evidence checkpoint, not a release or a fix.

