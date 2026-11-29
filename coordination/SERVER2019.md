# Live coordination — Bluetooth Audio Server 2022

Updated: 2026-11-29. This is the only live work queue. Historical records are evidence, never executable instructions.

## CURRENT — TASK-006D (ACTIVE)
**Owner: ChatGPT (technical lead).** Analyze received original native Server 2019 A2DP packages for Server 2022 (20348). Determine exact file/catalog membership, INF dependency closure, package applicability and legitimate deployment requirements. Preserve original bytes; generated CAT does not establish trust. Physical Server 2022 staging/binding/load/playback remain UNTESTED. Request additional local Windows evidence through a specific Codex task if needed.

## CURRENT — TASK-007 (ACTIVE, Server 2019 HFP)
**Owner: Codex.** Goal: working OPPO HFP render/capture or exact technical blocker. Use disposable Server 2019 build 17763.9487, existing authorized WinRM. Do not touch physical Server 2022 or preserved A2DP donor payload. Do not repeat TASK-003/004/005 negative experiments; no integrity weakening, snapshots, new CI, paid credits or alternative architecture without authorization. Trace SDP/PnP → HFP Audio Gateway → RFCOMM/SCO → audio driver → Capture Endpoint. Record measured states separately; ordinary/wired capture does not prove Bluetooth HFP. Compare signed Server-applicable components and Windows 10 donor only if accessible. Guest-only justified changes permitted. Deliver needed files through private project Google Drive root. Keep local HANDOFF and this queue synchronized after substantive findings; one [skip ci] commit per cycle max.

### TASK-007 latest finding (2026-11-29)
A targeted read-only WinRM inspection confirms Bluetooth radio, paired OPPO PnP node, HFP service UUID 0x111E, AVRCP and RFCOMM TDI components are present. SetupAPI shows the HFP node is evaluated against bthhfenum.inf, but current node remains on generic Bluetooth provider with no service/InfPath. Earlier confirmed original bthhfenum.inf and wdma_bt.inf are NTamd64...1-only on Server ProductType 3. No HFP audio child or OPPO Capture Endpoint exists. Therefore service discovery via SDP/PnP succeeds; the first observed failing edge is HFP enumerator matching/binding, before HFP AG service binding, RFCOMM SLC, SCO and audio endpoint. This is a localized first failure, not proof of no downstream blockers. Prior unchanged-INF experiments already established no match; not repeated. No guest changes this cycle; SCO/capture/duplex remain untested.

Next: inspect current HFP selected driver detail, relevant SetupAPI section, and BTAGService event/error evidence in one approved WinRM session. Confirm whether paired HFP record remains advertised. Do not reinstall unchanged INF. Search for signed Server/ProductType 3 package/documented SKU restriction; compare Windows 10 donor only if accessible. If no viable candidate, state exact blocker and required legitimate package/signature.

## Permanent operating rules
- ChatGPT technical lead; Codex executor. Direct private Drive transfer in both directions; verify files/sizes/hashes. Never publish private links, network identifiers, credentials, raw logs or Microsoft binaries to public GitHub.
- Server 2019 disposable VM. Batch related remote operations in one approved PowerShell process/PSSession; no sandbox DPAPI retries or credential/security bypass.
- Physical Server 2022: read-only only unless separately authorized. No protection weakening, new CI, paid credits, snapshots or duplicate schedules.
- No parallel identical experiments. Persist exact evidence and next unexecuted action locally and here. No fabricated results or idle repetition.

## Completed/parked
TASK-001 CLOSED; TASK-002 SUPERSEDED; TASK-003 CLOSED diagnostic baseline; TASK-004/005 historical; TASK-006A/B/C closed; TASK-006D active; TASK-007 active.


## TASK-007 update — selected driver root cause (2026-11-29)

Read-only PnP/SetupAPI inspection confirms the selected OPPO HFP UUID 0x111E driver is signed Microsoft bth.inf, BthGenericService.NT, version 10.0.17763.9479, matched by compatible ID ending _GENERIC; PnP problem code is 0 but the Enum Service value is blank. In the previously completed targeted bthhfenum.inf attempt, SetupAPI searched the exact HFP hardware/compatible IDs, found zero candidates (“No matching drivers found in single INF”), then selected generic bth.inf and ended 0x00000103 (no update). Thus the first confirmed failure is HFP INF model eligibility/binding before HFP driver/service start. This is consistent with previously confirmed workstation-only NTamd64...1 sections on Server ProductType 3.

BTAGService is Running, Manual, exit code 0; this only establishes service process availability. No BTHHFENUM child or OPPO Capture Endpoint; HFP RFCOMM SLC, SCO, and duplex remain untested. No install was repeated and no guest changes made in this cycle. Exact local evidence and continuation are in HANDOFF.md.

Next: locate legitimate Microsoft-signed Server/ProductType 3 HFP applicability evidence/package from existing sources; do not edit INF or force-bind unsupported/unsigned packages. Compare authorized Windows 10 HFP donor only if available.