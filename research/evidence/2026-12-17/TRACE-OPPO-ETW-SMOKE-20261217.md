# BTHPORT raw-HCI + Bluetooth Policy ETW smoke — 2026-12-17

Target: `WIN2022-CODEX` only. This was an idle recorder-readiness check; no owner action or Bluetooth transition occurred.

- The first attempt used two `logman -p` options. Windows rejected that syntax (`ERROR_INVALID_PARAMETER`); the session was not started. Follow-up confirmed there were no residual DotOPPO sessions, the service was still Running, and the Bluetooth Policy Operational channel had been restored to its prior disabled state.
- Corrected to a `logman create trace ... -pf` provider list. The provider list has one provider per line: BTHPORT raw HCI/L2CAP mask `0xE000000000000000`, and Bluetooth Policy mask `0xffffffffffffffff`, both level `0xff`. Microsoft's `logman create trace` documentation specifies `-pf` for multiple providers and one provider per line: https://learn.microsoft.com/windows-server/administration/windows-commands/logman-create-trace
- `logman create` returned exit 0; `logman query -ets` confirmed `DotOPPOReadySmoke` active. After a 3-second idle interval, `logman stop` returned exit 0 and the session was absent.
- `tracerpt` decoded the resulting 8 KiB ETL: 2 EventID 0 session headers, 0 Bluetooth payload records; 0 events lost. This is expected for an idle smoke and validates capture setup only. It does not prove the provider will emit records for the Settings click.
- The guest provider file is `C:\A2DP-Research\oppo-tests\providers-smoke.txt`; the idle ETL/XML/summary remain under the same test directory on the VM and are not published because they contain no useful payload.

Reusable sanitized provider list: [`ETW-PROVIDERS-OPPO-HCI-POLICY.txt`](ETW-PROVIDERS-OPPO-HCI-POLICY.txt). Next capture should remain bounded and be synchronized with a single Settings Connect while the earbuds are confirmed awake; require actual provider payload records before attributing the result.
