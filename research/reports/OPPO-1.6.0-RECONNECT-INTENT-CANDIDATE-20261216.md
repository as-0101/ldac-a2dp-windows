# OPPO reconnect-intent candidate — 2026-12-16

## Scope

This is an isolated Windows Server 2022 guest candidate in the 1.6.x line. It is based on exact source commit `3382009b6366a8c435cf51656b0210883f7a9b44` (1.6.0.20 WaveRT trial). The change is service-only; it does not change the transport driver, pairing, Windows Bluetooth stack, or physical host `AS-KRM-WS`.

## Evidence driving the change

- In the historical successful guest run on 1.6.0.20, one explicit Connect was consumed while the Bluetooth API reported ACL disconnected; signalling and media opened after Bluetooth connectivity became available, and the owner heard audio. Replay also worked once.
- In repeated failed guest trials, the Settings/KS Connect reached the service but its first L2CAP open returned quickly with Win32 121 (other trials returned 31). The exact 1.6.0.20 source consumed and cleared the one-shot `reconnect_requested_` before that open. If the ACL stayed down, a second attempt required a later ACL transition or another user action.
- Prior traces also show that the Windows Bluetooth stack can see overlapping incoming/outgoing connection attempts, a late ACL connection, and an immediate local disconnect. The retry-intent change is therefore a targeted candidate, not proof that every 121 is fixed; repeated attempts must be observed with BTHPORT evidence before treating connection as solved.
- A prior live Settings click returned the Windows “device may still be discoverable” error without any new KS/service telemetry. That run had no present audio endpoint. It does not prove that the current candidate will receive Settings actions in that state.

## Candidate behavior

`ProfileConnectIntent` retains a Settings Connect intent after a failed channel open and after signalling/link loss. A Settings Disconnect clears the intent and latches an explicit user choice, preventing ACL/audio-demand driven retries until another Connect. Fresh pairing alone remains idle. Audio playback can arm a profile only when the user has not explicitly disconnected.

The existing polling interval remains unchanged. This experiment measures whether keeping intent alive allows the VM to recover when the peer becomes reachable; it does not claim that polling alone is the final retry policy.

## Checks already completed

- `git diff --check`: passed.
- Isolated policy test on the guest MSVC toolchain: `POLICY_TEST_PASS`.
- Full service compile on the guest MSVC toolchain: exit code 0.
- Candidate service executable: `C:\A2DP-Research\_oppo-reconnect-intent-1621\oa2dpsvc.exe`.
- Candidate SHA-256: `320EFF2D6E180E3F4038C49263373BF573ABD9C369528FF08B45A38F9375B1B4`.
- The installed service executable was separately hashed before any replacement: `D274AED31EE98F48C2A6091A65CAA497F290267C6EF6E0DED18CFDB011F6008D`.
- The VM currently has no present OPPO/OpenA2DP AudioEndpoint node; the paired OPPO PnP record exists. `oa2dpsvc` is running. This matches the owner’s report that the earbuds are now in the case, so no live audio or automatic wake result can be inferred from the present state.

## Next controlled VM check

The candidate service is already installed in the guest with rollback preserved. The next controlled check is one Settings **Connect** click while the earbuds are awake, then observe whether the service retains and retries intent after an initial L2CAP failure. Do not change the driver package or reboot. The pass criterion for intent retention is: the service logs the one Settings action, logs at least two channel-open attempts without a second click while ACL remains false, and stops all retries after a later explicit Settings Disconnect. A successful audio test separately requires a present active endpoint, negotiated A2DP media, nonzero SBC frames, and the owner hearing audio; a UI “Connected” label or endpoint meter alone is insufficient.

## Limits

The candidate has not yet been dynamically exercised with a Settings Connect, a successful channel negotiation, audio playback, or a manual Disconnect. No conclusion is made about the exact reason Windows returns 121, the driver audio-endpoint visibility, automatic connection on case removal, or audio loss after idle. No changes were made to the physical host.

## VM-only installation and passive check (2026-12-16)

The candidate service was installed into WIN2022-CODEX after hashing the previous executable and saving a same-byte rollback copy. Candidate service hash after installation matched the build hash above. The service was Running afterward. No driver, pairing, adapter, physical host, or VM reboot changed.

A bounded 90-second read-only sample ran 2026-12-16 13:08:28–13:09:58 UTC. It recorded 86 samples: Bluetooth API remained `Connected=False, Remembered=True, Authenticated=True`; no present OpenA2DP/OPPO audio endpoint appeared; the OpenA2DP MEDIA node was present in 86 samples; service remained Running; its log size did not change. Trace SHA-256: `BD6BE152B7D1AFF7206A645F71D2CCB402289BD502632B6695964D7573CF59B4`.

This was meant to observe removal from the case without pressing Connect, but owner confirmation of physically removing/wearing the earbuds during this exact active window was not received. Therefore this is an idle/case-state baseline only; it is not a valid pass or fail for automatic wake/reconnect. The candidate's Connect retry behavior also remains dynamically untested.

## Rollback

The exact pre-candidate service executable is preserved on the guest at `C:\A2DP-Research\_oppo-reconnect-intent-1621-backup\oa2dpsvc.exe` with SHA-256 `D274AED31EE98F48C2A6091A65CAA497F290267C6EF6E0DED18CFDB011F6008D`. To roll back, stop only the guest `oa2dpsvc`, restore that file to `C:\Program Files\OpenA2DP\1.6.0\oa2dpsvc.exe`, then start the service. The guest currently has the candidate service installed; the transport driver package remains at its existing version.

