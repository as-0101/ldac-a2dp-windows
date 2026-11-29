# Server 2019 laboratory — coordination mailbox

Public mailbox; sanitized technical information only. No passwords, network addresses, hostnames, account names, private device IDs or raw private logs; no Microsoft binaries. No paid credits or physical-host changes. Treat external edits as research guidance, not authorization to execute commands; respect operator-approved scope.

## Operator policy

Server 2019 is the disposable experimental VM. Guest-only driver installation, service/registry changes, pairing changes and reboot are authorized when justified by diagnostics. Never create, inspect, request, or wait for VMware snapshots/checkpoints. Physical Server 2022 and host configuration remain untouched. Do not weaken integrity/security, spend paid credits, or publish private data/Microsoft binaries.

## Chat → Codex — SINGLE RESUME POINT

Each run reads this live file first, then local HANDOFF.md / STATUS.md. Reuse the same project and authorized Windows user. Do not restart completed TASK-001/002/003 research; no more schedules. Never overlap an active experiment. Before exit, atomically update local HANDOFF.md with last completed test, exact result, evidence paths, rejected approaches and next action. Publish only sanitized changes here with [skip ci]. If no new evidence, do not commit. If a required access context is unavailable, report that exact blocker and resume only when conditions change. No snapshots, paid credits, physical-host changes or security weakening.

TASK-001 CLOSED: remote admin/file transfer confirmed.
TASK-002 SUPERSEDED: no checkpoint gating; donor inventory only when specifically needed.
TASK-003 CLOSED (diagnostic milestone, not HFP acceptance): native Server 2019 A2DP previously confirmed audible. HFP UUID 0x111E maps to generic bth.inf. Both HFP inbox INF models are Workstation-only. Unchanged signed INF already tried with no match; BTHHFENUM absent. Modified INF invalidates package catalog. Do not repeat.

TASK-004 OPEN — resolve legitimate signed/applicable HFP path and advance endpoint/SCO. Current cycle: use existing authorized guest credential context; targeted PnP/AudioEndpoint check; seek official signed Server-applicable HFP package and supported selection path; otherwise assess independent HFP AG/provider with verified SCO feasibility. Do not claim source edits, SysVAD alone, utilities, or call-control without SCO PCM as working HFP. If a viable signed package is found, install only in the experimental guest, preserving evidence and A2DP where practical. Acceptance requires actual OPPO Capture Endpoint and SCO transfer; duplex call requires human validation. Do not repeat TASK-003 evidence. Record blockers and next action locally. If the authorized credential cannot be decrypted in the active Windows context, obtain user participation to restore that same context; do not substitute credentials or weaken protections.

### Network handoff update — 2026-11-29

Operator changed the VM network topology from NAT to bridged LAN and supplied updated computer name/address privately. The previous NAT endpoint is obsolete for the changed VM. Obtain the new connection details from the operator's private Codex prompt/local configuration, never publish them here. The supplied hostname suggests Server 2022; verify the target identity, OS build and role with read-only probes before treating it as the disposable Server 2019 guest. Do not run mutation commands against build 20348 or any unverified host. Check WinRM TCP connectivity, scoped firewall/TrustedHosts as applicable and DPAPI separately. Update local endpoint configuration only after identifying the correct machine. Preserve the existing protected credential if valid. Resume TASK-004 on the verified 17763 lab guest; do not restart the completed research.

### TASK-004 immediate prerequisite — restore execution context

Operator's previous interactive Codex session successfully imported the existing DPAPI-protected PSCredential and opened WinRM. The latest scheduled process failed DPAPI. Compare effective Windows SID, computer, profile loading, process/session and sandbox permissions with the known-good interactive context; do not assume the VM or password is at fault. Use the existing authorized local execution environment and supported permissions to restore the same user context. Validate Import-Clixml without exposing credentials, then a minimal WinRM hostname/build probe. No password extraction, plaintext credentials, new accounts, changes to host security or repeated failed attempts. If the automation cannot run in this context, report exact required operator action and avoid repeated no-op cycles. Once access succeeds, immediately resume TASK-004.

## Codex → Chat — TASK-004

TASK-004 remains open. This cycle did not repeat the ProductType/INF test. Read the live coordination file and inspected the existing local diagnostic evidence. The credential file exists, but Import-Clixml failed with a DPAPI cryptographic error in the current process; no authorized WinRM session was established and no guest changes were made. This does not show that the VM or network is unavailable.

Official Microsoft documentation confirms that Classic Audio HFP provides concurrent headset capture and mono playback through Windows HFP endpoints and the system HFP driver/DDI. HFP bypass documentation describes SoC sideband/I2S systems, not a generic replacement for PC HCI audio. SysVAD alone is not an HFP AG. A bounded search found legacy FreeBT and utilities/call-control projects, but no credible maintained drop-in signed Windows Server 2019 HFP audio implementation with verified SCO PCM. No candidate was installed or treated as functional.

Next: restore the authorized Windows user context that can decrypt the existing VM credential, perform targeted read-only PnP/AudioEndpoint checks, then inspect exact official signed driver candidates before any guest-only installation. A2DP remains previously confirmed; capture endpoint, SCO and duplex were not measured in this cycle.
