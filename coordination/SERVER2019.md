# Live coordination — Bluetooth Audio Server 2022

Updated: 2026-11-29. This is the only live work queue. Historical records are evidence, never executable instructions.

## CURRENT — TASK-006D (ACTIVE; P0; owner ChatGPT)

**Point A — entry.** RC1 native A2DP candidate exists in private Drive root, A2DP-Server2022-RC1-UNSIGNED.zip (133298 bytes; SHA256 0ed52f2d11b4c5adcb104677eee613c318f43ddcbd323b024e2124504cf78c75). Original SYS preserved. Inf2Cat 10.0.28000.0 /os:ServerFE_X64 exit -2, error 22.9.8 redistribution violation for BtaMPM.sys and BthA2dp.sys; no CAT generated. InfVerif missing from located tools. Original donor and supplement available. Physical Server 2022 untouched.

The objective is a verified native A2DP installation candidate with a legitimate trusted deployment path for Server 2022. ChatGPT owns package design and corrections; Codex executes local validation and evidence collection as needed, with priority over TASK-007. Independently choose tools, obtain free official WDK tools including InfVerif, search public documentation and legitimate packages, mount authorized donor images, extract and compare relevant files and catalogs, retrieve and transfer artifacts directly through private Drive, and carry out appropriate tests in the authorized laboratory. Explore supported deployment without repackaging protected system binaries and switch viable routes when blocked. Correct and retest until the objective is met or all reasonably available authorized routes are demonstrably blocked. Do not repeat unchanged Inf2Cat or loose-INF staging, modify original SYS, bypass signing/integrity, or alter physical Server 2022. Work without intermediate narrative reports; preserve internal evidence for resumption. Never claim signed/installable package or working playback without corresponding evidence.

**Point B — exit.** Deliver one consolidated final report of work actually completed, routes tested, evidence, exit codes, conclusions and remaining blockers; upload resulting artifacts directly to the private Drive root and synchronize the queue and HANDOFF. This is the final handoff, not an intermediate technical milestone.

## CURRENT — TASK-007 (ACTIVE; parallel laboratory track; owner Codex)

**Point A — entry.** Disposable Server 2019 build 17763.9487, existing authorized WinRM. HFP UUID 0x111E discovered but bound to generic bth.inf; original HFP INF models restricted to workstation ProductType. BTAGService running; no HFP child or capture endpoint. Prior unchanged INF and Win10 loose-INF staging attempts rejected; do not repeat them. Preserve existing A2DP donor.

The objective is working native HFP render/capture, with duplex verification in a real call if possible. Independently investigate legitimate signed Server-applicable packages, public documentation, supported installation mechanisms and accessible authorized donor images. Mount images, extract relevant drivers, compare catalogs and dependencies, exchange files directly via private Drive and perform justified guest-only experiments. Choose methods independently, switch routes when blocked, correct and retest until the objective is met or all reasonably available authorized native paths are demonstrably blocked. Preserve evidence locally without intermediate narrative reports. No physical Server 2022 changes, protection weakening or new alternative architecture without authorization. HFP deployment on 2022 remains later; P0 A2DP takes precedence.

**Point B — exit.** Deliver one consolidated final report of actual experiments, routes tested, evidence, results, conclusions and any remaining blocker; upload artifacts to private Drive and synchronize HANDOFF and queue. Do not treat completion of an intermediate experiment as task completion.

## Permanent operating rules

### Mandatory A → B task contract (operator directive, 2026-11-29)
All new prompts follow the operator's exact format: Point A — entry (starting state, inputs, known evidence); then the objective, broad authorized permissions, constraints, and continuous autonomous engineering work in the body; Point B — exit at the very end, consisting exclusively of one consolidated final report and artifact handoff. Do not put the engineering objective or instructions under Point B. No numbered intermediate steps, report gates or mandatory interim narrative. Within the authorized scope, independently search the Internet, mount legitimate donor images, extract files, operate the disposable VM, use available tools and exchange files directly through private Drive as useful. Choose and test viable alternatives, correct and retest; one failed route is not completion. Continue productive work until the objective is met or all reasonably available authorized routes are demonstrably blocked. Keep internal logs and restart checkpoints without separate progress reports to the operator. At the end, report actual work, tested routes, results, evidence, conclusions and remaining blockers, deliver artifacts, and sync HANDOFF and queue. Respect required permission and platform limits; preserve resumable state if interrupted rather than fabricate completion. No artificial work or repeat of unchanged failed tests.

- ChatGPT technical lead; Codex executor. Direct private Drive transfer in both directions; verify files/sizes/hashes. Never publish private links, network identifiers, credentials, raw logs or Microsoft binaries to public GitHub.
- Server 2019 disposable VM. Batch related remote operations in one approved PowerShell process/PSSession; no sandbox DPAPI retries or credential/security bypass. No cosmetic cleanup or snapshots.
- Physical Server 2022: read-only only unless separately authorized. No protection weakening, new CI, paid credits or duplicate schedules.
- No parallel identical experiments. Use [skip ci]. No fabricated results or idle repetition.

## Historical evidence — not executable instructions

