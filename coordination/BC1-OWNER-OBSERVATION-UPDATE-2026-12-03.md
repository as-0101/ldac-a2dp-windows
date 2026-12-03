# BC1 owner observation update — 2026-12-03

This is an owner-reported status update, not an independently captured guest trace.

- Windows Settings Remove device now succeeds. OPPO can be rediscovered and paired again. The owner hears an audible sound on each initial connection and while the Windows volume notification is actively sounding.
- The owner pressed Stop in the player; the Windows speaker icon briefly showed crossed and returned to normal. After pressing Play again, no sound returned. This is an owner-reported Play → Stop → Play failure without unpairing/re-pairing. Exact endpoint, service, AVDTP and media-counter transitions remain unmeasured. BC1 intentionally sends AVDTP SUSPEND after 3000 ms idle; trace the subsequent Play to identify why output does not resume.
- Settings Disconnect still leaves OPPO displayed as connected. Treat this separately from idle-stream suspend. The active BC1 topology KS filter previously returned 0x80070492 to KSPROPERTY_ONESHOT_DISCONNECT BASIC_SUPPORT; the candidate adds the Bluetooth audio one-shot properties and dispatches actions to the service, but has only been built, not installed or runtime-verified.
- The Bluetooth master On/Off switch still appears ineffective to the owner. This is an adapter/radio-management path separate from BC1's audio endpoint/service. No actual radio-state before/after observation has yet confirmed whether Windows changes the radio state.
- Current host check: the project VM address answered ICMP but TCP 5985 was unreachable in this execution context. No guest command ran and no device or VM state was changed.
- The KS-controls candidate builds and its catalog validation passed, but do not install/load it until the previous 0x7E startup crash is adequately diagnosed and a VM-only rollback path is confirmed. The earlier crash analysis used mismatched kernel symbols and did not establish an exact faulting source line.
- Next measurements when the authorized WinRM path is available: (1) actual Bluetooth radio state/PnP state before and after one Settings radio toggle; (2) one Settings Disconnect then Connect while correlating KS action, service, PnP, endpoint and native connection states; (3) after more than 3 s idle, start a fresh 10 s PC audio source and correlate KS RUN/STOP, AVDTP START result and media counters. Do not repeat pairing-reset loops.

Owner confirms normal PC music playback on connection. The failed second Play is owner-reported; its failing layer is not yet proven. Do not conflate it with Settings Disconnect or the adapter radio switch.
