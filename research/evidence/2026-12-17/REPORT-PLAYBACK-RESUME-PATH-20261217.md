# Playback idle/resume source map — 2026-12-17

## Scope

Static map of the installed-baseline 1.6 playback state machine to interpret the owner’s current post-reboot listening check and the existing read-only playback sampler. This is source analysis, not runtime evidence. No driver, service, guest, Bluetooth, pairing, or physical-host state changed.

## Current 1.6.x service flow

- The session consumes a WaveRT `AudioFormat` command in `service/src/session.cpp:836-864`. It logs PCM running plus signalling, media, endpoint and streaming prerequisites. A true PCM-running transition clears the idle timer, may reconfigure the rate, and attempts stream resume when not already streaming. A false transition starts the idle timer and clears pending playback retries.
- The main loop retries `request_stream_resume()` only while PCM is still running, signalling and media channels are open, the audio endpoint is ready, the stream is not active, and the user has not explicitly disconnected (`session.cpp:1090-1094`). `PlaybackResumeRetry` spaces a failed attempt by 2,000 ms (`service/src/playback_retry.h:8-27`).
- The main loop calls `suspend_stream()` after 3,000 ms of continuous PCM idle (`session.cpp:19`, `:1095-1097`). That stops the local encoder before requesting AVDTP SUSPEND.
- On playback demand, `start_stream()` requires live signalling, media, endpoint readiness and no explicit Disconnect (`session.cpp:636-639`). If the SEP remains STREAMING after a lost/failed idle SUSPEND, it requests SUSPEND first; it does not synthesize OPEN or send START until the observed SEP state is OPEN (`:643-660`). It then issues START and distinguishes local send failure, peer REJECT/GENERAL_REJECT, timeout and a failure without an AVDTP response (`:661-687`).
- The PCM and media diagnostic counters added to `Trace-SettingsBluetoothAudio.ps1` can distinguish local PCM demand from stream setup and actual media traffic: PCM running transitions, PCM-triggered START completion, PCM_START/READ failures, media payload submit failures, L2CAP completion deltas, and queued packet/byte totals.

## Interpretation for the pending listening result

- Audible sound after reboot validates the existing installed combination for that moment only; it does not validate case wake, Settings reconnect, or idle resume.
- If playback is silent, the next useful evidence is a synchronized read-only sample during the playback attempt. `PCM running=1` with missing signalling/media/endpoint prerequisite localizes before AVDTP START; repeated START failures with all prerequisites true localize at AVDTP response/transport; successful START plus increasing media bytes but no sound points later than local START and requires the synchronized peer/endpoint/audio observation. A moving Windows level meter alone is not proof of media transmission.
- For idle resume, retain one continuous session: play audibly, stop for more than 3 seconds, then play again. Expect PCM running `1→0→1`, one SUSPEND after the idle threshold, and a new accepted START before transmitted media resumes. Record exact times and whether the owner hears sound. The present source logic and its unit test do not prove that the live Windows callback and Bluetooth peer follow these transitions.

## Evidence limits

The current worktree includes later ACL/persisted-connect-intent and diagnostic changes than the installed service .21. A source diff against the parent of `e7a273d` (`77f06a9`) shows no changes to the `AudioFormat` idle timer, `start_stream`, `request_stream_resume`, `suspend_stream`, or the 3-second idle / 2-second retry decisions; those playback transitions are present in the pre-persistence baseline source as well. This is a source diff, not a verified binary-to-source identity proof.

No current post-reboot listening result has been reported yet, and no live trace was taken in this audit. Do not infer that this path fixed the owner’s earlier loss of audio.
