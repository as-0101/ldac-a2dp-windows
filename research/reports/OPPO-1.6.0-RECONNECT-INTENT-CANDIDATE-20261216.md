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

The candidate service is installed in the guest with rollback preserved. A KS property test has now exercised its retained Connect intent while the OPPO was reported inside its case. The Settings UI route is still separate and unverified. Do not change the driver package or reboot. A successful audio test separately requires a present active endpoint, negotiated A2DP media, nonzero SBC frames, and the owner hearing audio; a UI “Connected” label or endpoint meter alone is insufficient.

## Limits

The candidate has not yet been dynamically exercised with a successful Settings Connect route, a successful channel negotiation, audio playback, automatic connection on case removal, or audio recovery after idle. The KS Disconnect property was exercised directly, separately from the Windows Settings route. No conclusion is made about the exact reason Windows returns 121 or driver audio-endpoint visibility. No changes were made to the physical host.

## VM-only installation and passive check (2026-12-16)

The candidate service was installed into WIN2022-CODEX after hashing the previous executable and saving a same-byte rollback copy. Candidate service hash after installation matched the build hash above. The service was Running afterward. No driver, pairing, adapter, physical host, or VM reboot changed.

A bounded 90-second read-only sample ran 2026-12-16 13:08:28–13:09:58 UTC. It recorded 86 samples: Bluetooth API remained `Connected=False, Remembered=True, Authenticated=True`; no present OpenA2DP/OPPO audio endpoint appeared; the OpenA2DP MEDIA node was present in 86 samples; service remained Running; its log size did not change. Trace SHA-256: `BD6BE152B7D1AFF7206A645F71D2CCB402289BD502632B6695964D7573CF59B4`.

This was meant to observe removal from the case without pressing Connect, but owner confirmation of physically removing/wearing the earbuds during this exact active window was not received. Therefore this is an idle/case-state baseline only; it is not a valid pass or fail for automatic wake/reconnect. Connect retry behavior was subsequently tested through the KS property route, but the Settings route remains unverified.

## KS Connect retry and Disconnect latch check (2026-12-16)

The owner reported the earbuds were put in the case. The lid position was not confirmed, so this is an in-case test, not a verified closed-lid test. Before the action, the guest had one enabled OpenA2DP topology interface, `oa2dpsvc` Running, Bluetooth `fConnected=False`, no present OPPO/OpenA2DP AudioEndpoint, and no active DotOPPO/DotCase trace. No driver, service, adapter, pairing, or physical host changes were made.

A single `KSPROPERTY_ONESHOT_RECONNECT` GET (id=0, GET) returned Win32 success at `2026-12-16T13:34:57.199Z`. The service logged the accepted action at guest time 16:34:57.278 and retained the connection intent. Between 16:34:57.278 and Disconnect processing at 16:35:48.320 (51.0 s), it logged 10 `open signalling channel failed` attempts: nine Win32 121 and one Win32 31. Most attempts were spaced about 5.1–5.3 s apart; after the Win32 31 result there was a 10.0 s gap. Bluetooth `fConnected` remained false. Thus the in-case reconnect intent kept retrying throughout the measured 51-second window, generally near the service's 5-second poll interval, with one longer gap after error 31.

A single `KSPROPERTY_ONESHOT_DISCONNECT` GET (id=1, GET) returned success at `2026-12-16T13:35:46.117Z`. One previously scheduled channel-open attempt failed at guest time 16:35:48.211, immediately before the service consumed Disconnect at 16:35:48.320. From that log entry through the end of the subsequent 15-second observation window (16:36:01.231), there were zero new channel-open attempts. A separate 10-second idle sample showed process CPU delta 0.000 s and working set unchanged at about 7.6 MiB. This demonstrates the KS Disconnect latch suppresses retries after the already in-flight attempt finishes; it does not validate Windows Settings' Disconnect route or its separate Bluetooth disconnect call.

The Connect-window CPU sample was not retained: the first collector tried to read the service log while it was exclusively open and terminated after its 12-second sample. It sent no further request; the corrective collector then issued Disconnect and gathered the evidence above. Therefore CPU/memory load during the repeated-attempt period remains unmeasured. The actual retry frequency and error codes were recovered from the shared-read service log. This test used a direct KS one-shot property, not the Settings button, and does not prove the earbud lid was closed.

