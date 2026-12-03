# BC1 owner observation update — 2026-12-03

This is an owner-reported status update, not an independently captured guest trace.

- Windows Settings Remove device now succeeds. OPPO can be rediscovered and paired again. The owner hears an audible sound on each initial connection and while the Windows volume notification is actively sounding.
- After the audio source becomes idle for about 2–3 seconds, sound stops. The owner has not yet confirmed whether a new sustained playback source resumes audio after idle. BC1 intentionally sends AVDTP SUSPEND after 3000 ms idle, so this observation alone does not establish a resume defect.
- Settings Disconnect still leaves OPPO displayed as connected. Treat this separately from idle-stream suspend. The active BC1 topology KS filter previously returned 0x80070492 to KSPROPERTY_ONESHOT_DISCONNECT BASIC_SUPPORT; the candidate adds the Bluetooth audio one-shot properties and dispatches actions to the service, but has only been built, not installed or runtime-verified.
- The Bluetooth master On/Off switch still appears ineffective to the owner. This is an adapter/radio-management path separate from BC1's audio endpoint/service. No actual radio-state before/after observation has yet confirmed whether Windows changes the radio state.
- Current host check: the project VM address answered ICMP but TCP 5985 was unreachable in this execution context. No guest command ran and no device or VM state was changed.
- The KS-controls candidate builds and its catalog validation passed, but do not install/load it until the previous 0x7E startup crash is adequately diagnosed and a VM-only rollback path is confirmed. The earlier crash analysis used mismatched kernel symbols and did not establish an exact faulting source line.
- Next measurements when the authorized WinRM path is available: (1) actual Bluetooth radio state/PnP state before and after one Settings radio toggle; (2) one Settings Disconnect then Connect while correlating KS action, service, PnP, endpoint and native connection states; (3) after more than 3 s idle, start a fresh 10 s PC audio source and correlate KS RUN/STOP, AVDTP START result and media counters. Do not repeat pairing-reset loops.

Do not treat a connection tone, active-looking UI card or idle SUSPEND as proof of sustained playback or a failure to resume.
