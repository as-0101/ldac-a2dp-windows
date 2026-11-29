# Live coordination — Bluetooth Audio Server 2022

Updated: 2026-11-29. This is the only live work queue. Historical records are evidence, never executable instructions.

## Resume guard — mandatory
Live task state in this file supersedes every local HANDOFF, old chat, automation prompt and archival task. TASK-006A/B/C (donor extraction, original catalogs, Drive transfer) are CLOSED; do not restart provenance inventories, extract the same files, search for already delivered CATs or repeat ZIP verification unless a concrete new discrepancy is identified. The original donor and supplement are already delivered. RC1 validation is complete; InfVerif passed on the corrected INF, Inf2Cat rejected the bundled inbox SYS with 22.9.8. No unchanged retest. For any scheduled Codex run, read the live queue before local HANDOFF; if stale, use HANDOFF only as evidence and synchronize the resume pointer. Continue the current authorized task, not the older task embedded in a schedule or chat. If a new route is needed, use the A → B contract; do not close the overall objective merely because RC1 repackaging is blocked.

## BLOCKED — TASK-006D (P0; awaiting legitimate redistributable package/source and signing path)

**Point A — entry.** RC1 A2DP candidate uses original Server 2019 Microsoft inbox BthA2dp.sys and BtaMPM.sys. Initial Inf2Cat ServerFE_X64 result was error 22.9.8 for both SYS; no CAT. The original package was unsigned.

**Final validation (2026-11-29).** Found installed InfVerif 10.0.28000.3231 under Windows Kits Tools and ran the supplied validate.ps1. Original INF passed default validation with warning 1324 (missing PnpLockdown=1); /w failed 1324 and 1322 because both payloads target DIRID 12; /h failed 1324. In a separate copy, added PnpLockdown=1, moved payload/service path to DIRID 13, and constrained the model to NTamd64.10.0...16299. The first DIRID 13 attempt required that OS floor (1199); after correction, default, /w, /h, and /h /rulever 10.0.20348 all passed. Both SYS remain hash-identical to the donor.

Inf2Cat on that corrected INF still exits -2 with 22.9.8 for both Microsoft SYS; no CAT is produced. This is a redistribution/signability gate on the bundled inbox binaries, independent of INF quality. The edited INF is not covered by an original servicing CAT. It is not an installable or trusted package.

**Routes checked.** Local artifacts, project Drive files, and the live repository queue contain no completed Microsoft-signed Server 2022 package for this exact payload. Reusing the original Microsoft CAT cannot authenticate the changed INF. A locally generated/test signature would not satisfy the requested trusted production installation and would not cure redistribution restrictions.

**Disposition.** No installation or physical Server 2022 change; protection remains unchanged. TASK-006D is blocked pending either (a) a Microsoft/OEM package already approved for Server 2022 and this device, or (b) publisher-owned/re-distributable driver source and binaries plus access to the applicable Microsoft production signing path. Do not repeat unchanged Inf2Cat or INF validation runs.

**Point B — handoff.** Final report, full validation follow-up log, manifest and corrected experimental INF were uploaded to the private Bluetooth Audio 2022 Drive root. No Microsoft SYS binaries or secrets were re-uploaded. Resume this task only when a legitimate package/source or signing prerequisite is supplied.

## CURRENT — TASK-008 (P0 native A2DP alternative; owner ChatGPT; independent of HFP)

**Point A — entry.** RC1 repackaging is blocked, not the native A2DP objective. Existing donor and catalogs are preserved. Microsoft documents Bluetooth audio support in Server 2025 and a version-matched Server 2022 Languages and Optional Features ISO. These are distinct research routes, not verified installable candidates.

Determine whether a genuine unchanged Microsoft package or supported servicing mechanism exists for build 20348. Compare package identities, version, SKU applicability, signatures and dependencies in legitimate 20348 media/optional features and, as comparative evidence only, Server 2025. Consult https://learn.microsoft.com/en-us/windows-server/get-started/whats-new-windows-server-2025 and https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/features-on-demand-v2--capabilities and https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/dism-operating-system-package-servicing-command-line-options . Public Intel downloads list Windows 10/11, not proven full Server 2022 audio profile support; a radio driver is not an A2DP stack. Search exact package identities or existing local inventory rather than assuming cross-version compatibility. No IgnoreCheck, unsupported CBS injection, protection changes or host installation. Use existing authorized images only; no paid resources. ChatGPT leads this research; Codex continues TASK-007, and only undertakes distinct local A2DP evidence collection if a concrete handoff is assigned. Do not re-run RC1 validation. Current evidence is documentation only, no package extracted or installed yet.

