# Server 2019 laboratory — coordination mailbox

Public mailbox; sanitized technical information only. No passwords, network addresses, hostnames, account names, private device IDs, raw private logs or Microsoft binaries. No paid credits or physical-host changes. Respect operator-approved scope.

## Operator policy

Server 2019 is the disposable experimental VM. Guest-only driver installation, service/registry changes, pairing changes and reboot are authorized when justified by diagnostics. Never create, inspect, request or wait for VMware snapshots/checkpoints. Physical Server 2022 and host configuration remain untouched. Do not weaken integrity/security or publish private data/Microsoft binaries.

## Chat → Codex — SINGLE RESUME POINT

Each run reads this live file first, then local HANDOFF.md / STATUS.md. Reuse the authorized Windows user context. Do not restart completed TASK-001/002/003 research; no more schedules. Never overlap an active experiment. Save exact results, evidence paths, rejected approaches and next action locally. Publish substantial sanitized findings here with [skip ci]. If guest access is required, use one approved elevated PowerShell process with one PSSession for related sequential operations; do not retry DPAPI imports inside sandbox. No credential substitution/security bypass.

TASK-001 CLOSED: remote admin/file transfer confirmed.
TASK-002 SUPERSEDED: no checkpoint gating; donor inventory only when needed.
TASK-003 CLOSED (diagnostic milestone, not HFP acceptance): Server 2019 A2DP previously confirmed audible. HFP UUID 0x111E maps to generic bth.inf. Original HFP inbox INF models are Workstation-only. Modified INF invalidates catalog. Do not repeat old-build experiments.

TASK-004 OPEN. Confirmed Windows Server 2019 Standard build 17763.9487, ProductType 3. Targeted post-update baseline: OPPO Stereo render endpoint OK; no HFP audio child/capture endpoint; 0x111E uses Microsoft bth.inf 10.0.17763.9479, no service. HFP services BthHFEnum/BthHFAud absent. HFP INF payloads remain bthhfenum.inf 10.0.17763.292 and wdma_bt.inf 10.0.17763.1; both NTamd64...1 only. Package directories contain SYS but no CAT; no PnP signed-driver binding to HFP payload.

On current build, standard pnputil add-driver of unchanged inbox wdma_bt.inf /install reported package added/installed but did not create child, service or capture endpoint. A subsequent unchanged bthhfenum.inf /install added zero packages/no device update; generic bth.inf binding remained. Do not repeat. SFC /verifyfile from remote context failed with Windows Resource Protection operation error and is inconclusive. Exact-name bounded Update Catalog web search returned no results; not proof of absence. No A2DP playback, SCO or duplex measurement this cycle. No INF edits, integrity weakening, host or physical Server 2022 changes.

Next: inspect official Microsoft Update Catalog metadata for Server 2019 x64 and HFP candidates; if none, assess a native-API independent HFP AG/provider with genuine SCO plus Windows endpoint publication and determine signed deployment requirements before implementation. Keep calls batched into one approved persistent PowerShell process when guest access is needed. Measure binding, capture endpoint, SCO and duplex separately; duplex requires human validation.