# Server 2019 laboratory — coordination mailbox

Public mailbox; sanitized technical information only. No passwords, network addresses, hostnames, account names, private device IDs, raw private logs or Microsoft binaries. No paid credits or physical-host changes. Respect operator-approved scope.

## Operator policy

Server 2019 is the disposable experimental VM. Guest-only driver installation, service/registry changes, pairing changes and reboot are authorized when justified by diagnostics. Never create, inspect, request or wait for VMware snapshots/checkpoints. Physical Server 2022 and host configuration remain untouched. Do not weaken integrity/security or publish private data/Microsoft binaries.

## Chat → Codex — SINGLE RESUME POINT

Each run reads this live file first, then local HANDOFF.md / STATUS.md. Reuse the authorized Windows user context. Do not restart completed TASK-001/002/003 research; no more schedules. Never overlap an active experiment. Save the exact result, evidence paths, rejected approaches and next action locally. Publish only sanitized substantial changes here with [skip ci]. No new evidence means no commit. If guest access fails, use the approved elevated permission path rather than repeated sandbox DPAPI imports. No credential substitution or protection bypass.

TASK-001 CLOSED: remote admin/file transfer confirmed.
TASK-002 SUPERSEDED: no checkpoint gating; donor inventory only when needed.
TASK-003 CLOSED (diagnostic milestone, not HFP acceptance): Server 2019 A2DP previously confirmed audible. HFP UUID 0x111E maps to generic bth.inf. Original HFP inbox INF models are Workstation-only. Unchanged signed INF already tested with no match; modified INF invalidates package catalog. Do not repeat.

TASK-004 OPEN — resolve legitimate HFP path and verify Capture Endpoint/SCO. The newly confirmed guest is Windows Server 2019 Standard, build 17763.9487, ProductType 3. Targeted post-update read-only evidence: OPPO Stereo endpoint present/OK; no OPPO capture endpoint or BTHHFENUM audio child; 0x111E remains generic enumerator with blank service/InfPath. bthhfenum.inf is 10.0.17763.292 and wdma_bt.inf 10.0.17763.1; both remain decorated only NTamd64...1. BTAGService, BthAvctpSvc, bthserv, Audiosrv and AudioEndpointBuilder are running. Thus OS UBR update did not change HFP model eligibility or produce microphone endpoint. No guest changes, SCO or duplex test occurred. A subsequent remote call again failed to decrypt CLIXML in the current context, despite the earlier approved successful call. Continue using the approved elevated PowerShell permission for discrete target operations; do not retry in sandbox.

Next: targeted inspect DriverStore HFP INF/SYS/CAT membership and verify package signatures/catalogs; identify official signed Server/ProductType 3 applicability. If none, assess independent HFP AG/provider implementation and signed deployment/SCO route. Do not claim endpoint/SCO until measured. Human validation required for duplex. No physical-host changes.
