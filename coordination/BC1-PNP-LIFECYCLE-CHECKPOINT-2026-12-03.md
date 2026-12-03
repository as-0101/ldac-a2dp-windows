# BC1 PnP lifecycle checkpoint — 2026-12-03

## Source change

A separate BC1 candidate adds per-handle Configuration Manager notifications for the transport and audio-endpoint handles. On `DEVICEQUERYREMOVE`, the service signals session shutdown, cancels pending IOCTLs, drains worker threads, closes handles, then returns success. `DEVICEQUERYREMOVEFAILED` restarts the session. Removal-pending/complete stop the session, and a repeated interface arrival can restart an exited session. Notification unregistration is performed outside the notification callback.

The archive and original extraction were preserved. The candidate’s 77 manifest entries verify with zero mismatches. The source patch SHA-256 is `60b5716397114bb0f44a09dd13681e33c70a21770ac3cb7b2e2c1dba129e4b81`. Patch, delta manifest, and compiler log are in the authorized project Drive under:
- `TASK011-BC1-PNP-LIFECYCLE.patch`
- `TASK011-BC1-PNP-LIFECYCLE-MANIFEST.json`
- `TASK011-BC1-service-syntax-check.log`

## Validation and blocker

Authenticated administrative access to the isolated Windows Server 2022 build 20348 guest was confirmed. Read-only PnP inspection found the BC1 service/drivers and Bluetooth/audio nodes present. No guest configuration, pairing, driver, or security state was changed.

The candidate has not compiled. The available host has LLVM clang-cl but lacks CMake, MSVC build tools, the C++ standard headers and runtime; syntax-only compilation stops at missing `excpt.h`. The guest also lacks a compiler. No patched EXE/SYS/CAT/PDB was produced or installed, and no Windows Settings lifecycle or audible playback test was run. Point B is not reached.

## Next gate

Make a supported x64 MSVC Build Tools/EWDK environment available within the project authorization. Then build and review the candidate, and run one controlled Settings disconnect/remove/reconnect cycle followed by owner-confirmed PC-originated playback. Do not claim functional compatibility until those tests pass.

Microsoft references:
- https://learn.microsoft.com/en-us/windows-hardware/drivers/install/best-practices-win32services-interacting-with-devices
- https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/ne-cfgmgr32-cm_notify_action
- https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_unregister_notification
