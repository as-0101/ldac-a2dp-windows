# CLOUD-003 — original Bluetooth audio payload preparation

Date: 2026-11-28. Donor authenticity was established in prior work and was not re-inventoried. No offline DISM, WIM servicing, driver staging, registry/service/file modification on the working Server, or security-policy changes were performed.

## Exact package candidates prepared locally

Payload kit: `C:\A2DP-Research\package-prep\CLOUD-003\`

- `A2DP-Source/`: original `microsoft_bluetooth_a2dp_src.inf`, common `microsoft_bluetooth_a2dp.inf`, `btampm.inf`, `BthA2dp.sys`, `BtaMPM.sys`.
- `HFP-AG/`: original `microsoft_bluetooth_hfp_ag.inf`, common `microsoft_bluetooth_hfp.inf`, `btampm.inf`, `BthHfEnum.sys`, `BthHfAud.sys`, `BtaMPM.sys`.
- `payload-manifest.json` records source-relative paths, sizes, SHA-256, and destinations. Every copied file's SHA-256 matches its existing donor manifest record. INF/SYS/CAT/MUM bytes are unchanged.
- The original Client-Desktop-Required 10.0.19041.6216 CAT/MUM is kept in a separate provenance directory in the local kit. It is not presented as an OEM driver-package catalog. No Microsoft binary was uploaded to GitHub.

## Exact paired-device IDs

Read-only PnP enumeration on the working Server observed OPPO Enco Buds2 Bluetooth service devnodes with compatible IDs:

- `BTHENUM\{0000110B-0000-1000-8000-00805F9B34FB}` — Audio Sink Service, matches the A2DP Source INF model.
- `BTHENUM\{0000111E-0000-1000-8000-00805F9B34FB}` — Handsfree Service, matches the HFP AG INF model.

This proves model-ID correspondence only. The INFs use `[Microsoft.NTamd64]` and contain no explicit `TargetOSVersion`; that does not establish Server 2022 SKU applicability.

## Package graph and blockers

- A2DP Source includes the common A2DP INF; that common INF includes `btampm.inf` and needs `BtaMPM.CopyFilesOnly`, then copies `BthA2dp.sys` and registers `BthA2dp`. The BtaMPM INF itself is CopyFiles-only and has no AddService.
- HFP AG includes the common HFP INF. The common INF registers `BthHFEnum` and the HFP audio INF path registers `BthHFAud`; both are demand-start kernel services. HFP AG references `Common_BthHfEnum_Install.Interfaces`, but this section is absent from the selected common INF and the saved Include/Needs audit found no provider. This is an unresolved HFP install-graph blocker.
- Server base providers `KS.Registration`, `WDMAUDIO.Registration`, and `mssysfx.CopyFilesAndRegister` were already found in the saved Server baseline. This does not resolve package-signing or Server SKU applicability.
- These inbox INFs have no `CatalogFile`. Microsoft documents that a separately staged trusted Driver Store package needs a CatalogFile binding and a trusted catalog covering the INF and package files. The existing servicing CAT is not a substitute for a package-scoped CAT; editing an INF to add one would change catalog-covered content. No supported method to install this extracted Windows 10 component set as a trusted Server 2022 package has been established.

Required missing condition: either a Microsoft-serviced Server 2022 package with verified applicability to the exact SKU/build, or a Microsoft-signed package-scoped catalog and Server 2022 applicability for these exact IDs. No manual CatRoot modification, unsigned staging, direct file copy, or policy relaxation was attempted.

## Backup and rollback

`BACKUP-ROLLBACK.md` records the exact gated plan. The current system change list is empty. A future functional test requires an already-running isolated Server 2022 VM with a full-disk snapshot and Bluetooth adapter passthrough. No such VM was confirmed. Testing on the working OS requires separate authorization for the specific operation after isolated rehearsal and a verified full backup.

A2DP/HFP installation, endpoints, playback, microphone capture, reconnect, and reboot persistence remain **UNTESTED**.

## Microsoft references

- [INF Version Section](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/inf-version-section)
- [Driver Store](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/driver-store)
- [Catalog Files](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/catalog-files)
- [Components of a Driver Package](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/components-of-a-driver-package)
