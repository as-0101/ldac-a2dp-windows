# 1.6.0.3 runtime observation — Settings Disconnect failure

Date: 2026-12-06, 14:02 +02:00  
Target: WIN2022-CODEX, Windows Server 2022 Datacenter, build 20348, VMware test VM only.

## Observed state

The guest has both BC1 PnP driver packages installed at version 1.6.0.3: `oa2dp.sys` (`oem16.inf`) and `oa2dpaudio.sys` (`oem17.inf`). `oa2dpsvc` and Windows Bluetooth/audio services were Running. `Get-PnpDevice -Class Bluetooth` reported OPPO Enco Buds2 and OpenA2DP Bluetooth Audio Transport as `OK`; `Get-PnpDevice -Class Media` reported `OpenA2DP Bluetooth Headphones` as `OK`. A read-only `Win32_PnPEntity` query showed the OPPO paired PnP node `Present=True`, `Status=OK`, `ConfigManagerErrorCode=0`.

Settings initially displayed OPPO Enco Buds2 as `Подключено`. One click on the native Settings `Отключить` action changed the card to `Не удалось отключиться`; the card still displayed `Отключить` and `Удалить устройство`. No removal, unpairing, adapter toggle, driver install, or reboot was done in this repro. Audio was not measured; the PnP node and Settings label do not prove that the radio ACL or AVDTP media channel remained connected.

The Settings page also displayed `Generic Bluetooth Adapter — Драйвер недоступен`, despite its Bluetooth toggle showing `Вкл.`. This is a VMware/passthrough confound that must be recorded for later Connect/Disconnect and radio-toggle conclusions.

## Interpretation and versioned handoff

This is a direct runtime failure of the Windows Settings disconnect action on the installed 1.6.0.3 package, not proof of the precise Bluetooth API/KS call path or root cause. It aligns with prior direct IKsControl evidence that `KSPROPSETID_BtAudio` BASIC_SUPPORT for reconnect/disconnect property IDs 0 and 1 returned `0x80070492` on the active 1.6.0.3 filter. The 1.6.0.4 source candidate adds the KS one-shot contract and a service bridge, but it has not been installed or runtime-tested as a matched release package; its alternate Zig service build is not release-integrated. The 1.6.0.5 Jack instance-size fix is a separate candidate and does not by itself address this disconnect failure.

Next evidence gate: preserve this pairing and 1.6.0.3 baseline; produce a matched, test-signed driver+service package, then verify the KS BASIC_SUPPORT contract and one Settings Disconnect→Connect cycle with radio/PnP/endpoint state readback. Only after that check audio and idle/resume. Do not infer success from PnP `OK`, endpoint enumeration, or the stale Settings label.
