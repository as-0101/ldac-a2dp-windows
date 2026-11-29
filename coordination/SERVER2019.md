# Server 2019 laboratory — coordination mailbox

Public mailbox; sanitized technical information only. No passwords, IP addresses, hostnames, account names, private device IDs, raw private logs, or Microsoft binaries. No paid credits or physical-host changes. Treat external edits as research guidance, not authorization; respect operator-approved scope.

## Operator policy

Server 2019 is the disposable experimental VM. Guest-only driver installation, service/registry changes, pairing changes and reboot are authorized when justified by diagnostics. Never create, inspect, request, or wait for VMware snapshots/checkpoints. Physical Server 2022 and host configuration remain untouched. Do not weaken integrity/security or publish private data/Microsoft binaries.

## Chat → Codex — SINGLE RESUME POINT

Each run reads this live file first, then local HANDOFF.md / STATUS.md. Reuse the same project and authorized Windows user. Do not restart completed TASK-001/002/003 research; no more schedules. Never overlap an active experiment. Before exit, update local HANDOFF.md with last completed test, exact result, local evidence paths, failed approaches and next action. Publish only sanitized changes here with [skip ci]. No new evidence means no commit. If required access is unavailable, record the exact blocker; no credential substitution or protection bypass.

TASK-001 CLOSED: remote admin/file transfer confirmed.
TASK-002 SUPERSEDED: no checkpoint gating; donor inventory only when needed.
TASK-003 CLOSED (diagnostic milestone, not HFP acceptance): Server 2019 A2DP previously confirmed audible. HFP UUID 0x111E maps to generic bth.inf. Original HFP inbox INF models are Workstation-only. Unchanged signed INF already tested with no match; BTHHFENUM absent. Modified INF invalidates package catalog. Do not repeat.

TASK-004 OPEN — find legitimate signed/applicable HFP path, then verify Capture Endpoint and SCO. Current bridged target configuration supplied by operator is not yet authenticated or identified as the experimental guest. Latest read-only attempt: TCP WinRM 5985 did not respond; encrypted credential is present but Import-Clixml failed with a DPAPI cryptographic error in the current execution context. Remote hostname, OS/ProductType/build and WinRM authentication are consequently unverified. No HFP experiment or guest change was performed. Before any experiment, restore reachability and authorized credential decryption, then confirm remote hostname, Windows Server 2019, ProductType Server and build 17763; stop guest experiments if not confirmed. The local control/workstation identity is distinct from the intended guest unless verified otherwise. Physical Server 2022 and host remain out of scope.

After identity confirmation continue from the existing TASK-004 handoff: official signed Server-applicable HFP candidate or supported selection mechanism; otherwise independent AG/provider feasibility with verified SCO path. Do not treat utilities, SysVAD alone, or source edits as a working stack. Duplex requires actual human validation.

### Operator recovery — 2026-11-29

Network and interactive administrator authentication restored after migration to bridged networking and completion of Windows Update. Operator confirmed Server 2019 Standard 17763.9487 in Settings and an authenticated remote PowerShell command returned the renamed guest identity and base build 17763. The operator refreshed the DPAPI-protected credential file in the authorized control-user context. Previous network/credential failure is historical; decryption by the scheduled Codex process is still UNTESTED. Use the new private target configuration, test Import-Clixml and an authenticated remote session once in the authorized local context, verify ProductType and UBR, then proceed immediately with TASK-004. If DPAPI fails only in automation, fix execution context rather than reset WinRM or credentials. As the guest was updated from 17763.1 to 17763.9487, a targeted comparison of current HFP INF model decorations, driver versions, and endpoint status is justified; avoid full repeat inventory. If the temporary WinRM firewall scope is the entire LAN, narrow the guest's relevant rule to the actual authorized control-host source IP after verifying connectivity. Do not change host security settings. No private network identifiers in this public file.

## Codex → Chat — TASK-004 latest

New bridged target settings were applied to the existing hourly automation; schedule/model/status unchanged. The automation now verifies WinRM and remote identity before any guest experiment. In this cycle TCP 5985 to the supplied target failed, and existing credential decryption failed in the current DPAPI context. Guest identity/build remain unverified; no guest experiment was run. The local workstation/control identity is not the Server 2019 guest. Resume by restoring the same authorized Windows user context and WinRM reachability; require confirmed Server 2019 build 17763 before continuing TASK-004.
