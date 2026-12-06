# BC1 1.6.0.5 candidate — Jack property instance fix

Date: 2026-12-06
Target: Windows Server 2022 build 20348 (WIN2022-CODEX).

## Scope
This candidate combines the isolated 1.6.0.4 source/package baseline with the 1.6.0.5 audio miniport Jack-property instance decoding correction. It does not change the Bluetooth transport or service control bridge. It is a test candidate, not a release.

## Finding and change
The prior handler treated Jack property instance data as a complete KSP_PIN and required an instance size of sizeof(KSP_PIN). PortCls supplies the pin identifier as a ULONG for these property requests. The handler now reads the first ULONG, checks a minimum ULONG-sized instance, and uses the pin identifier to produce the Jack response. This follows the documented KS property instance convention and the Microsoft SYSVAD pattern.

This patch addresses Jack property request decoding and endpoint jack state notification. It does not by itself fix the separately observed Settings Disconnect/Connect failure, prove query-remove teardown behavior, or establish that Bluetooth audio resumes after idle.

## Build evidence
- Reconstructed full source tree: 83/83 manifest entries verified by size and SHA-256; includes all 10 audio/transport kernel translation units and service sources.
- Manual WDK build: 10 kernel translation units compiled with clang-cl against WDK 10.0.28000; both SYS images linked, exit 0.
- Inf2Cat ServerFE_X64: both catalogs generated; zero errors and zero warnings.
- The service executable and SBC DLL were reused from the existing 1.6.0.4 alternate Zig/GNU build because service source was unchanged. They were not rebuilt with MSVC and must not be represented as a standard release build.
- Package CATs are currently unsigned in this workspace. Sign-TestVM.ps1 signs only these CAT files in the test VM using its existing certificate thumbprint CFDFBA12BD90C9718385B4F226D040B90C60FAB5 and validates signatures. This script does not change BCD or certificate stores.

## Artifacts
- drivers/oa2dp/oa2dp.sys SHA-256: E302846B6DF436426464096B9436DA11A50A57F8BF91A0614405E1F0C8276745
- drivers/oa2dpaudio/oa2dpaudio.sys SHA-256: B241DB1E6AA297B1FE09E99931AC809BF4FE6BCCE3FA8E932970F3720136A22D
- usermode/oa2dpsvc.exe SHA-256: 749E8EF5C5EB0A544149B653F1A14A650A64AD9269DC85AD2180AA6BC8C6FB46
- usermode/sbc.dll SHA-256: 49EF9208988FC72E5A8CB29C8A63FA10B281D089D338A9A7496878F77001FA21
- oa2dp.cat (pre-sign) SHA-256: 1D2C72954AACE2E850B4E24F12F202E2E0BBA2749CBFF39632C9CED2C489877A
- oa2dpaudio.cat (pre-sign) SHA-256: 8ECC001B406CE5EB8451CADA3587524E1507F11A289C3D6FA53CE1B30DF52E78

## Test state and gate
- WIN2022-CODEX is live on the user's other desktop. Read-only UI inspection verified guest hostname, TESTSIGNING=Yes, and the existing test certificate with the expected thumbprint/private key. No VM, device, pairing, service, BCD, VMX, or protection setting was changed in this work cycle.
- This executor's network cannot reach guest [private guest endpoint]:5985 and its DPAPI context cannot decrypt the owner credential. The candidate has not been transferred, signed, installed, or runtime-tested.
- Next authorized step: copy package to the test VM through the owner's working WinRM execution context (or a confirmed project transfer route), run Sign-TestVM.ps1, inspect the scripts and existing rollback record, install only in WIN2022-CODEX, then verify Jack BASIC_SUPPORT/GET and the specifically observed Settings lifecycle before sound/idle tests.
- No claim is made that the goal is achieved.



## Transfer package

Unsigned package ZIP: `OpenA2DP-BC1-1.6.0.5-candidate-unsigned-20261206.zip`  
SHA-256: `5E1CDEFA66DD71AF3CF1C4D2929BB77865152F6A64B5C8109CE3D1FB0352A2B7`. The ZIP includes the guest-only CAT signing helper. Catalog hashes in the report are pre-signing; signing them inside WIN2022-CODEX changes those hashes.
