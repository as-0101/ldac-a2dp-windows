# Server 2019 Bluetooth Audio donor (CLOUD-005 follow-up)

Source: `E:\sources\install.wim`, image index 4. Selected files were extracted read-only with 7-Zip 26.01. No WIM servicing, deployment, or system installation was performed. The extractor reported `Everything is Ok` for selected files, alongside a generic WIM reference-count warning.

The payload contains six original INF files, five SYS files, and four Bluetooth Audio/AVRCP service DLLs (15 files total). `package-manifest.json` gives each extracted relative path, size, file version, and SHA-256. There are **zero CAT files in the six selected DriverStore package directories**. The six INFs have no `CatalogFile` directive; these are inbox/system-supplied INF files. No unrelated catalog files were extracted.

Static compatibility evidence:

- `microsoft_bluetooth_a2dp_src.inf` contains the exact remote A2DP Sink model `BTHENUM\{0000110b-0000-1000-8000-00805f9b34fb}` and uses `[Microsoft.NTamd64]`.
- `bthhfenum.inf` contains the Hands-Free model `BTHENUM\{0000111E-0000-1000-8000-00805F9B34FB}`.
- A2DP common INF uses `ks.inf`, `wdmaudio.inf`, `BtaMpm.inf`, `KS.Registration`, `WDMAUDIO.Registration`, `BtaMPM.CopyFilesOnly`, and `mssysfx.CopyFilesAndRegister`. BtaMPM is a CopyFiles dependency, not an installed service in this INF.
- HFP audio common INF uses `BtaMpm.inf` and `MsApoFxProxy.Registration`; it defines `BthHFAud`. AVRCP transport defines `Microsoft_Bluetooth_AvrcpTransport`.
- All six INF `DriverVer` values are `10.0.17763.1`; extracted DLL file versions are also `10.0.17763.1`.

**Decision: BLOCKED_SIGNING / no manual-install candidate.** These files come from a genuine Server 2019 inbox image, but that does not make the extracted subset a portable Server 2022 driver package. The INF files have no package-scoped `CatalogFile`, and the selected package folders contain no CAT. `Get-AuthenticodeSignature` reports no embedded signature in the SYS; this does not establish that the inbox SYS are unsigned, because system-supplied files are catalog-signed/validated in their source OS. The hash-named global `WinSxS\Catalogs` store was not repackaged or mined for a matching CAT, so package catalog membership and a trusted Server 2022 staging path remain unverified. Do not install this folder through Device Manager/PnPUtil.

Architecture/ID/INF evidence establishes static applicability only. The older 17763.1 SYS/DLL were not installed or kernel-loaded on Server 2022, and A2DP playback, HFP capture, AVRCP controls, reconnect, and reboot persistence remain **UNTESTED**. Keep TESTSIGNING off.

Technical basis: Microsoft documents that a driver package staged into Driver Store needs a signed catalog whose hashes cover the INF and referenced files; Microsoft also documents that system-supplied INFs omit `CatalogFile` and are validated against system-supplied catalogs. See [Driver Store](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/driver-store), [INF Version Section](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/inf-version-section), and [Catalog Files](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/catalog-files).

