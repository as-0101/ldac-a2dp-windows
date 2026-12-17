# OpenA2DP OPPO connect/audio checkpoint — 2026-12-17

## Goal and guardrails

Continue fixing and proving Windows Settings disconnect/connect, auto-connect after OPPO Enco Buds2 wake, and audio recovery after case/idle/playback transitions. Scope is the disposable `WIN2022-CODEX` Windows Server 2022 VM, branch `research/oppo-reconnect-intent-1621`, OpenA2DP 1.6.x. **Do not change physical host AS-KRM-WS.** Owner resumed testing; physical host remains out of scope.

## Authoritative continuation snapshot — 2026-12-17 18:14 +02

The current evidence branch is `research/oppo-topology-event-nonpaged-1623`, latest commit before this checkpoint update `bcc7669` (PR #9). This replaces the older branch/version summary immediately below; later dated entries remain historical evidence. Read-only WinRM confirms the VM's last boot was 16:57:05 +02, OpenA2DP render 1.6.0.23 (`oem14.inf`), transport 1.6.0.21 (`oem2.inf`), retained OPPO render endpoint absent (`Present=False`, `Status=Unknown`), and no DotOPPO/DotCase ETW session active. No further reboot occurred after the recorded 0xD1 recovery.

An additional current-state check found the running `oa2dpsvc` image still matches the 1.6.0.21 diagnostic package (`SHA-256 1CA1BB6B...`), not the uninstalled 1.6.0.22 intent-persistence candidate. The per-device preference registry root has zero subkeys. This corrects the branch-source-only PnP intent audit: the current branch code persists Connect/Disconnect intent, but the installed guest service does not. That could explain loss of reconnect intent after a PnP/session reset, but cannot explain an unobserved Settings→KS request or a same-session Connect failure. Do not manually seed the preference; first capture a real settings/ACL transition with validated ETW payload and verify that the Connect action reaches the service.

Static source audit `PNP-CONNECT-INTENT-LIFETIME-20261217.md` corrects the earlier inference below: although `reset_runtime_state()` clears volatile intent, each new session reloads the per-device `ConnectionPreference`; transport PnP arrival restarts or recreates a session. Thus PnP/session recreation alone is not evidence that Connect intent was lost. Runtime delivery of the KS action and persistence success remain unproven because the prior capture had no BtAudio action-counter delta and the Bluetooth ETW recorder lacked a validated payload record. Do not adjust reconnect policy or install the 1.6.0.22 transport A/B candidate until there is a valid Bluetooth payload control and a synchronized test.

Read-only trace-readiness inspection at 18:18 +02 confirmed the recorder's BTHPORT provider GUID is registered as `Microsoft-Windows-BTH-BTHPORT` with HCI and HCIRAW keywords, and its second provider is `Microsoft-Windows-Bluetooth-Policy`. The Policy/Operational and BTHPORT/HCI event-log channels are disabled; the separate HCIRAW event-log channel is absent. Since boot, only PnP Configuration and Audio Operational records were returned; no existing Bluetooth log provides a known positive payload event. There is no active target ETW session. This narrows the capture gate: a real Bluetooth transition is required to validate the provider recorder; another passive capture or enabling an event-log channel without a transition would not resolve it. Details in `PNP-CONNECT-INTENT-LIFETIME-20261217.md`.

At guest time 18:38:24.705 +03, PnP configured the OpenA2DP render child under 1.6.0.23; event 410 started it at .774. Twelve Audio/Operational event 65 records followed across 275 ms: ten `DEVICE_STATE_NOTPRESENT` (4), two `DEVICE_STATE_UNPLUGGED` (8), and no Active state. The OpenA2DP endpoint's final notification in this burst was Unplugged; a later snapshot still found no present Core Audio endpoint. This confirms endpoint-builder churn around PnP startup, but does not prove why it ended absent. Separately, the running service remains the 1.6.0.21 binary and its preference registry is empty, so the current VM has not yet exercised the 1.6.0.22 connection-intent persistence fix. Keep the Bluetooth reconnect handoff and Core Audio endpoint lifecycle as separate but correlated investigation paths.

## Current software state

- PR #7 source branch currently includes the 1.6.0.22 service candidate; this checkpoint is being updated on the PR branch. Verify the live GitHub head before citing a commit.
- Candidate 1.6.0.21 was built with MSVC/WDK, six CTest suites passed, Inf2Cat and test catalog membership validation passed. This is a test-signed diagnostic candidate, not a production-signed release.
- In the VM, both OpenA2DP transport and audio drivers are selected at 1.6.0.21; `oa2dpsvc` was Running at the latest read. No reboot or physical-host change was made during the most recent sampling.
- Rollback export is available at `C:\A2DP-Research\rollback-oppo-1.6.0.21-before`; install rollback record is under `C:\ProgramData\OpenA2DP\rollback\BC1-1.6.0-20261217-015924`.

## Latest read-only state

At VM local 02:12:53 (+03), `oa2dpsvc.log` had not changed since 02:02:39.653. `oa2dpctl status` was `connecting`, 0 Hz, 0 channels, 0 bits, 0 kbit/s. PnP showed the paired OPPO device and OpenA2DP MEDIA child present/OK, but no present `AudioEndpoint`. Bluetooth API at 02:07 local returned `Connected=False`, `Remembered=True`, `Authenticated=True`. The user reported that Settings Connect failed, but no click marker was recorded for that attempt.

## New Windows PnP evidence and interpretation

Windows event log reads at 02:01:52 and 02:02:33 show Kernel-PnP Device Management Event 1010: the BTHLE and RFCOMM children and eight BTHBRB children were unexpectedly removed because the Bluetooth bus reported them absent. At 02:02:33, the OpenA2DP per-handle PnP callback stopped the current session; the transport interface was removed at 02:02:33.980 and arrived again at 02:02:37.558. A new service session opened its audio-control interface at 02:02:39.653 with all BtAudio request/queue/action counters zero.

DeviceSetupManager/Admin Event 112 also reports OPPO device servicing near these times (four tasks, 34 properties). Event 112 is generic container servicing; it is not proof that the user re-paired the device or that this service caused the Bluetooth bus removal. The better-supported current observation is a Bluetooth bus/enumerator restart and subsequent OpenA2DP session recreation. The exact initiating action is still unknown (the pending question asked what happened at ~02:02:33).

Source inspection shows `Session::reset_runtime_state()` clears `connect_intent_` on a new session. The new session only attempts L2CAP when a KS Connect action arms intent or Windows reports a live Bluetooth ACL. Earlier synchronized Settings Connect attempts showed no BtAudio property/action delta, but the latest reported click was not captured with a marker. Thus the current evidence localizes the problem to the handoff after PnP/session recreation, while the exact button-to-stack route and the cause of the bus restart remain unresolved. Do not treat a connected icon, PnP `OK`, or a nonzero audio meter as proof of audible audio.

## Next test after resume

1. Read the VM state first; confirm candidate versions, current Bluetooth PnP/radio state, session log tail and `oa2dpctl status`. Do not assume the VM survived shutdown in the same state.
2. With the owner ready and the earbuds physically awake/in ears, collect a short synchronized sampler of Bluetooth ACL, OPPO/OpenA2DP endpoint presence, service log counters and transport disconnect reason. Ask for exactly one Settings Connect inside that window. Do not toggle the radio or remove/re-pair during this discriminator.
3. If the VM again loses BTHBRB/BTHLE children, correlate the exact initiating action with Kernel-PnP, Bluetooth event channels, and service callbacks. Keep that separate from DeviceSetupManager Event 112.
4. Only after Connect reaches KS/service or a live ACL appears, test actual audible output, then playback stop/resume and case close/open. Obtain owner-confirmed sound; endpoint enumeration and visual meters are insufficient.
5. Implement a 1.6.x fix only after the failed boundary is identified. Build, verify rollback, and install/test only in WIN2022-CODEX. Publish source, sanitized traces, and limitations on PR #7.

## Evidence links

- `REPORT-PAIR-RESET-VS-CONNECT-20261217.md` — source and read-only state comparison; its pairing attribution is superseded by the PnP bus evidence above.
- `TRACE-OPPO-POST-FAILED-CONNECT-20261217.jsonl` — short sanitized read-only sample.
- `BUILD-1.6.0.21-DIAGNOSTIC.json`, build logs and VM traces — candidate build/runtime evidence in this directory.

## 2026-12-17 13:15 +03 — resumed read-only state

The owner reports both OPPO earbuds are currently in the closed case. Read-only inspection of WIN2022-CODEX confirms `oa2dpsvc` Running; installed OpenA2DP transport and render PnP driver versions are both 1.6.0.21. OPPO Bluetooth, OpenA2DP transport, and OpenA2DP MEDIA nodes are Present/OK, but no OpenA2DP or OPPO node is enumerated under Core Audio class `AudioEndpoint`. The service log remains 200,185 bytes and last changed at 11:43:12.803 (+03). No Bluetooth, service, driver, pairing, or playback action occurred in this snapshot. The endpoint absence means this snapshot cannot validate sound or Settings-to-KS routing.

The isolated service-only 1.6.0.22 candidate is in PR #7; it has not been installed. It was built in a separate guest staging directory and does not alter the installed 1.6.0.21 packages. Preserve the current rollback point, do not make any change on AS-KRM-WS, and do not interpret present/OK PnP nodes or Settings labels as audible output.

## 2026-12-17 12:25–12:27 +02 — reproduced Settings Connect failure with event-log instrumentation

The owner reported the earbuds outside the case and lying next to it, then clicked Settings **Connect** once during a bounded 40-second read-only window. Settings returned to the same paired/retry-error state the owner says occurs routinely. Bluetooth Policy Operational was enabled for this attempt only (its prior state was disabled), started from an empty log, and restored to disabled after the observation. Result: 0 Policy events and 0 Bluetooth/Kernel-PnP/UserPnp System events in the window. Bluetooth API afterward: `fConnected=false`, `remembered=true`, `authenticated=true`; present OPPO/OpenA2DP AudioEndpoint count 0. `oa2dpsvc` remained Running and its log had not changed since 10:43:12 guest local time; last BtAudio snapshot showed no GET reconnect/disconnect, queue, or action. This is consistent with the owner's repeated failure, but still does not identify the pre-KS/Settings/stack boundary. The absence of events is a limit of this channel capture, not proof that the Bluetooth stack emitted none. No pairing, driver, service, adapter, or physical-host state was changed. Details: `TRACE-OPPO-SETTINGS-CONNECT-POLICY-20261217-R2.md`.

Next useful test must collect BTHPORT raw-HCI/L2CAP payload events and a precise click marker in the same active window, with the earbuds confirmed awake. Do not ask for another button press until that capture is fully armed; do not combine it with a direct KS reconnect.

The combined recorder is now ready: a 3-second idle smoke on WIN2022-CODEX using `logman -pf` confirmed the two-provider session active, stopped cleanly, decoded two session headers with 0 lost events, and left no active session. The lack of payload in an idle smoke is expected. See `TRACE-OPPO-ETW-SMOKE-20261217.md` and `ETW-PROVIDERS-OPPO-HCI-POLICY.txt`. The prior Settings click already happened before this recorder was ready, so no second click has been requested yet.

The guest also contains historical positive-control ETL `C:\A2DP-Research\DotCase-d3f981d2.etl`. Re-decoding it with current `tracerpt` produced 1 BTH-BTHPORT EventID 244 and 2 Bluetooth-Policy EventID 10 records, plus two session headers; 0 events were lost. The owner now reports the earbuds inside the case. No further action is requested until the next live trace is fully prepared. Sanitized evidence and the outcome gate are in `ETW-POSITIVE-CONTROL-OPPO-BTH-20261217.md`; raw ETL/XML remain on the guest because they contain identity-bearing data.

## 2026-12-17 10:44 UTC — owner put the earbuds away

The owner reports the earbuds have been put into the closed case. No new Settings action or VM change was made from this report. Treat the latest Bluetooth/endpoint/service state above as the last measured VM snapshot; do not infer a fresh guest state from the physical case update. Next live discriminator remains one marked Settings Connect during an active, loss-free BTHPORT raw-HCI + Bluetooth Policy capture after the owner confirms the earbuds are awake. The positive-control ETL and interpretation gate are ready; no additional physical action is requested now.

## 2026-12-17 13:45 +03 — read-only VM revalidation

After the owner again reported the earbuds inside the case, a read-only WinRM snapshot of WIN2022-CODEX found `oa2dpsvc` Running; transport and render drivers both 1.6.0.21; OPPO, Generic Bluetooth Adapter, OpenA2DP transport, and MEDIA PnP nodes Present/OK; matching present Core Audio endpoints=0; active DotOPPO/DotCase ETW sessions=0; service-log last write remained 11:43:12 +03. This is consistent with a paired-but-not-connected case-state, but the snapshot did not query a fresh ACL bit and must not be presented as a new ACL measurement. No driver, service, adapter, pairing, or playback changes were made. The failed Settings-click boundary remains unmeasured until the buds are awake and the prepared capture is active.

At 10:49 UTC, an additional read-only `oa2dpctl status` query reported `connecting`, with 0 Hz, 0 channels, 0 bits, and 0 kbit/s. This is control-plane status, not evidence of an open Bluetooth audio channel or audible sound. The installed `oa2dpctl.exe` is available at `C:\Program Files\OpenA2DP\oa2dpctl.exe` in the guest for the next synchronized sample.

## 2026-12-17 13:58 +03 — auxiliary sampler did not produce a sample

Attempted to run the existing `Trace-SettingsBluetoothAudio.ps1` for a 10-second, read-only sampler smoke in the guest. It did not finish within about 100 seconds and produced no `events.jsonl`; the run was interrupted. Follow-up revalidation found no DotOPPO/DotCase ETW session, `oa2dpsvc` still Running, the test output directory empty, and the service log unchanged since 11:43:12 +03. No button, pairing, adapter, service, or driver action occurred. Exact point of the sampler hang is unproven. Do not use this helper as the synchronized state sampler until repaired; collect the needed Bluetooth/endpoint/log fields using bounded independent commands alongside the ETW capture instead.

## 2026-12-17 11:01 UTC — isolated sampler primitives

To narrow the stalled combined helper, each read-only primitive was measured separately in WIN2022-CODEX: `BluetoothGetDeviceInfo` returned in 19 ms with API success, ACL false, and remembered/authenticated flags truthy; Core Audio endpoint enumeration returned `Absent` in 19 ms; service/process queries took 516/38 ms; `oa2dpctl status` took 65 ms and reported `connecting`, 0 Hz, 0 channels, 0 bits; reading the service-log tail took 7 ms. This rules out these individual calls as a slow blocking operation in the observed state, but does not identify which composition/initialization step stalled in `Trace-SettingsBluetoothAudio.ps1`. The combined helper remains excluded; use these bounded individual checks around the ETW window.

## 2026-12-17 14:20 +03 — transport-aware closed-case baseline and capture readiness

The owner reports both earbuds in the closed case. A bounded, read-only 10-second guest sample collected 8 successful Bluetooth API polls: ACL remained false, the device remained remembered/authenticated, `oa2dpsvc` was Running, and no Core Audio render endpoint existed. With the installed `oa2dpctl.exe` supplied explicitly, every sampled control-plane status was `connecting` at 0 Hz, 0 channels, 0 bits, and 0 kbit/s. This is not an established media channel. The sanitized trace and report are `oppo-idle-in-case-with-transport-20261217.jsonl` and `REPORT-OPPO-IDLE-TRANSPORT-BASELINE-20261217.md`.

The guest's historical ETL remains a valid positive control (BTHPORT Event 244 and Bluetooth Policy Event 10 payloads). A fresh BTHPORT + Policy session was armed, but no owner physical action was received during that window. It was stopped; its ETL decoded to the two session headers only. Therefore this fresh trace provides no new connection evidence and no inference about the earbuds. No Bluetooth, PnP, pairing, service, driver, or physical-host state was changed.

The repaired sampler now locates `oa2dpctl.exe` under `%ProgramFiles%\OpenA2DP` if no explicit path is passed, excludes raw service-log text, and redacts the device address. Synthetic JSONL validation passes. For the next live test, arm the validated providers and sampler first, then ask the owner to remove/wear the buds without pressing Settings Connect; inspect whether wake generates a positive payload/ACL. Only after a positive event should one marked Settings Connect be attempted. Preserve 1.6.0.21 in the VM until the Settings/stack boundary is measured; do not change AS-KRM-WS.

## 2026-12-17 14:31 +03 — verified installed service and default sampler path

A fresh read-only process query confirmed the running service executable is `C:\Program Files\OpenA2DP\1.6.0\oa2dpsvc.exe`, 393,728 bytes, SHA-256 `1CA1BB6B307CF231F3628D693EB13F3E221B4C1C01C0A09ACCFFFE5DF34B0BD1`, matching the 1.6.0.21 diagnostic package manifest. The service log's latest snapshot is still from 11:43:12 +03: topology saw two `BASICSUPPORT` requests only; reconnect/disconnect requests, accepted/rejected queue actions, and consumed actions remain zero. This does not establish what happened in unmarked Settings clicks, but confirms the service has observed no Connect/Disconnect action since that snapshot.

The updated sampler was deployed to the guest and run for 10 seconds without an explicit `oa2dpctl` path. It resolved `%ProgramFiles%\OpenA2DP\oa2dpctl.exe` in 7/7 samples, returned `connecting` at 0 Hz/0 channels/0 bit/s, and independently showed Bluetooth ACL false, endpoint absent, service Running. This verifies the corrected sampler path; the fresh trace is only an idle baseline.

The previous bounded BTHPORT/Policy attempt was fully stopped and decoded to two EventID 0 headers only. It is not a failed Bluetooth connection test because no owner action was confirmed in that window. The historical ETL remains the positive payload control. No Bluetooth, driver, service, pairing, or physical-host state was modified.

## 2026-12-17 — one-shot reconnect property boundary

The current service log contains two topology property probes with `verb=0x00000200` (`KSPROPERTY_TYPE_BASICSUPPORT`), zero reconnect/disconnect counts, zero queue accept/reject, and zero consumed actions. The installed wave/topology handlers answer BASICSUPPORT without queuing; only a GET with no payload queues a one-shot action. This agrees with Microsoft's documented filter-targeted GET contract. Therefore the recorded probes are capability discovery, not a Connect request. Do not make BASICSUPPORT queue a connection; that could trigger retries during enumeration, including with earbuds in their case. The Settings route still needs a live awake-peer trace; no runtime patch is justified from these probes. Details: `AUDIT-ONESHOT-RECONNECT-GET-20261217.md`.

## 2026-12-17 14:41 +03 — corrected stale PnP endpoint count

A read-only 10-second snapshot resolved an apparent endpoint count discrepancy. `Get-PnpDevice -Class AudioEndpoint` returned one Russian-named OPPO node, but its PnP `Status=Unknown` and `DEVPKEY_Device_IsPresent=false`. Core Audio render endpoint enumeration returned `Absent`; Bluetooth ACL remained false in all 7 samples; `oa2dpctl` remained `connecting` with 0 Hz, channels, bits, and bitrate. The earlier PnP count must not be called a live audio endpoint. The stale PnP node may be relevant to the owner's phantom-device hypothesis, but this snapshot does not prove Settings selected it or caused the failure. Sanitized trace and correction: `oppo-stale-pnp-no-live-endpoint-20261217.jsonl`, `REPORT-STALE-OPPO-ENDPOINT-20261217.md`.

## 2026-12-17 15:01 +03 — latest no-action runtime snapshot

Read-only revalidation found `oa2dpsvc` Running; present OPPO Bluetooth, Generic Bluetooth Adapter, and OpenA2DP transport nodes were `OK`. `oa2dpctl status` remained `connecting` at 0 Hz, 0 channels, 0 bits, and 0 kbit/s. No matching present Core Audio AudioEndpoint was enumerated. The service log still had its last write at 11:43:12.803 +03, with the last route snapshot showing no reconnect/disconnect request and no queued/taken action. No DotOPPO/DotCase ETW session remained active. This does not include a fresh Bluetooth ACL query, does not prove a Settings route, and cannot validate audible output. No Bluetooth, service, driver, pairing, playback, or physical-host change occurred.

The installed service remains the 1.6.0.21 image (393,728 bytes, SHA-256 `1CA1BB6B307CF231F3628D693EB13F3E221B4C1C01C0A09ACCFFFE5DF34B0BD1`). The per-device `HKLM\SOFTWARE\OpenA2DP\Devices` preference key is absent, so the uninstalled 1.6.0.22 persistence candidate has not armed a preference in this VM. A source defect in that candidate's handling of a stored zero was fixed and built separately; see `REPORT-CONNECTION-PREFERENCE-ZERO-FIX-20261217.md`. The fix is not evidence for the 1.6.0.21 runtime failure.

## 2026-12-17 12:07 UTC — owner reports earbuds put away

The owner reports the earbuds are back in the closed case. This is an owner-reported physical state only; no new guest query, ETW capture, Bluetooth action, playback action, driver/service change, pairing change, or physical-host access occurred at this point. The last measured guest snapshot remains the 15:01 +03 checkpoint above (service 1.6.0.21, `connecting` with no live render endpoint, no active DotOPPO/DotCase trace). Do not treat the case update as a fresh ACL or VM measurement. Wait to arm the next capture until the owner later confirms the earbuds are awake; first confirm the positive-payload capture is active, then request one defined trigger.

## 2026-12-17 15:11–15:12 +03 — fresh closed-case read-only snapshot

After the owner reported both earbuds in the closed case, a fresh read-only WinRM snapshot of WIN2022-CODEX returned Bluetooth API success with `Connected=false`, `Remembered=true`, and `Authenticated=true`. OPPO Bluetooth, Generic Bluetooth Adapter, and OpenA2DP transport PnP nodes were present/OK. The OPPO AudioEndpoint PnP record was `Present=false`, `Status=Unknown`; direct Core Audio render endpoint enumeration returned `Absent`. `oa2dpsvc` remained Running, its log last-write time was still 11:43:12.803 +03, and no DotOPPO/DotCase ETW session was active. No Bluetooth action, UI click, pairing, playback, service/driver change, or physical-host access occurred. Sanitized record: `TRACE-OPPO-CLOSED-CASE-SNAPSHOT-20261217.json`.

This confirms that a retained paired device/PnP record can coexist with no live Bluetooth ACL and no render endpoint. It supports treating the Settings card/device inventory separately from the real audio channel and is consistent with the owner's stale/phantom endpoint concern; it does not show what Settings currently displays or test reconnection. Next discriminator remains an awake-peer capture with a verified positive Bluetooth event, followed by exactly one marked Settings Connect.

## 2026-12-17 15:19–15:20 +03 — fresh closed-case VM baseline

The owner reports both earbuds in the closed case. A fresh read-only WinRM query of WIN2022-CODEX returned Bluetooth API success (`Connected=false`, `Remembered=true`, `Authenticated=true`). Present OPPO Bluetooth, Generic Bluetooth Adapter, OpenA2DP transport, and OpenA2DP MEDIA nodes were all `OK`; the retained OPPO AudioEndpoint node was `Present=false`, `Status=Unknown`, and no present AudioEndpoint-class devices were enumerated. OpenA2DP transport and render drivers are 1.6.0.21; `oa2dpsvc` is Running and its log last write remains 11:43:12.803 +03. No device address was emitted, and no Bluetooth, pairing, Settings, playback, service, driver, or physical-host action occurred. Sanitized snapshot: `TRACE-OPPO-CLOSED-CASE-SNAPSHOT-20261217-1520.json`. This is a closed-case baseline only; it does not test wake, auto-connect, Settings Connect, or audio recovery.

## 2026-12-17 15:20 +03 — audit of current-recorder positive control

Read-only inventory and decode of four existing candidate outputs from the bounded OPPO recorder (`DotOPPO-ready-20261217-103257.etl`, `case-to-ear.etl`, `DotOPPO-Smoke20261217A.etl`, and `DotOPPO-Wake20261217A.etl`) found two EventID 0 session headers and zero payload events in each. Thus there is no available non-invasive positive control for the current recorder; the 2026-12-15 historical `DotCase-d3f981d2.etl` demonstrates previous provider/decoder capability but cannot validate this recorder's fresh event generation. No capture window was launched and no Bluetooth transition or device/driver/service change was made. The exact remaining blocker is generation of one real Bluetooth event while the bounded recorder is verified active; with the buds in the closed case, no such transition was available. Record and criterion: `ETW-POSITIVE-CONTROL-OPPO-BTH-20261217.md`.

## 2026-12-17 — source-history lead on missing Core Audio endpoint

Static git history shows `DEVPKEY_Device_PresenceNotForDevice=TRUE` was introduced in 1.6.0.15 by `ac87168efb983af35ae534b8111990644cecaf21`, subject: “keep render control available without counting PDO as headset presence.” The callback reapplies the hint on each render PDO hardware prepare. This connects the code to the observed split (KS/PnP present while Core Audio endpoint is not present), but does not prove causation; public docs found so far do not specify its AudioEndpointBuilder semantics. Keep this as an A/B variable, not a fix. After ETW has a verified Bluetooth payload, compare a 1.6.x VM build with and without only this hint, and correlate Core Audio endpoint presence plus the Settings one-shot property counter. Do not change this flag or install a candidate before that gate. Details: `AUDIOENDPOINT-STATE-20261217.md`.

## 2026-12-17 — static audit of recorder implementation

A read-only source audit of `research/tools/Trace-BluetoothEtwBounded.ps1` found no obvious explanation for the header-only outputs: it uses the validated `-pf` provider-list path, confirms the session is active, guarantees stop/absence checks, decodes via `tracerpt`, and separately reports payload records (EventID != 0). Its provider list matches the GUIDs/masks used by the successful idle smoke. This confirms recorder setup mechanics, not that a real Bluetooth transition would produce payload. No ETW session or Bluetooth operation was started. The buds remain reported in the closed case; the positive-event gate still requires a natural wake transition during a verified active capture.

## 2026-12-17 — historical endpoint churn correlated with PnP lifecycle

Reused and normalized the existing read-only Audio Operational Event 65 summary from the endpoint-analysis branch. It records 51 endpoint state changes (5 Active, 24 NotPresent, 22 Unplugged) and a 14-event NotPresent/Unplugged burst aligned within two seconds to Bluetooth-profile then OpenA2DP render PnP configuration/start events under 1.6.0.21. Source review maps the order through BTHENUM session removal/arrival, render-child prepare/release, audio filter start/stop, and jack state updates. This is temporal/source-path correlation only; the earlier user action was not marked, so it does not prove what initiated the churn. Sanitized summary and limits are in `AUDIOENDPOINT-STATE-20261217.md` and `TRACE-AUDIO-ENDPOINT-STATE65-20261217.json`. The newer positive Bluetooth payload gate remains in force before another Settings Connect; no one-shot action is appropriate while the buds sleep in the case.

## 2026-12-17 — code-derived reconnect retry envelope

Static review of exact 1.6.0.21 source commit `d51283c` found a 5-second reconnect poll and 15-second overlapped L2CAP-open timeout. Fast failures could produce about 12 tries/minute; full timeout waits could lead to about 4/minute plus cancellation latency, because the poll deadline expires during the blocking open. There is no max attempt count or backoff after accepted Connect intent. A consumed manual Disconnect suppresses retries. This is a source-derived envelope, not a VM rate/load measurement; the 1.6.0.22 persisted-intent candidate is uninstalled. Details and limits: `REPORT-RECONNECT-RETRY-ENVELOPE-20261217.md`. No service/driver/Bluetooth operation occurred.

## 2026-12-17 — PCM underrun does not itself end the profile session

Reviewed the current published candidate's PCM data path. `Oa2dpRingRead` returns success with zero bytes when the ring has fewer frames than requested; service `read_pcm` maps that to `0` and `stream_loop` retries after a short sleep. An IOCTL failure/partial frame instead logs `PCM read failed; ending session without using stale memory`, posts `DeviceGone`, and stops the worker. This source-derived distinction is now in `STATIC-RECONNECT-PLAYBACK-AUDIT-20261217.md`; it narrows how the next awake audio trace should interpret silence versus session loss, but does not identify the user's runtime failure. No code, driver, service, VM state, Bluetooth state, or pairing was changed.

Added optional Win32 error reporting to `AudioEndpoint::read_pcm` and logged the numeric IOCTL/partial-transfer error plus requested frame count before the unchanged `DeviceGone` path. The isolated Zig 0.15.2 service build succeeded (all translation units compiled and linked; `git diff --check` passed). Diagnostic candidate `build-zig-service/oa2dpsvc.exe`: 590,336 bytes, SHA-256 `BE12BA65A9ECD46A9B7156507B482F8221EE56F7F5FE454DD224D5BC6D31061C`; SBC DLL hash `49EF9208988FC72E5A8CB29C8A63FA10B281D089D338A9A7496878F77001FA21`. This is not an MSVC/WDK release package and remains uninstalled. Full build/runtime limits: `REPORT-PCM-READ-ERROR-DIAGNOSTIC-CANDIDATE-20261217.md`.

## 2026-12-17 — current executor cannot authenticate to guest

Read-only revalidation from the current executor found the WinRM TCP endpoint reachable, but ambient Negotiate `Test-WSMan` returned Access Denied (Win32 code 5). The owner-profile DPAPI credential import is already documented as failing in this executor context; it was not retried. No PSSession or guest command was run, so this does not refresh the VM state. The built diagnostic service remains local and uninstalled; obtaining an authorized guest session or an explicitly permitted VM-console route is required before runtime validation. No physical-host operation occurred.

## 2026-12-17 18:55 +03 — post-reboot authoritative snapshot

Read-only guest inspection confirmed a restart at 16:57 guest time following System event 41 / WER event 1001, bugcheck 0xD1. The screenshot's properties refer to the Bluetooth transport driver: transport remains 1.6.0.21; the audio render MEDIA driver is 1.6.0.23. Both services are running, and no later WER bugcheck was found after the .23 audio installation. Current OPPO Bluetooth, OpenA2DP transport, and render MEDIA nodes are present/OK, while the retained Core Audio endpoint is absent (`Present=False`, `Status=Unknown`). The render node still has `PresenceNotForDevice=True`; the current branch source does not write/clear this property. It is a candidate stale persisted value, not a proven cause. At 18:38, Kernel-PnP configured and started the .23 render node while the service logged a PnP query-remove/session teardown; the initiating action is unknown and the later endpoint snapshot remains absent. No pairing, radio, playback, service/driver, or physical-host operation occurred. Full sanitized record and limits: `POST-REBOOT-STATE-AND-ENDPOINT-20261217.md`.

## 2026-12-17 — endpoint-state event decode and capture readiness

Decoded the guest Audio/Operational Event 65 records in the PnP setup window: 12 events from 18:38:24–18:38:25, ten state 4 (`DEVICE_STATE_NOTPRESENT`) and two state 8 (`DEVICE_STATE_UNPLUGGED`), with no Active state. This coincides with Kernel-PnP render-child configuration/start and the service PnP query-remove/session teardown. It strengthens the finding of endpoint churn, but does not isolate cause. Read-only preflight found no active DotOPPO/DotCase ETW sessions; synchronized Bluetooth capture and state sampler are staged and hash-checked. No new capture was started while the buds remain reported in the closed case. See `POST-REBOOT-STATE-AND-ENDPOINT-20261217.md`.

## 2026-12-17 — A/B transport package revalidated

Read-only verification recovered the signed 1.6.0.22 transport candidate, intended to set `PresenceNotForDevice` false, plus its .21 transport rollback. SYS membership verifies against the signed CAT. Current audio .23 remains installed; do not use the .22 audio package because it predates the nonpaged topology callback repair. The candidate has not been installed; the previously documented Bluetooth-event capture gate remains before its A/B. Hashes and package path are in `POST-REBOOT-STATE-AND-ENDPOINT-20261217.md` and the original build/signing evidence remains in `PRESENCE-HINT-AB-CANDIDATE-1622.md`.

## 2026-12-17 — owner-confirmed case cycle and corrected endpoint state

The owner confirmed that both buds were closed in the case for about five seconds and then removed/worn during the active 90-second BTHPORT/Policy capture. The trace cleanly stopped but contained only two session-header records (EventID 0), no Bluetooth payload, and no lost events. A read-only post-wake snapshot still showed ACL disconnected, pairing retained, service running, and zero BtAudio property/action counters. The corrected MMDevice sampler then took 11 read-only samples over 10 seconds and found the actual OpenA2DP render endpoint in native `Unplugged` state in every sample (not Active, not Absent). The former `Absent` field was caused by a stale hard-coded endpoint GUID and is superseded. Full sanitized interpretation and limitations: `WAKE-ENDPOINT-SAMPLER-20261217.md`. The sampler synthetic checks pass on PowerShell 7 and Windows PowerShell 5.1; no driver/service/Bluetooth changes occurred and AS-KRM-WS remains untouched. Do not request another Connect until a capture records a real BTHPORT or Bluetooth Policy payload.