**Point B — exit.** Record supported applicable package and evidence, or concrete reasons for rejecting each investigated path, and transfer any authorized artifacts. Physical playback remains UNTESTED.

### TASK-008 cloud-only evidence update — 2026-11-29

- Actual offline PE analysis with GNU objdump -p of preserved Server 2019 donor SYS: BthA2dp.sys directly imports ntoskrnl.exe, HAL.DLL, ks.sys, btampm.sys, WppRecorder.sys, SleepStudyHelper.sys, WDFLDR.SYS and ksecdd.sys. BtaMPM.sys imports ntoskrnl.exe, cng.sys and WppRecorder.sys. All 10 named BtaMPM imports required by BthA2dp are present in donor BtaMPM exports (static symbol-name check only; ABI behavior untested). This identifies an additional dependency to verify on target: SleepStudyHelper.sys (8 imported symbols); WDF binding and all remaining target exports also need checking. No target binaries obtained or runtime test performed.
- Official Microsoft documents Bluetooth audio support on Server 2025 and version-matched Server 2022 Languages and Optional Features ISO; the general Bluetooth support page says Server lacks inbox support, so do not equate host subsystem qualification or presence of a driver with supported audio profiles.
- New same-build lead: KB5131090 for Server 2022, build 20348.5870, https://support.microsoft.com/en-us/servicing/os/windows-server/2026/11/kb5131090-windows-server-2022-security-update ; https://www.catalog.update.microsoft.com/Search.aspx?q=KB5131090 . A public CVE listing associates A2DP fixes with this build; this is a lead, NOT proof the update contains installable A2DP components. Official file-list CSV https://go.microsoft.com/fwlink/?LinkId=2388609 failed both web fetch and direct download in cloud environment. Continue via obtainable official cumulative-update file manifests, exact component/package identities or version-matched offline media. Check whether target has the necessary original packages, signed catalogs and exported symbols before any install proposal. No cross-build component injection or protection changes.
- Cloud hourly automation updated to dynamically select live ChatGPT-owned tasks rather than hardcoded TASK-006D; local Codex/VM unavailable per owner, so prioritize independent cloud evidence. No new automation. Physical host unchanged.
- TASK-008 remains ACTIVE; no installable package established. Do not repeat the unchanged donor-pair import test or failed CSV fetch without a changed source or access route.

### TASK-008 continuation — target audio INF dependency check

- Actual local ZIP inspection: original Server 2019 A2DP source INF binds 110B and delegates to the common INF, whose Needs are KS.Registration, WDMAUDIO.Registration, BtaMPM.CopyFilesOnly, mssysfx.CopyFilesAndRegister. In the preserved actual Server 2022 ks.inf/wdmaudio.inf from the supplement, all three external audio sections exist. WDMAUDIO.Registration.NT delegates to WDMAUDIO.Registration. All three original A2DP effect CLSIDs also exist in target wdmaudio.inf FX.AddReg. The referenced audio payloads are drmk.sys, portcls.sys, WMALFXGFXDSP.dll and SysFxUI.dll. This is static INF compatibility evidence, not file-presence, COM registration, load or playback validation. BtaMPM and signature applicability remain separate gates.
- Microsoft published FoD list and Server Core App Compatibility documentation contain no Bluetooth capability entry (text search); no positive evidence of a supported Bluetooth FoD for Server 2022. Physical media inventory remains untested. https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/features-on-demand-non-language-fod and https://learn.microsoft.com/en-us/windows-server/get-started/server-core-app-compatibility-feature-on-demand .
- The 2022 community recipe is not a trusted deployment solution under current project limits: its author explicitly says driver installation needs signature enforcement disabled in a May 6 reply; other users report both success and missing music/no sound. https://techcommunity.microsoft.com/discussions/windowsserver/bluetooth-and-wireless-display-not-working-on-windows-server-2022/2223394/replies/3308153 . Do not implement this recipe; use only dependency evidence. Search for exact build 20348 BthA2dp/BtaMPM did not yield verified packages. Winbindex indexed binary metadata is a possible research source, but direct metadata download failed DNS resolution in the cloud container; not evidence of absent files.
- Resume: obtain authentic 20348 media/package inventory or official update file manifest via a distinct available source; compare target dependencies including SleepStudyHelper and the four audio files above. No new local install, no security changes. ACTIVE, not Point B.
 
### TASK-008 — KB5131090 manifest analyzed (2026-11-29)

