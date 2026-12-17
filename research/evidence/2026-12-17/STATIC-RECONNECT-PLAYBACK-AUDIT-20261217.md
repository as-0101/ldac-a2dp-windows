# Static reconnect and playback lifecycle audit — 2026-12-17

## Source reviewed

Branch `research/oppo-reconnect-intent-1621`, candidate 1.6.0.21 sources. No driver, service, or VM configuration changed in this audit.

## Reconnect intent and PnP lifetime

`Session::reset_runtime_state()` resets `connect_intent_`. `Session::start()` calls this function on every worker start. `DeviceManager::remove()` removes and destroys that Session after stopping it; a subsequent transport-interface arrival constructs a new Session with a default, unarmed intent. Thus a PnP interface removal/arrival can discard both the desired reconnect intent and the manual-Disconnect latch. The code comment that intent survives link loss is true only while the same Session object remains alive. The 02:02 VM trace demonstrated an interface removal/arrival and session recreation, but did not establish which user action caused it or whether preserving intent there is the right policy.

This is a credible code boundary to test against the user's case/wake and manual-Disconnect symptoms, not yet a confirmed root cause. Blindly preserving intent across interface removal could start retries while the earbuds are asleep in the closed case, and could carry a prior manual Disconnect into a re-pair. Keep the behavior unchanged until an awake-device trace establishes the sequence and desired state transition.

## Playback stop/resume path

- Local PCM `Running=0` records an idle timestamp; after 3 seconds the service stops packet production and sends AVDTP SUSPEND.
- Local PCM `Running=1` with signaling/media channels still open attempts AVDTP START immediately. If the peer/session state still says STREAMING while local streaming stopped, the service first requests SUSPEND, then START.
- A failed resume is retried every 2 seconds only while PCM is still running and signaling/media/audio endpoint are all ready.
- If either Bluetooth signaling or media has already closed, this is no longer a playback-resume path; it depends on the separate profile reconnect state and ACL.

### PCM underrun versus session teardown

The driver-side `Oa2dpRingRead` returns `STATUS_SUCCESS` with zero copied bytes when fewer than the requested PCM frames are buffered. `AudioEndpoint::read_pcm` maps that to `0`, and `stream_loop` sleeps briefly and retries while `streaming_` remains set. A normal empty-ring interval therefore does not, by itself, tear down the Bluetooth session.

The distinct failure path is an IOCTL error or an unexpected partial frame count: `read_pcm` returns `-1`, `stream_loop` logs `PCM read failed; ending session without using stale memory`, posts `DeviceGone`, and the session worker stops. On the next trace, this exact log/event ordering separates a ring underrun from a PCM endpoint/control failure that destroys the profile session. A silent but still-running session should instead be localized through the AVDTP START result, `streaming <codec>` entry, and media TX evidence; the Windows meter alone remains insufficient.

This is source-derived behavior, not evidence that the user's reported silence followed either path. No source behavior or driver was changed in this audit.

The code therefore separates a silent-but-present endpoint from a lost Bluetooth profile. User-confirmed audio is still required after each transition; endpoint state and the Windows meter alone do not establish sound from the physical earbuds.

## Windows KS contract and existing discriminator

Microsoft documents `KSPROPERTY_ONESHOT_RECONNECT` as a filter-targeted GET with no payload. `STATUS_SUCCESS` means the audio driver attempted the transition, not that the remote device connected. Candidate 1.6.0.21 registers the property on topology and wave filters, and its handler enqueues a service action. The existing route counters expose request, queue acceptance/rejection, and service action consumption.

Consequently the next useful live discriminator is one marked Settings Connect while the earbuds are awake: compare the KS request/queue/action counter deltas, Bluetooth ACL state, L2CAP open result, PnP/session transitions, and actual endpoint/audio result. A screenshot of the resulting Settings label is not enough. No such request was made in today's closed-case passive sample.

## Capture readiness and interpretation of prior trials

Read-only metadata from the current WIN2022-CODEX guest at 10:41 (+03) confirms transport and audio drivers 1.6.0.21 and `oa2dpsvc` Running. The `Microsoft-Windows-Bluetooth-Policy/Operational`, `Microsoft-Windows-BTH-BTHPORT/HCI`, and `Microsoft-Windows-BTH-BTHPORT/L2CAP` event channels are all disabled. The Bluetooth Policy manifest defines Event 9 for successful remote-device connection and Event 10 for failed connection attempts. This explains why channel-based Event Log review can be empty; a separate ETW provider session also previously produced headers only, so those headers are not evidence of no Bluetooth activity.

Prior evidence in `research/reports/OPPO-1.6.0-RECONNECT-INTENT-CANDIDATE-20261216.md` distinguishes two control paths. The direct KS reconnect GET reached the handler/service, retried L2CAP opens about every 5.1–5.3 seconds for 51 seconds with Bluetooth ACL false, and a KS Disconnect then stopped new opens after the one in-flight attempt completed. By contrast, the prior native Settings clicks did not produce a service log/counter change or ACL transition. These are not equivalent tests: the direct KS test validates the driver-to-service retry/latch path, but the Settings route remains outside that proven boundary. The retry-frequency evidence came from an in-case test with lid position unconfirmed and did not retain CPU load during retries.

For the next awake-peer Settings test, the guest capture must temporarily enable those three event channels, save their prior enabled states, record Bluetooth Policy Events 9/10 and relevant Kernel-PnP events, and restore the original channel states at the end. Preserve only sanitized fields: Policy event payloads can include a remote-device identity. In parallel, record the OpenA2DP BtAudio counter/action deltas and the user's exact click time. Do not issue a direct KS reconnect in that window.

## References

- [KSPROPERTY_ONESHOT_RECONNECT](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-reconnect)
- [KSPROPSETID_BtAudio](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/kspropsetid-btaudio)
