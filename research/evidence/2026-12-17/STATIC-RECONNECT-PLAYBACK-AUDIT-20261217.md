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

The code therefore separates a silent-but-present endpoint from a lost Bluetooth profile. User-confirmed audio is still required after each transition; endpoint state and the Windows meter alone do not establish sound from the physical earbuds.

## Windows KS contract and existing discriminator

Microsoft documents `KSPROPERTY_ONESHOT_RECONNECT` as a filter-targeted GET with no payload. `STATUS_SUCCESS` means the audio driver attempted the transition, not that the remote device connected. Candidate 1.6.0.21 registers the property on topology and wave filters, and its handler enqueues a service action. The existing route counters expose request, queue acceptance/rejection, and service action consumption.

Consequently the next useful live discriminator is one marked Settings Connect while the earbuds are awake: compare the KS request/queue/action counter deltas, Bluetooth ACL state, L2CAP open result, PnP/session transitions, and actual endpoint/audio result. A screenshot of the resulting Settings label is not enough. No such request was made in today's closed-case passive sample.

## References

- [KSPROPERTY_ONESHOT_RECONNECT](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/ksproperty-oneshot-reconnect)
- [KSPROPSETID_BtAudio](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/kspropsetid-btaudio)