## Playback-resume retry source candidate (not installed)

The source has a separate playback recovery change: if Windows resumes PCM demand while the negotiated AVDTP SEP is still STREAMING because a prior idle SUSPEND acknowledgement was lost, it retries the SUSPEND/START recovery no more than once per 2 seconds. The retry only runs while PCM demand, signaling/media channels, and the audio endpoint are active; idle, teardown, and explicit Disconnect stop it. This targets the earlier observed pattern where the endpoint meter moved briefly and later playback produced no audio, but no live playback regression has yet confirmed the cause or fix.

The scheduler has boundary, wrap-around, pacing, success-reset, and idle-reset unit coverage. The guest MSVC validation recorded in the current work session reported `RECONNECT_INTENT_TEST_PASS`, `PLAYBACK_RETRY_TEST_PASS`, and a successful service compile; the candidate executable SHA-256 is `05F693E7A8EAA2BB477093CE2520FBB061DD5A41097682C084881B59CA337FE9`. This executable is not installed. The current host cannot reach the guest WinRM endpoint for a fresh verification, so the build result remains the captured guest result rather than a re-run in this update. Local CMake is not installed. Do not treat the unit test or build as a runtime audio test.

## Rollback

The exact pre-candidate service executable is preserved on the guest at `C:\A2DP-Research\_oppo-reconnect-intent-1621-backup\oa2dpsvc.exe` with SHA-256 `D274AED31EE98F48C2A6091A65CAA497F290267C6EF6E0DED18CFDB011F6008D`. To roll back, stop only the guest `oa2dpsvc`, restore that file to `C:\Program Files\OpenA2DP\1.6.0\oa2dpsvc.exe`, then start the service. The guest currently has the candidate service installed; the transport driver package remains at its existing version.

## Native Settings Connect check after VM update (2026-12-16)

A 45-second read-only capture ran in `WIN2022-CODEX` from `2026-12-16T19:41:58Z` to `19:42:43Z` (77 samples). The owner clicked the existing OPPO **Connect** button once during this window; Settings returned its “device may still be available for discovery” error and kept the Connect button. Across all samples, `BluetoothGetDeviceInfo.fConnected` stayed `false`, `oa2dpsvc` stayed `Running`, and the service log stayed at 148,929 bytes with last write `2026-12-16T19:28:52.586Z`. No present audio endpoint was reported in the immediately preceding VM status.

This establishes that the click did not produce a visible Bluetooth ACL transition or an `oa2dpsvc` log/action during the capture. It does **not** establish whether Settings failed before reaching the KS property handler, the transport driver failed to dispatch/log it, or a stale/non-present endpoint made Settings reject it. The capture sampled Bluetooth API and service-log metadata, not driver property counters; therefore absence of a service log delta alone cannot identify the exact boundary. The VM was left unchanged after capture; physical `AS-KRM-WS` was not touched.

Evidence: `research/evidence/2026-12-16/oppo-settings-connect-postupdate-r2.jsonl` (SHA-256 `EC8F9B8E3C183F15C98E56B675ACE0C941792DC40FCF8C9C6768842B63D99036`). The capture helper completed normally (`READY`/`DONE`) and produced 77 samples.

## Case removal / automatic profile connection check (2026-12-16)

A bounded read-only capture ran in `WIN2022-CODEX` from `2026-12-16T19:47:04Z` to `19:48:34Z` (128 samples). During that capture the owner confirmed removing the earbuds from the case and wearing them. Across the full window the Bluetooth API `fConnected` value stayed false, no OPPO/OpenA2DP `AudioEndpoint` PnP endpoint appeared, and `oa2dpsvc` log metadata stayed unchanged at 148,929 bytes (last write `2026-12-16T19:28:52.586Z`). The paired OPPO and OpenA2DP MEDIA nodes remained present. A subsequent read-only PnP query showed the guest Generic Bluetooth Adapter present with `Status=OK` and `ConfigManagerErrorCode=0`; this confirms PnP health only, not an active RF/ACL link.

