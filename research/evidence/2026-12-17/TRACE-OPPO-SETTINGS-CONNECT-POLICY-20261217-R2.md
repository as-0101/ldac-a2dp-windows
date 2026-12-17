# OPPO Settings Connect failure — Bluetooth Policy capture R2

Date: 2026-12-17 (Europe/Kyiv, UTC+02)

## Controlled action

- Target: `WIN2022-CODEX` Windows Server 2022 VM only.
- Installed OpenA2DP transport/audio driver: 1.6.0.21; `oa2dpsvc` running. Candidate 1.6.0.22 was not installed.
- Owner confirmed one Settings **Connect** click during the bounded read-only capture. The OPPO Enco Buds2 were outside the case and lying near it; the lid state was not independently recorded. No tile toggle, pairing removal, service restart, or driver change was made.
- Settings continued to show the paired device and the retry error (screenshots supplied by the owner).

## Instrumentation and result

The guest's `Microsoft-Windows-Bluetooth-Policy/Operational` channel was disabled before this measurement. It was enabled only for this attempt, confirmed active with an empty baseline, and restored to disabled immediately after the observation. A 40-second observer started at `2026-12-17T12:25:40.886+02:00`; the owner confirmed the one click during that window.

Read-only results after the attempt:

- Bluetooth API: `fConnected=false`, `remembered=true`, `authenticated=true`.
- Present OPPO/OpenA2DP Core Audio render endpoints: `0`.
- `oa2dpsvc`: Running; `C:\ProgramData\OpenA2DP\oa2dpsvc.log` last write remained `2026-12-17 10:43:12` guest local time, unchanged by the click.
- BtAudio counters at that last service snapshot: wave property requests `0`; topology property requests `2`, both `BASICSUPPORT` (`verb=0x00000200`); reconnect/disconnect counts `0`; queue accepted/rejected `0`; consumed actions `0`.
- New Bluetooth-Policy Operational events during the capture: `0`.
- New System events from Bluetooth, Kernel-PnP, or UserPnp providers during the capture: `0`.
- The Bluetooth Policy channel was restored to its original disabled state and verified disabled.

## Interpretation and limit

This attempt reproduced the owner's usual Settings failure while the buds were outside the case. At the end of the capture the peer was still remembered/authenticated but had no Bluetooth ACL and no render endpoint. No request/action appeared in OpenA2DP's observable BtAudio/service counters, and this channel capture yielded no event that attributes the failure to the Bluetooth stack. The evidence localizes the failure before the observed OpenA2DP action queue, but does not prove whether Settings failed before KS dispatch, used another route, or the sleeping/unresponsive peer caused an earlier rejection. It is not an audio-output test because no endpoint existed.

No physical host, pairing database, service, driver, or Bluetooth radio state was changed. No raw address or identity-bearing event payload is included.

## Next discriminating observation

Before requesting another owner action, prepare a single synchronized trace that includes the actual BTHPORT raw-HCI/L2CAP provider plus the Settings click marker and OpenA2DP counter sampler. The owner action should be exactly one Settings **Connect** while the earbuds are confirmed awake/worn; do not repeat clicks or use a direct KS reconnect in the same window. Require event payload records (not session headers alone), a marked click timestamp, and a matching OPPO connection event before interpreting silence as a failure boundary.
