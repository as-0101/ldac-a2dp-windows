# One-shot reconnect GET versus BASICSUPPORT — live/source audit

Date: 2026-12-17. Target: `WIN2022-CODEX`, installed service and transport/audio drivers 1.6.0.21. Read-only source/log review; no device operation or package change.

## Contract

Microsoft documents `KSPROPERTY_ONESHOT_RECONNECT` as a filter-targeted **GET** with a NULL value and no payload. `STATUS_SUCCESS` means the audio driver attempted a connection; it does not mean the Bluetooth peer accepted it. `KSPROPSETID_BtAudio` contains the one-shot reconnect and disconnect properties.

## Handler behavior

Both the wave-filter and topology-filter tables expose reconnect and disconnect as GET plus BASICSUPPORT. The installed-source handlers answer BASICSUPPORT as a capability query and return without queuing a Bluetooth action. Only a valid GET with zero value size queues the corresponding action to the service. This distinction is intentional: BASIC_SUPPORT may be requested during property discovery and must not start connection attempts.

## Live VM evidence

The active `oa2dpsvc` executable is the 1.6.0.21 package image (SHA-256 `1CA1BB6B307CF231F3628D693EB13F3E221B4C1C01C0A09ACCFFFE5DF34B0BD1`). Its last BtAudio diagnostic snapshot at 11:43:12 +03 reports two topology property requests; both have `verb=0x00000200` (BASICSUPPORT), with reconnect/disconnect counts 0, queue accepted/rejected 0, and actions consumed 0. The log had not changed at the latest read. Thus the observed KS traffic proves Windows queried support, not that it asked the driver to reconnect.

This does not show why the Settings Connect action failed: it may use a different route, may not send the filter GET in the current endpoint state, or may fail earlier. The lack of a GET is not a reason to queue on BASIC_SUPPORT. No driver patch is justified until an awake-device trace identifies the request boundary.

## Next gate

With the earbuds awake, capture a positive BTHPORT/Policy payload first. Then issue one marked Settings Connect in a fresh active window and check for a filter GET, queue/action delta, ACL, L2CAP result, endpoint, and actual audible output. Do not perform a direct KS GET during the Settings-route test; a KS GET itself attempts to connect.

References: [KSPROPERTY_ONESHOT_RECONNECT](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-reconnect), [KSPROPSETID_BtAudio](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/kspropsetid-btaudio).