This is evidence that removing/wearing the earbuds did not automatically establish a Windows Bluetooth ACL or create the A2DP endpoint during the measured window. It does not isolate whether the missing transition is caused by headset connection policy, Windows Bluetooth profile behavior, or the VM's radio passthrough. No Settings action was part of this wake window; the physical host was not modified. The trace contains no hardware addresses and is stored at `research/evidence/2026-12-16/oppo-case-removal-no-auto-connect-r1.jsonl` (SHA-256 `DEFF243CCB2928726E60DDF7CABA81987B8DFD510A3706E58017D67C9B1EC5B7`).

## Settings Connect while the earbuds were awake (2026-12-16)

A 45-second read-only capture ran from `2026-12-16T19:49:30Z` to `19:50:16Z` (64 samples). The owner confirmed one Settings **Connect** click while wearing the earbuds. Throughout the window, `BluetoothGetDeviceInfo.fConnected` stayed false, no matching AudioEndpoint appeared, and `oa2dpsvc` log size/write time remained unchanged. A read-only System event-log query from `19:49:25Z` to `19:50:25Z` found no BTH/Bluetooth, DeviceAssociation, Kernel-PnP, or UserPnp events. Bluetooth-Policy/Operational was disabled; the enabled BthLEPrepairing and MTPEnum logs had zero records. This is a stronger awake-peer failure than the prior in-case click, but still does not identify whether Settings rejected the action before KS, the transport did not dispatch it, or the Bluetooth stack received no successful peer response. No event tracing was enabled and no adapter/service/driver settings were changed.

The VM reports a present Generic Bluetooth Adapter with PnP `Status=OK` and `ConfigManagerErrorCode=0`; that is only PnP health, not proof the OPPO was discoverable or that an RF link was established. The guest report contains only status fields, not hardware addresses. Trace: `research/evidence/2026-12-16/oppo-settings-connect-awake-r1.jsonl` (SHA-256 `AD0124DF7A615B32047124983F8CDF2254E9930194301FCB19E52F3B0C827561`).

## OPPO documented connection behavior

OPPO's product page describes automatic case-open connection as a phone feature after setup on supported ColorOS phones, and identifies the quick-connection feature as requiring supported ColorOS versions. Its paired-headset guide directs the user to select the headset under Paired devices to connect. These documents do not promise case-removal auto-connect to a Windows PC, so the PC behavior remains a desired OpenA2DP/Windows workflow to validate rather than a verified headset guarantee: [OPPO Enco Buds2 product information](https://www.oppo.com/uk/accessories/oppo-enco-buds2/), [OPPO paired-headset guide](https://oppo-parts.trackit.co.in/self-support/enco-buds2/connect-paired-headset).

## Corrected Bluetooth inquiry while the case was closed (2026-12-16)

The owner confirmed the earbuds were back in the closed case. A bounded 6.4-second Classic Bluetooth inquiry ran in `WIN2022-CODEX` at `2026-12-16T20:03:11Z`–`20:03:18Z`. Using the current Microsoft `BLUETOOTH_DEVICE_INFO` layout (560 bytes) and search-parameter layout (40 bytes), it enumerated the remembered OPPO record; `stLastSeen` was `20:03:17.982`, within the inquiry window. `fConnected` remained false, and there was still no AudioEndpoint or service-log change. The API's returned last-seen time therefore indicates radio discovery during this inquiry, not a connected profile or audio channel. Evidence contains no address: `research/evidence/2026-12-16/oppo-closed-case-inquiry-r1.json` (SHA-256 `256BA14697A4283E980E22D21079A86E81EF030F15D4482580F47D9433F29844`). The earlier malformed probe used an obsolete structure layout and is excluded from evidence.

