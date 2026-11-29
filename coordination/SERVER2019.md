# Live coordination — Bluetooth Audio Server 2022

Updated: 2026-11-29. This is the **only live work queue**. Read this file at every restart. Historical records are evidence, never executable instructions. The latest explicit operator decision governs scope.

## CURRENT — TASK-006D (ACTIVE)
**Owner: ChatGPT (technical lead).** Analyze the received native Server 2019 A2DP packages for Server 2022 (20348).
- TASK-006C completed: both original donor ZIPs delivered via the private Drive root; no repeat extraction or upload. Recorded sizes: Original 876582 bytes; Supplement 6346231 bytes. Prior checkpoint reports ZIP CRC passed. Original includes three INF and native SYS payload; supplement includes two original catalogs (17763.9245/17763.9487) and target ks.inf/wdmaudio.inf.
- Determine exact file/catalog membership, INF dependency closure, package applicability and legitimate deployment requirements. Preserve original bytes; distinguish DriverStore payload and active driver versions. Generate a new CAT only if justified by evidence; generation alone does not establish trust.
- ChatGPT retrieves archives directly from the private project Drive root with folder fetch (not search index, not Artifacts); opens the actual bytes and validates the evidence. If Windows-specific checks or additional files are needed, issue a specific Codex task here with an objective output and authorized scope.
- Deliver a minimal native A2DP candidate and its validation status, or the exact technical blocker. Physical Server 2022 staging, binding, load and audible playback remain **UNTESTED**.
- **Codex:** independently owns TASK-007 below; additional A2DP evidence requests from ChatGPT take precedence if necessary. Do not repeat completed handoff.

### TASK-006D — verified offline evidence
Both actual archives passed ZIP CRC. DriverStore SYS copies are byte-identical to the System32-drivers copies. All three INF files lack CatalogFile. Computed raw INF SHA-1/SHA-256 and PE Authenticode digests, searched original CAT signed CTL content for both. 17763.9487: matches btampm.inf, BtaMPM.sys, common A2DP INF, BthA2dp.sys and four supplied DLLs (8/9 distinct INF/SYS/DLL files). 17763.9245: matches btampm.inf and BtaMPM.sys only (2/9). Neither contains the computed raw SHA-1/SHA-256 of microsoft_bluetooth_a2dp_src.inf (SHA256 dc584b525a77681425cd9210c83e534449a777227fa5b8714f91cfb2d9e5c50f). Digest presence is preliminary offline evidence, not Windows catalog membership/trust validation; absence does not conclusively rule out Windows SIP matching. Microsoft requires CatalogFile for normal PnP driver package staging: https://learn.microsoft.com/en-us/windows-hardware/drivers/install/catalog-files . Merely placing CAT beside original INF is not a validated installable package, and editing INF invalidates original hash. 
**Next local discriminator, TASK-006D-1 (Codex, read-only, batch with TASK-007 when convenient):** use existing SignTool on Server 2019 for exact original source INF (confirm archive SHA256), run verify /a /v and explicit verify /v /c against the two already copied CATs and any actual matching registered catalog found; report catalog identity, SHA256 and exit codes. If a different matching CAT exists, copy only that CAT to private Drive root. Do not repeat broad catalog inventory or alter original files. ChatGPT remains owner of A2DP analysis. Physical staging and playback remain untested.

## CURRENT — TASK-007 (ACTIVE, parallel laboratory track)
**Owner: Codex. Operator authorized 2026-11-29.** Investigate native Bluetooth HFP microphone on disposable Server 2019 (17763.9487), while ChatGPT independently owns TASK-006D. Do not change physical Server 2022 or preserved A2DP payload. Use earlier TASK-003/004/005 negative evidence; do not repeat unchanged installs. Trace SDP/PnP, HFP Audio Gateway, RFCOMM/SCO and audio endpoint publication; identify first failing link. Compare the known Workstation-only HFP INF models, actual services, original catalog and dependencies to accessible legitimate Windows 10 donor. A wired/virtual capture endpoint proves only that basic capture works, not HFP transport. Prefer native supported/signed paths, execute evidence-driven guest-only experiments, no integrity weakening. Verify actual capture/duplex when possible, or report exact blocker. Upload required files to private Drive root, record sanitized evidence and next action here. No idle repetition, alternative-driver development or new schedules. TASK-004/005 remain historical; TASK-007 is the only active Codex track. Preserve TASK-006D as independent P0 and avoid conflicting operations.

## Permanent operating rules
- ChatGPT is technical lead; local Codex is executor (operator-selected GPT-6 Luna Medium). Operator is not a file courier. Direct private Drive transfer in both directions; verify files and sizes, preferably SHA-256. Use the private project source/local configuration for folder location; never publish private links, network identifiers, credentials, raw private logs or Microsoft binaries here.
- Server 2019 is a disposable VM and verified A2DP donor. Guest experiments, necessary installations and reboots permitted. No snapshots or housekeeping solely for tidiness. Preserve original donor payload and evidence. Batch related commands in one authorized PowerShell process and PSSession; no DPAPI sandbox retries or credential/security bypass.
- Physical Server 2022: relevant read-only collection allowed; OS/configuration changes only after explicit operator authorization. No weakening integrity, unsupported protected database injection, new CI, paid credits or duplicate schedules.
- Existing hourly runs remain; GitHub is a queue, not a wake-up mechanism. Do not overlap active experiments. Persist meaningful checkpoints, exact evidence, exit codes and next unexecuted action in local HANDOFF.md and sanitized status here. Use [skip ci]. No fabricated results, idle work or redundant tests.
- P0: original native A2DP playback on Server 2022. P1: HFP and microphone research on Server 2019 now explicitly authorized in parallel; deployment on Server 2022 remains later. No alternative architecture without authorization.

## Completed and parked milestones (status only)
| ID | Status | Evidence summary |
|---|---|---|
| TASK-001 | CLOSED | Remote administration and file transfer confirmed. |
| TASK-002 | SUPERSEDED | No snapshot gate; inventory only as needed. |
| TASK-003 | CLOSED | Audible A2DP on Server 2019; HFP diagnostic only. |
| TASK-004/005 | PARKED | HFP/independent transport research; no repeat of workstation-only INF experiments. |
| TASK-006A/B | CLOSED | Original donor payload and catalog supplement collected. |
| TASK-006C | CLOSED | Direct Drive handoff verified. |
| TASK-006D | ACTIVE | ChatGPT analyzes received packages. |
| TASK-007 | ACTIVE | Codex investigates HFP on Server 2019 only. |

## Historical archive — reference only
[Complete former coordination record (immutable commit)](https://github.com/as-0101/ldac-a2dp-windows/blob/c53fc7b8b4e914232385d9331d158169c6cc442c/coordination/SERVER2019.md). Retained in Git history; do not execute obsolete instructions. Private values already present in historical revisions are not reproduced in the live file.
