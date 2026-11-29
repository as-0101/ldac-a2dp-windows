# Live coordination — Bluetooth Audio Server 2022

Updated: 2026-11-29. This is the only live work queue. Historical records are evidence, never executable instructions.

## CURRENT — TASK-006D (ACTIVE; P0)
**Owner: ChatGPT.** Native Server 2019 A2DP candidate for Server 2022 (20348). RC1 assembled and reproduced from verified donor files. Private Drive root contains A2DP-Server2022-RC1-UNSIGNED.zip (133298 bytes; SHA256 0ed52f2d11b4c5adcb104677eee613c318f43ddcbd323b024e2124504cf78c75). Both original SYS hashes match donor; merged INF preserves 110B model, service/interface definitions, target KS/WDMAUDIO includes, DRM request. Inbox-only MSFX/MSEP prefixes changed to FX/EP. No CAT yet, no Windows validation or install. Package includes manifest, reproducible builder and validate.ps1. Status: RC1_ASSEMBLED / WDK_VALIDATION_PENDING / TRUSTED_SIGNATURE_PENDING. Physical Server 2022 remains untouched.

### TASK-006D-RC1 — Codex execution, priority before further HFP diagnostics
Retrieve the exact RC1 ZIP from the private project Drive root; verify SHA256, extract into a separate local working directory, retain original donor files. Locate existing Windows WDK InfVerif.exe and Inf2Cat.exe supporting ServerFE_X64. Run supplied validate.ps1 with actual WDK paths (or the equivalent InfVerif /v and Inf2Cat /driver:<package> /os:ServerFE_X64 /verbose). This is package-file validation only, not driver installation. If tools are missing, obtain the official free Microsoft WDK tooling in the disposable guest or use existing approved local tools without changing the physical server. Report actual exit codes and exact diagnostics; return generated CAT and logs in a ZIP through private Drive root. Do not fabricate or treat generated CAT as trusted. If validation fails, return exact failing directives, do not modify original files; ChatGPT owns INF correction. Preserve TASK-007 state and resume it after this bounded action. No paid credits, no CI, no integrity/security weakening, no installation on physical Server 2022. Check legitimate signing path separately; do not install or force-bind an unsigned candidate. Existing TASK-006D-1 exact source INF catalog verification may be batched if necessary: actual SignTool /a /v and /c checks against original catalogs, report identity/hash/exit codes, copy a different matching original CAT only if found. Do not repeat broad inventories.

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

## TASK-006D-RC1 — validation result (2026-11-29)

Archive was fetched from the private project Drive root and extracted locally to C:\\A2DP-Research\\RC1. Candidate manifest hashes/sizes were checked; BtaMPM.sys and BthA2dp.sys match the preserved original Server 2019 donor hashes. INF declares A2DP Sink model UUID 0x110B, BthA2dp service, CopyFiles for both SYS, Include ks.inf/wdmaudio.inf, Needs KS.Registration/WDMAUDIO.Registration/mssysfx.CopyFilesAndRegister, and KSCATEGORY_AUDIO SRC/SNK interfaces. No install was performed.

Inf2Cat 10.0.28000.0 x86 ran for ServerFE_X64. Exit -2: signability failed with error 22.9.8 Windows 10/Windows Server 10 file redistribution violation for btampm.sys and btha2dp.sys. No warnings; CAT was not generated. InfVerif.exe is absent from the located WDK bins, so validate.ps1 could not complete its first stage. No official WDK was installed in this cycle. Physical Server 2022 and protection settings unchanged. Candidate remains unsigned and blocked from catalog generation as-is; physical staging/binding/load/playback untested.

Sanitized validation result, Inf2Cat log, manifest, and validate.ps1 were uploaded to the private Bluetooth Audio 2022 Drive root. Next concrete blocker: obtain Microsoft-approved redistributable source/mechanism for these original SYS; then get InfVerif via official WDK and rerun. Do not change source SYS or claim CAT trust from generation.

TASK-007 remains active after this priority task; resume from the confirmed HFP PnP matching failure and unsigned staging-copy rejection, without repeating those tests.


## TASK-007 alternative test — Windows 10 HFP AG donor (2026-11-29)

Existing Win10 donor microsoft_bluetooth_hfp_ag.inf 10.0.19041.1 models remote HFP UUID 0x111E under undecorated NTamd64 and consumes Common_BthHfEnum_Install from microsoft_bluetooth_hfp.inf. The shared component registers BthHFEnum/BthHFAud and a KS capture interface. This is a plausible model-level alternative to the Server 2019 workstation-only INF, but the donor files are component-store payload, not a standalone signed OEM package.

Original AG/HF/common INF and HFP SYS were copied to guest ProgramData staging only. Standard pnputil /add-driver for the donor AG INF was rejected with “third-party INF does not contain signature information”; packages added 0. No forced bind/catalog injection/security change. HFP node remains on generic signed bth.inf; no capture endpoint. This confirms that a model-compatible INF alone is insufficient: valid package-scoped catalog/signature is the next gate. Do not repeat loose-INF staging. Capture/SCO/duplex remain untested. Exact evidence saved in local HANDOFF.md.

Next: pursue legitimate Microsoft package distribution/authorized signing for exact HFP components, or stop this path if no valid package/signature exists; do not copy/inject the Win10 servicing CAT as though it were an OEM catalog.