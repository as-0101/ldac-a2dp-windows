# Bluetooth audio Disconnect probe — 2026-12-03

## Observation from owner
- Windows Settings Remove now works.
- OPPO Enco Buds2 can be rediscovered/reconnected; owner heard audio when the connection was established.
- Settings Disconnect continues to show connected; the global Bluetooth switch appears ineffective.
- Brief notification tones played during their source interval; after idle, silence appeared within roughly 2–3 seconds. This matches BC1's 3000 ms idle SUSPEND; sustained post-idle resume remains untested.

## Runtime test in WIN2022-CODEX
- Read-only WinRM confirmed Windows Server 2022 build 20348, oa2dpsvc and bthserv Running, Intel Bluetooth PnP node OK.
- While the OPPO audio endpoint was Active, Core Audio topology resolved its KS filter. IKsControl.KsProperty queried KSPROPSETID_BtAudio property 1 (KSPROPERTY_ONESHOT_DISCONNECT), BASIC_SUPPORT.
- Result: HRESULT 0x80070492. Microsoft defines this as HRESULT_FROM_WIN32(ERROR_SET_NOT_FOUND): the property set specified does not exist on the object.
- This directly establishes that the active BC1 audio KS filter does not advertise the Bluetooth-audio property set.
- A separate exact Disconnect request was not completed: the endpoint had disappeared before the COM request reached KsProperty (COM access returned 0xE0000225). Do not count this as a Settings Disconnect or one-shot action result.
- At 23:38:01 the BC1 log recorded query-remove, session rundown and interface removal. At 23:38:55 the PnP snapshot no longer contained an OPPO Bluetooth/audio node. The log does not establish which UI action caused that event. No pairing, driver, service or radio configuration was changed by the diagnostic probe.

## Interpretation
The public chrispoulter/bluetooth-audio-switch source documents the Settings-compatible path: Core Audio endpoint -> its KS filter -> IKsControl with KSPROPERTY_ONESHOT_RECONNECT / KSPROPERTY_ONESHOT_DISCONNECT. Microsoft documents KSPROPSETID_BtAudio and KSPROPERTY_ONESHOT_DISCONNECT. The direct runtime ERROR_SET_NOT_FOUND on BC1 is strong evidence that the missing KS property set explains why Windows audio Connect/Disconnect requests fail to reach BC1.

This does not explain the Bluetooth master switch. That control is a separate Windows radio-management/adapter path. PnP showing Intel adapter status OK does not prove the radio state changed.

## Next engineering branch
Implement the Bluetooth one-shot KS properties on the BC1 audio filter and relay them safely to the BC1 service. Add a per-device intentional-disconnect latch so routine reconnect polling does not undo a user Disconnect; clear it on the corresponding Reconnect property. Rebuild matching audio driver/service binaries, then test one Settings Disconnect and Connect cycle in the isolated VM. Separately read back Windows radio state before and after a single master-switch action. Do not repeat pairing resets.