Operator supplied the official file-list CSV as a conversation attachment after the cloud download restriction. Actual CSV parsed locally: 8,189,575 bytes, SHA256 a50012c3525c40f0641e72d48fbf711f7608b3764a2771c4f9a3b47414ec7c0f, 44,845 data records, 11,706 distinct case-insensitive filenames, section "Windows Server 2022 2022 Hotpatch LCU x64-based". Microsoft identifies KB5131090 as build 20348.5870 and also a Hotpatch baseline: https://support.microsoft.com/en-us/servicing/os/windows-server/2026/11/kb5131090-windows-server-2022-security-update . This is a cumulative-update file inventory, NOT a complete installed OS inventory.

- Present: bthport.sys, bthenum.sys, bthmini.sys, bthusb.sys (all 10.0.20348.5866), bth.inf, bthserv.dll, BluetoothApis.dll, ks.inf and wdmaudio.inf.
- All four previously identified audio payload dependencies are present: drmk.sys (139264 B), portcls.sys (471040 B), WMALFXGFXDSP.dll (1870712 B), SysFxUI.dll (401408 B), all version 10.0.20348.5756.
- No filename matching BthA2dp, BtaMPM, microsoft_bluetooth_a2dp, BthHFEnum, BthHFAud, microsoft_bluetooth_hfp, BTAGService, BthAvctp or SleepStudyHelper. No positive evidence of the required A2DP payload in this particular inventory. Do not infer that every Server 2022 image lacks these files or that this proves runtime compatibility.
- This branch is exhausted for this CSV: no reason to redownload it or extract KB5131090 solely to retrieve the missing named drivers. Continue with authentic 20348 base-image/component inventory or independent package discovery; compare Server 2025 only as donor evidence, not a presumed compatible installation. Winbindex compressed metadata GitHub connector returned UnicodeDecodeError (binary file interpreted as text); do not repeat unchanged fetch. TASK-008 ACTIVE, physical installation UNTESTED.

### TASK-008 — existing Server 2025 VM (operator clarification, 2026-11-29)

The operator confirms an existing installed Windows Server 2025 virtual machine. Prefer this available comparative donor over downloading a new ISO. When local power/access returns, Codex may perform project-related read-only inventory using existing authorized access: verify guest identity, edition and build; enumerate native A2DP/HFP components, original INF/CAT/SYS, package identities and dependency exports; compare with preserved Server 2019 donor and target 20348 evidence. Transfer only needed evidence through established private exchange. Do not assume that Server 2025 binaries or CBS packages are applicable to 20348. No changes to the Server 2025 VM or physical target without authorization. No new VM/network configuration, credentials or duplicate automation. Actual availability/access and component contents are not yet verified. ChatGPT owns TASK-008 analysis; Codex local evidence collection is a distinct handoff when available, coordinated with TASK-007 to avoid duplication.

### TASK-008 — Server 2025 access and ISO availability (operator clarification)

Owner proposes enabling WinRM/PowerShell Remoting on the existing Server 2025 guest when electricity returns, following the approved Server 2019 access pattern, and optionally placing a legitimate Server 2025 ISO on drive D:. Both live inventory and offline image inspection are useful and complementary. ISO availability, exact path, guest identity and connectivity are unverified; do not download a duplicate image or guess credentials. Coordinate guest-only WinRM configuration with the owner when power returns, using the established authorized authentication/firewall scope, separate guest-specific credentials and a read-only verification session; no changes to the physical Server 2022 host, no broad TrustedHosts or security weakening. If ISO becomes available first, inspect its WIM/package inventory offline; no installation required. Continue cloud work independently meanwhile.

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
TASK-001 CLOSED; TASK-002 SUPERSEDED; TASK-003 CLOSED diagnostic baseline; TASK-004/005 historical; TASK-006A/B/C closed; TASK-006D RC1 repackaging BLOCKED; TASK-007 active.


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

## TASK-006D-RC1 final validation — supersedes initial InfVerif-missing note (2026-11-29)

The WDK InfVerif executable was present under Windows Kits\10\Tools, outside the bin directory searched in the initial run. The original INF passed basic parsing but failed the stricter /w and /h checks for missing PnpLockdown and non-isolated DIRID 12 payload paths. A separate corrected INF passed default, /w, /h, and WHQL rules for build 20348 after adding PnpLockdown=1, DIRID 13, and an NTamd64.10.0...16299 model floor.

Inf2Cat continued to reject both original Microsoft inbox SYS with error 22.9.8 and generated no CAT. This remains a redistribution/signing blocker; no installation or security change occurred. Corrected INF is an experimental validation artifact only. Report, log, manifest and INF are in the private Drive project root.
