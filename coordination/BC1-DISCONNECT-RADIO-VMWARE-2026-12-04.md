# Disconnect and radio-switch observation — 2026-12-04

## Owner-reported state

- Xiaomi Soundbar 2.0 is connected and plays normally in the Windows Server 2022 test guest.
- During a no-playback interval, Settings Disconnect causes the soundbar to physically disconnect, while Windows still displays a stale connected state. Settings Remove device succeeds.
- The Bluetooth master On/Off switch still appears ineffective; Bluetooth remains active from the owner's perspective.
- These results do not prove the current ACL/profile state or the radio state because no guest readback accompanied the UI action.

## VMware hypothesis

Broadcom VMware KB 311216 describes a Workstation “Share Bluetooth devices with the virtual machine” mode in which the guest sees a VMware-brand virtual radio. It says the host controls adapter identity/discoverability and lists headphones/headsets/hands-free audio as unsupported device classes. This documents limitations of that shared-radio mode, not direct USB passthrough of a physical Intel Bluetooth adapter. Earlier guest screenshots showed an Intel Bluetooth device and the guest has played A2DP audio, which makes direct adapter passthrough a plausible explanation, but the exact bus/attachment mode is not proven.

Do not attribute the ineffective master switch to VMware yet. Read the adapter Hardware IDs, PnP parent/bus and actual radio state before/after one switch operation. For Disconnect, compare native BluetoothGetDeviceInfo.fConnected, PnP and endpoint state, device/profile events, and Settings state. The device-side disconnect plus stale UI suggests the control may reach the device while Windows state publication/operation completion remains inconsistent; that is a hypothesis, not a measured ACL conclusion.

## Access and safety

Read-only WinRM probe in this execution context found TCP 5985 unavailable. No guest command ran; no VM, pairing, audio, radio, driver or security state was changed. Continue with the existing authorized Server 2022 guest only. Preserve the known working soundbar playback baseline and do not re-pair merely to investigate the stuck display.

Source: Broadcom VMware Knowledge Base, https://knowledge.broadcom.com/external/article?legacyId=2005315.


## New owner state — both devices shown connected, no audio

After OPPO was connected, the owner heard no sound in the headphones and reports that sound also stopped on Xiaomi Soundbar; both devices currently show Connected in the guest UI. This supersedes prior known-good Xiaomi playback as the present state, but does not invalidate that earlier owner-confirmed success. The UI does not prove live ACLs or A2DP sessions. Preserve state; do not delete/re-pair, reconnect, toggle Bluetooth, or restart/reinstall service/driver before read-only capture. WinRM TCP 5985 was unavailable; no guest telemetry was captured. Required reads: selected/default endpoint, per-device service session/worker status, native Bluetooth Connected state, PnP, AVDTP channel/state and PCM/media counters. No changes were made.


## Owner screenshot — current Settings state

Latest screenshot shows Bluetooth switch On, OPPO Enco Buds2 and Xiaomi Soundbar 2.0 both labelled Connected, and Intel(R) Wireless Bluetooth(R) labelled Driver unavailable. Owner reports no audio. This is UI-only evidence; it does not prove live ACL/A2DP sessions, PnP ProblemCode or actual radio state. Preserve current pairing/UI state. Identify the actual guest PnP instance, Hardware IDs and parent bus before attributing the ineffective radio switch to VMware.
