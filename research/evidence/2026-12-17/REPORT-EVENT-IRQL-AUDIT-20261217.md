# PortCls audio event callback IRQL audit — 2026-12-17

## Scope

Static review of every `PCEVENT_ITEM` registration in the current 1.6.x source, following the live queue requirement to audit event callback placement without unrelated rewrites. No source code, driver, service, guest, Bluetooth state, or pairing data was changed. No runtime callback test was performed.

## Findings

- WaveRT registers `EventHandler_PinCapsChange` for `KSEVENT_PINCAPS_FORMATCHANGE` in `driver/oa2dpaudio/wavtable.h:182-188`. Its wrapper and the immediate `CMiniportWaveRT::EventHandlerPinCapsChange` method are both placed in the default nonpaged code segment by `#pragma code_seg()` at `minwavert.cpp:651` and `:803`; the wrapper is at `:805-811`.
- Topology registers `EventHandler_Topology` for `KSEVENT_PINCAPS_JACKINFOCHANGE` in `driver/oa2dpaudio/toptable.h:101-104`. Its definition follows `#pragma code_seg()` at `mintopo.cpp:259-260`, returning to the default nonpaged code segment. Its immediate `CMiniportTopology::AddEvent` method is also in the default code segment (`mintopo.cpp:83-87`).
- The two registrations are the complete `PCEVENT_ITEM` set found under `driver/oa2dpaudio`.
- Microsoft specifies that a PortCls `PCPFNEVENT_HANDLER` must reside in nonpaged memory: [PCPFNEVENT_HANDLER callback](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/portcls/nc-portcls-pcpfnevent_handler). That contract is met by both registered handlers in the inspected source. The WaveRT callback’s ADD path calls `IPortEvents::AddEventToEventList`; Microsoft documents that call at PASSIVE_LEVEL: [AddEventToEventList](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/portcls/nf-portcls-iportevents-addeventtoeventlist). This audit does not establish the runtime IRQL of either callback or event delivery.

## Conclusion and limit

No additional pageable PortCls event handler was found to fix. This closes only the requested static section-placement audit; it does not prove Windows registers, delivers, or handles either event on WIN2022-CODEX, and it does not explain the failed Bluetooth reconnect or missing audio. Do not attribute the user’s current listening result to this source audit.
