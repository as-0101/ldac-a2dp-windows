# Bluetooth ETW positive control for the OPPO reconnect capture

Date: 2026-12-17. All inspection was read-only on `WIN2022-CODEX`.

## Historical positive control, re-decoded on the current guest

The VM retains the raw, identity-bearing ETL `C:\A2DP-Research\DotCase-d3f981d2.etl` from a controlled failed reconnect on 2026-12-15. It was decoded again with the VM's current `tracerpt`:

- ETL size: 196,608 bytes.
- 5 decoded records total: 2 ETW session headers (EventID 0), 1 `Microsoft-Windows-BTH-BTHPORT` EventID 244, and 2 `Microsoft-Windows-Bluetooth-Policy` EventID 10 records.
- Lost events: 0.
- Earlier analysis of this trace found Event 244 on the OpenA2DP → Bluetooth enumerator → BTHPORT path, and Policy Event 10 records for failed remote connection attempts. This confirms the relevant registered provider/event metadata has produced useful Bluetooth payload records on this exact VM before.
- The raw ETL and decoded XML remain only on the VM because their payload includes device-identifying data. This report publishes only sanitized provider names, event IDs, counts, and loss count.

## Relation to the current recorder

The newly validated `logman -pf` file enables the same BTHPORT raw-HCI/L2CAP mask (`0xE000000000000000`, level `0xff`) and the same Bluetooth Policy provider (all keywords, level `0xff`). Its 3-second idle smoke started and stopped cleanly with 0 lost events but produced only the expected two session headers. That smoke confirms session lifecycle, not that a Settings action will produce payload.

The historical ETL is the positive control for event generation and decoding; the current `-pf` session is only known to be armed and loss-free so far. Before using another owner click as evidence, start that exact `-pf` capture and confirm it is active. Then issue one Settings Connect with the buds confirmed awake/worn and require a payload event in the resulting ETL before interpreting the trace. Keep user action marker, ACL, PnP endpoint state, BtAudio counters, and ETW in the same time window. Do not issue a direct KS action in that run.

## Interpretation gate

- A logged HCI/Policy attempt with no ACL success points to the Windows Bluetooth/VM transport/peer response path; do not patch the A2DP codec for that result.
- ACL success without an OpenA2DP BtAudio action or render endpoint points to the Windows Settings/PnP/KS handoff; investigate that boundary before changing the stream engine.
- A BtAudio action reaching the service followed by an L2CAP/AVDTP failure is the first outcome that justifies a targeted OpenA2DP reconnect/transport patch.
- A live profile and endpoint with no audible playback belongs to the separate PCM/AVDTP playback-recovery path and requires an owner sound check.

The buds are currently reported inside the closed case. No additional user action is requested until the next trace is fully prepared.

## Re-check of existing captures from the bounded recorder — 2026-12-17 15:20 +03

Without starting a new ETW window or touching Bluetooth, the existing bounded-recorder candidate files in the guest were decoded with `tracerpt` into a temporary directory. Each decoded successfully but contained only two EventID 0 session headers and zero payload records:

- `DotOPPO-ready-20261217-103257.etl` — 8,192 bytes.
- `case-to-ear.etl` — 8,192 bytes.
- `DotOPPO-Smoke20261217A.etl` — 8,192 bytes.
- `DotOPPO-Wake20261217A.etl` — 8,192 bytes.

Therefore there is no already available non-invasive positive control showing that the current bounded recorder produces a BTHPORT or Bluetooth Policy payload event. The historical `DotCase-d3f981d2.etl` remains a positive control for prior provider/decoder capability only; it does not validate a fresh event from this recorder. No ETW session was started, no Bluetooth action was issued, and no driver, service, settings, or pairing state was changed.

**Blocker / next discriminator:** producing an actual BTHPORT/Policy event requires a real Bluetooth transition (such as waking the peer / attempting its native connection) while a verified capture is active. The earbuds are currently reported in their closed case, and this pass did not create that transition. Do not repeat the empty capture or treat headers as event evidence. When the owner is ready to wake the buds, first verify an existing capture is active, then collect one marked natural wake transition and require a nonzero payload record before any Settings Connect click.

## 2026-12-17 — static audit of the bounded recorder

Read-only inspection of the checked-in `research/tools/Trace-BluetoothEtwBounded.ps1` and its provider list confirms that the recorder uses `logman create trace ... -pf`, checks that the session appears in `logman query -ets`, stops it in a `finally` path, verifies the session is gone, decodes with `tracerpt`, counts event records by provider/EventID, and reports nonzero EventID records separately from session headers. The list matches the two provider GUIDs and masks used by the validated VM smoke. No static mismatch was found that explains the prior header-only ETLs. This audit validates recorder configuration/flow only; it does not prove the providers emit payload for a Bluetooth transition on demand. No capture or Bluetooth action was started.

The blocker is unchanged: a real transition must occur during an already verified active trace. The buds are reported in the closed case, so no transition was initiated in this audit. Next run remains a marked natural wake event with payload required before interpreting a later Settings Connect result.

## 2026-12-17 — host-side ETL retrieval route check

One bounded read-only check tested whether the existing guest ETLs can be compared from the research host without another capture:

- SMB TCP 445 to `WIN2022-CODEX` (`192.168.0.180`) failed; `\\192.168.0.180\C$\A2DP-Research` could not be opened. This establishes that the administrative share is unavailable from this executor, not that the guest files are absent.
- A host-side search of `C:\A2DP-Research` and both available OPPO worktrees found only two unrelated legacy VM-failure ETLs; neither `DotCase-d3f981d2.etl` nor any current bounded-recorder ETL is present locally.
- A separate read-only search of the registered VM's host directory `E:\#CODEX\A2DP-Research\TASK-010-evidence` found no `.etl` files alongside the VM. The guest virtual disk was not mounted or inspected, so this does not establish whether the raw traces exist inside Windows Server.
- Local `tracerpt.exe` is available; `BTETLParse.exe` is not. There were no target ETL inputs for either reader, so an independent old-vs-new decode could not be performed.

The prior guest WinRM read attempt is separately recorded as Access Denied. No credential was imported, no new ETW capture was started, and no Bluetooth, pairing, driver, service, Settings, or host configuration was changed. Resume this comparison only when an already-captured raw ETL can be read through an authorized guest session or copied to the research host.

## 2026-12-17 — VMware shared-folder route check

The VMware inventory resolves the running test VM to `E:\#CODEX\A2DP-Research\TASK-010-evidence\server2022-test-vm\A2DP-Server2022-20348.vmx`. The active VMX exists, but contains no `sharedFolder` directives. Thus this configuration provides no host-mounted shared-folder route for the guest ETLs. The VMware Workstation `vmrun.exe` binary exists locally; no guest copy operation was attempted because the current executor has no authorized guest credential/context for that path. Combined with SMB 445 being unavailable and the documented WinRM Access Denied, the existing raw ETLs remain inaccessible from this host session.