This separates radio visibility from connection: even with the case closed the VM inquiry can see the device, but Windows does not establish ACL/profile connection and OpenA2DP receives no visible action. Microsoft documents the inquiry timeout in 1.28-second units and requires the `dwSize` fields to match the native structures: [Bluetooth device search parameters](https://learn.microsoft.com/en-us/windows/win32/api/bluetoothapis/ns-bluetoothapis-bluetooth_device_search_params), [Bluetooth device information structure](https://learn.microsoft.com/en-us/windows/win32/api/bluetoothapis/ns-bluetoothapis-bluetooth_device_info_struct).

## KS-to-service boundary confirmed from source and runtime logging

The installed source records every BtAudio wave/topology property dispatch in `Oa2dpRecordBtProperty` by incrementing the corresponding property counter. The service has a live audio-control handle and polls `IOCTL_OA2DP_AUDIO_GET_BT_DIAGNOSTICS` every 1,000 ms; it logs whenever either property or action-queue counters change (`driver/oa2dpaudio/control.cpp:357-377`, `service/src/session.cpp:825-878`). Across the in-case Settings click, awake Settings click, and pairing-mode Settings click, the service remained Running and the log stayed byte-for-byte unchanged from its startup snapshot. Therefore none of these Settings attempts reached the driver's registered BtAudio property handler. This locates the failure before OpenA2DP's reconnect action queue; it does not yet identify which Windows Settings/Device Association/Bluetooth component declined or rerouted the request. The next diagnostic should capture the exact Windows Bluetooth Policy/provider events around one awake Settings Connect, with a verified payload-producing provider.

## Case wake, audio resume, and Settings Disconnect replay (2026-12-16)

This later live run supersedes the earlier unverified case-to-ear samples. The guest transport driver remained **1.6.0.15**; no driver package, adapter, pairing, service configuration, or physical host `AS-KRM-WS` was changed. The running service candidate remained SHA-256 `320EFF2D6E180E3F4038C49263373BF573ABD9C369528FF08B45A38F9375B1B4`.

The owner reports (from ordinary use, not a controlled timing test) that the earbuds can keep playing for a long time beside the case while the audio source remains active. They may sleep roughly 30–60 seconds after playback ends or the source disconnects. Once asleep outside the case, a software Connect does not wake them; the owner's wake sequence is to insert them into the case and then remove them, with removal providing the wake transition. The exact sleep delay is owner-observed, not independently timestamped in this run. The owner is unsure whether Settings Connect works only within about 30 seconds after Disconnect; treat that as unverified. At the latest report they were beside the case, disconnected, and asleep; no software wake attempt was made.

The owner clarified the physical trigger: inserting the buds into the case does not wake them; **removing them from the case wakes them**. On the first confirmed case cycle, the Bluetooth API changed to `fConnected=false` before the AudioEndpoint disappeared; three roughly one-second samples still showed the endpoint after ACL loss, then the endpoint was absent. In the confirmed removal-from-case window, the API remained disconnected and the endpoint absent for the first 18 samples, then ACL became connected at `2026-12-16T20:24:30.918Z`; the AudioEndpoint appeared in the next sample at `20:24:31.975Z`. The service opened signalling, configured SBC at 48 kHz stereo, and opened media. It did **not** start SBC streaming at that point. At `23:26:46.794` guest local time, after the owner pressed Play, the service logged `streaming SBC: 48000 Hz, 2 ch, 128 samples/call`; the owner confirmed audible sound. Thus link/endpoint recovery happened after the case-removal wake, while audible playback required an active Play request. Player progress or a Windows meter alone was not treated as proof of transmitted A2DP audio.

The strongest disconnect reproduction was made with the earbuds worn and the Settings card connected. On two confirmed Settings Disconnect clicks, the service tore down at guest local times `23:29:19.122` and `23:35:53.268`; in each case it reopened signalling about 6.2 seconds later (`23:29:25.336`, `23:35:59.460`) without another Connect click. The endpoint returned and the Settings card again showed Connected. Across both clicks, the log contains no `BtAudio action received` nor `Windows KS requested Bluetooth audio disconnect` entry. The post-disconnect sample at `23:36:18Z`–`23:36:33Z` then showed `fConnected=true` and one present OPPO AudioEndpoint in all 15 samples.

This pins down the **reconnect mechanism** in the candidate service: `ProfileConnectIntent` remains armed after a prior Connect/active audio demand, and `Session::run` polls every 5,000 ms; `should_attempt` allows an open when the intent is armed even if `fConnected=false` (`service/src/reconnect_policy.h`, `service/src/session.cpp:918-928`). Settings Disconnect caused link/session teardown, but no disconnect action reached the service's BtAudio action handler in these runs, so the sticky intent remained and retried. This is the direct reason the card returned to Connected. It does not yet prove why Windows Settings did not deliver the registered KS disconnect action; that boundary remains open.

The old BTHPORT attempt produced an 8 KiB ETL header with no event payload, even with the provider enabled at verbose/all-keyword settings. It cannot distinguish a local-host HCI disconnect from a peer-side sleep/case disconnect. No raw addresses are included in the published status probes or sanitized service-event excerpt. Evidence files: `oppo-case-disconnect-autoreconnect-20261216.log`, `TRACE-OPPO-CASE-CYCLE-20261216-2321.jsonl`, `TRACE-OPPO-CASE-TO-EAR-20261216-2323.jsonl`, `TRACE-OPPO-SETTINGS-DISCONNECT-20261216-2327.jsonl`, `TRACE-OPPO-POST-DISCONNECT-STATE-20261216-2330.jsonl`, and `TRACE-OPPO-POST-DISCONNECT-20261216-2335.jsonl` under `research/evidence/2026-12-16/`.

### KS contract cross-check and test-window guard

Microsoft documents [`KSPROPERTY_ONESHOT_DISCONNECT`](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-disconnect) and [`KSPROPERTY_ONESHOT_RECONNECT`](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-reconnect) as GET-only, no-payload **filter** properties. A successful result means the audio driver attempted the operation; it is not proof that Bluetooth disconnected or connected. OpenA2DP registers both properties on its Wave and Topology filter automation tables, and the read-only Topology BASIC_SUPPORT probe reached the expected handler and advanced telemetry. That establishes the driver's advertised contract and one live filter route, but it does not establish that the Windows Server 2022 Bluetooth Settings card invokes that route. The two Settings clicks with no driver counter change leave that question open. An [independent public utility](https://github.com/chrispoulter/bluetooth-audio-switch) reports using endpoint enumeration → topology KS filter → `IKsControl` for Bluetooth audio; this is a useful route to compare, not evidence of what this OS build's Settings app did.

For any further owner-assisted timing trial, use the owner's stated **at-most-30-second** window after Disconnect as a conservative test guard. The owner explicitly said this limit is uncertain; it is not treated as a device specification or confirmed sleep timer. If that window is missed, do not issue a late Connect or count the resulting state as a failed immediate reconnect. Start the synchronized capture first, click Disconnect once, then—only if the owner can do so within 30 seconds—click Connect once and correlate both UI actions, KS property counters, service actions, Bluetooth ACL, and endpoint state. Do not run this trial while the buds are asleep in/near the closed case; the owner's reported wake trigger is removal from the case.

### Closed-case Bluetooth/API versus audio-endpoint divergence (2026-12-16)

After the owner reported putting the earbuds in the case, a read-only guest snapshot at 23:53:19 showed `BluetoothGetDeviceInfo.fConnected=true` and the OPPO AudioEndpoint PnP node present. A 60-sample passive trace from 23:56:01 through 23:57:07 then showed `fConnected=true` in all 60 samples while the OPPO AudioEndpoint was absent in all 60. The service remained running; its last relevant log entries were media-channel-open at 23:36:01, with no later stream, teardown, or channel-open event through this sample. The guest still had transport 1.6.0.15 and audio package 1.6.0.20.

This establishes that the Bluetooth API's `fConnected` flag and the OpenA2DP audio-endpoint presence can diverge for at least this one-minute closed-case observation. It does not establish that the earbuds remained physically radio-connected, when exactly the endpoint disappeared (it was present at 23:53:19 and absent by 23:56:01), or what Windows Settings displayed during the entire capture. Do not use `fConnected=true` alone as proof that an A2DP audio endpoint is ready. Sanitized sample artifact: [`TRACE-CASE-CLOSED-ACL-20261216-R2.jsonl`](../evidence/2026-12-16/TRACE-CASE-CLOSED-ACL-20261216-R2.jsonl), SHA-256 `A775503A2FC936ECD42DB7D0431A221F2F106D2EC8BCBE392DC15DB02150FA88`.

### Latest owner state marker (2026-12-16)

At `2026-12-16T21:01Z`, the owner reported putting the earbuds back into the charging case. The lid position was not specified. This is a physical-state marker only; no new Bluetooth/API or endpoint measurement was taken from that message, so it must not be treated as a measured disconnect. The existing closed-case trace above remains the most recent instrumented evidence.

### Next code decision

Do not clear profile intent on every ACL loss: the validated case-removal wake depends on preserving a reconnect path. The safe 1.6.x fix must deliver the Settings Disconnect intent to the service, or distinguish a host-requested disconnect from a peer sleeping in the case before disarming retries. A targeted HCI reason capture is still required before changing that policy; the latest ETW attempt was empty and is not evidence of a particular disconnect reason.