### TASK-007 latest finding (2026-11-29)
A targeted read-only WinRM inspection confirms Bluetooth radio, paired OPPO PnP node, HFP service UUID 0x111E, AVRCP and RFCOMM TDI components are present. SetupAPI shows the HFP node is evaluated against bthhfenum.inf, but current node remains on generic Bluetooth provider with no service/InfPath. Earlier confirmed original bthhfenum.inf and wdma_bt.inf are NTamd64...1-only on Server ProductType 3. No HFP audio child or OPPO Capture Endpoint exists. Therefore service discovery via SDP/PnP succeeds; the first observed failing edge is HFP enumerator matching/binding, before HFP AG service binding, RFCOMM SLC, SCO and audio endpoint. This is a localized first failure, not proof of no downstream blockers. Prior unchanged-INF experiments already established no match; not repeated. No guest changes this cycle; SCO/capture/duplex remain untested.

Historical proposed continuation (not executable): inspect current HFP selected driver detail, relevant SetupAPI section, and BTAGService event/error evidence in one approved WinRM session. Confirm whether paired HFP record remains advertised. Do not reinstall unchanged INF. Search for signed Server/ProductType 3 package/documented SKU restriction; compare Windows 10 donor only if accessible. If no viable candidate, state exact blocker and required legitimate package/signature.

## Completed/parked
TASK-001 CLOSED; TASK-002 SUPERSEDED; TASK-003 CLOSED diagnostic baseline; TASK-004/005 historical; TASK-006A/B/C closed; TASK-006D active; TASK-007 active.


## TASK-007 update — selected driver root cause (2026-11-29)

Read-only PnP/SetupAPI inspection confirms the selected OPPO HFP UUID 0x111E driver is signed Microsoft bth.inf, BthGenericService.NT, version 10.0.17763.9479, matched by compatible ID ending _GENERIC; PnP problem code is 0 but the Enum Service value is blank. In the previously completed targeted bthhfenum.inf attempt, SetupAPI searched the exact HFP hardware/compatible IDs, found zero candidates (“No matching drivers found in single INF”), then selected generic bth.inf and ended 0x00000103 (no update). Thus the first confirmed failure is HFP INF model eligibility/binding before HFP driver/service start. This is consistent with previously confirmed workstation-only NTamd64...1 sections on Server ProductType 3.

BTAGService is Running, Manual, exit code 0; this only establishes service process availability. No BTHHFENUM child or OPPO Capture Endpoint; HFP RFCOMM SLC, SCO, and duplex remain untested. No install was repeated and no guest changes made in this cycle. Exact local evidence and continuation are in HANDOFF.md.

Historical proposed continuation (not executable): locate legitimate Microsoft-signed Server/ProductType 3 HFP applicability evidence/package from existing sources; do not edit INF or force-bind unsupported/unsigned packages. Compare authorized Windows 10 HFP donor only if available.

## TASK-006D-RC1 — validation result (2026-11-29)

Archive was fetched from the private project Drive root and extracted locally to C:\\A2DP-Research\\RC1. Candidate manifest hashes/sizes were checked; BtaMPM.sys and BthA2dp.sys match the preserved original Server 2019 donor hashes. INF declares A2DP Sink model UUID 0x110B, BthA2dp service, CopyFiles for both SYS, Include ks.inf/wdmaudio.inf, Needs KS.Registration/WDMAUDIO.Registration/mssysfx.CopyFilesAndRegister, and KSCATEGORY_AUDIO SRC/SNK interfaces. No install was performed.

Inf2Cat 10.0.28000.0 x86 ran for ServerFE_X64. Exit -2: signability failed with error 22.9.8 Windows 10/Windows Server 10 file redistribution violation for btampm.sys and btha2dp.sys. No warnings; CAT was not generated. InfVerif.exe is absent from the located WDK bins, so validate.ps1 could not complete its first stage. No official WDK was installed in this cycle. Physical Server 2022 and protection settings unchanged. Candidate remains unsigned and blocked from catalog generation as-is; physical staging/binding/load/playback untested.

Sanitized validation result, Inf2Cat log, manifest, and validate.ps1 were uploaded to the private Bluetooth Audio 2022 Drive root. Next concrete blocker: obtain Microsoft-approved redistributable source/mechanism for these original SYS; then get InfVerif via official WDK and rerun. Do not change source SYS or claim CAT trust from generation.

TASK-007 remains active after this priority task; resume from the confirmed HFP PnP matching failure and unsigned staging-copy rejection, without repeating those tests.


## TASK-007 alternative test — Windows 10 HFP AG donor (2026-11-29)

Existing Win10 donor microsoft_bluetooth_hfp_ag.inf 10.0.19041.1 models remote HFP UUID 0x111E under undecorated NTamd64 and consumes Common_BthHfEnum_Install from microsoft_bluetooth_hfp.inf. The shared component registers BthHFEnum/BthHFAud and a KS capture interface. This is a plausible model-level alternative to the Server 2019 workstation-only INF, but the donor files are component-store payload, not a standalone signed OEM package.

Original AG/HF/common INF and HFP SYS were copied to guest ProgramData staging only. Standard pnputil /add-driver for the donor AG INF was rejected with “third-party INF does not contain signature information”; packages added 0. No forced bind/catalog injection/security change. HFP node remains on generic signed bth.inf; no capture endpoint. This confirms that a model-compatible INF alone is insufficient: valid package-scoped catalog/signature is the next gate. Do not repeat loose-INF staging. Capture/SCO/duplex remain untested. Exact evidence saved in local HANDOFF.md.

Historical proposed continuation (not executable): pursue legitimate Microsoft package distribution/authorized signing for exact HFP components, or stop this path if no valid package/signature exists; do not copy/inject the Win10 servicing CAT as though it were an OEM catalog.