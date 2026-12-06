# 1.6.0.10 — Settings Disconnect: PnP query-remove and stale container state

Date: 2026-12-07 (Europe/Kyiv)  
Scope: native Windows Settings Disconnect result on WIN2022-CODEX. This is a diagnostic finding, not a fix or a passed cycle.

## Owner-visible result

After the owner pressed the native OPPO Enco Buds2 **Disconnect** button, Settings showed **“Не удалось отключиться”** and continued to show the **Disconnect** button. Closing/reopening the Bluetooth Settings page did not change that card. No pairing removal or re-pair was performed in this check.

## Fresh read-only guest evidence

- Guest: Windows Server 2022 build 20348, `192.168.0.180`; access used the already-authorized owner-profile DPAPI/WinRM path. No credential material was displayed.
- Current native Bluetooth API read for OPPO returned `ERROR_SUCCESS`, `Connected=False`, `Remembered=True`, `Authenticated=True`.
- The paired OPPO PnP node is present/OK. The A2DP BTHENUM profile node and `OpenA2DP Bluetooth Audio Transport` are present/OK again. `oa2dpsvc` and `oa2dpaudio` are Running. The active package versions remain endpoint `1.6.0.10` (`oem18.inf`), transport `1.6.0.3` (`oem16.inf`), service `1.6.0.8`.
- The Bluetooth device container reports `DEVPKEY_DeviceContainer_AlwaysShowDeviceAsConnected=True`. This property is a presentation override: the Settings card may continue to look connected when the native ACL flag is false. It makes the displayed label/button insufficient as a link-state measurement. This property was read only; it was not changed.
- The only render MMDevice endpoint is `OpenA2DP Bluetooth Headphones`, `DeviceState=8` (`DEVICE_STATE_UNPLUGGED`). Its property store lacks `{233164C8-1B2C-4C7D-BC68-B671687A2567},1` (`PKEY_Device_InterfaceKey`) and `{13E004D6-B066-43BD-913B-A415CD13DA87},3` (`DEVPKEY_KsAudio_Controller_DeviceInterface_Path`). The normal Settings direct resolver therefore has no endpoint-provided first lookup value on this endpoint. The second key was not established on the distinct object that the resolver would look up.
- Service log contains PnP `query-remove` and session drain for the OPPO A2DP BTHENUM interface at `00:34:07` and `00:58:42`; each was followed by interface removal. At `00:35:20` and `01:00:33`, the service started, observed the profile interface again, created a new session, and logged its audio-control interface ready. These timestamps overlap the owner's native Disconnect attempts, but the exact click timestamps were not captured; causality is not proven. The current ACL flag is false, and the new session is not evidence that the radio reconnected.
- No `Windows KS requested Bluetooth audio disconnect` message appears in the captured service-log tail. Because this message is emitted only after the service consumes the one-shot action, its absence cannot tell whether Settings never issued KS, the KS handler rejected/missed it, or the service missed the queued action.

## Diagnosis boundary

Two independently important issues are now evidenced:

1. **The visible state is pinned.** The Bluetooth container's `AlwaysShowDeviceAsConnected=True` coexists with native `Connected=False` and Settings' unchanged Disconnect/error card. The UI cannot currently serve as proof that the radio is connected. Do not clear this property or write a fake state; identify which supported Bluetooth/container layer owns it.
2. **The KS route remains unlocalized.** BASIC_SUPPORT succeeded on both Wave and Topology for one-shot reconnect/disconnect, but no runtime counter identifies which filter Settings called. The endpoint's direct resolver key is absent, and the log cannot distinguish a missing route from a lost command.

The PnP query-remove/session teardown sequence is consistent with a Bluetooth profile node being removed and later reappearing around the UI attempts. Since no pre-click ACL sample exists, it is not proof that the click caused a successful disconnect. The subsequent API sample only proves the current state is disconnected. The re-created session resets session-local manual intent; it has not been shown to re-open AVDTP while ACL remains down, but the intent lifetime must be tested across this lifecycle.

## Next engineering gate

Make a matched, test-signed diagnostic revision from the exact 1.6.0.10 source/build baseline with read-only counters for WaveRT and Topology BtAudio property dispatch, queue admission/status, action TAKE, and session decision. Add timestamps around profile query-remove, interface re-arrival, service/session creation, and explicit-intent persistence. Then perform one native Settings action only after recording the pre-action native Bluetooth `Connected` flag and endpoint state. Capture the post-action flag, endpoint notification/state, exact KS counter deltas, PnP events and Settings label. Do not modify the container property, remove/re-pair the device, or claim the button passed until the actual `Disconnect → Connect → Disconnect → Connect` UI cycle succeeds.

## References

- Owner's static Settings route analysis, `coordination/settings-button-native-analysis-20261206.md`, branch `coordination/server2019`.
- [Microsoft Audio Endpoint Builder algorithm](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/audio-endpoint-builder-algorithm): endpoint state is derived from KS topology/path and jack detection; an unplugged endpoint does not mean the Bluetooth ACL is connected.
- [Microsoft KSPROPERTY_ONESHOT_DISCONNECT](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-disconnect): the one-shot KS result means the driver attempted the transition, not that the remote connection necessarily completed.

## Result

**Not passed.** The user-visible Disconnect action still reports failure and no Connect button is available. Native Bluetooth currently reports disconnected, but no successful pre/post transition was captured. No source or installed package was changed in this diagnostic step.

