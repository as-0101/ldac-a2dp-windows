# OpenA2DP HFP SCO transport v1 — offline prototype

Baseline for the separate headset branch:
`3afaac74c0e7c52b4a8cb0cb3b844e4178b0f008`, PR #9 source snapshot. This
add-only prototype does not build with or change any OpenA2DP target. That source
baseline is not a claim about the version of the service installed on a guest.
Do not deploy this prototype or publish it as a signed/working driver.

## Integration contract

- The caller has already verified a single paired BR/EDR headset and selected
  a nonzero, monotonically increasing 64-bit session generation at HFP
  service-level connection readiness. Start opens exactly that peer. Neither
  the RFCOMM listener nor Windows KS/MMDevice registration belongs here.
- The two PCM callouts accept sample counts, not byte counts: mono 8,000 Hz,
  signed 16-bit samples, little-endian bytes on Windows. They copy; never retain
  the pointer. Return the actual count (0 .. requested); overflow drops new
  capture samples. Playback starvation is zero-padded; missing or malformed RX
  is never presented to the application as microphone input.
- Call all entrypoints from one serialized passive pump, including completions
  and stop notifications. No function allocates dynamically or sleeps. The
  backend copies request metadata, then posts exactly one terminal completion
  per accepted request, even if cancel raced. `submit==0` means no request or
  buffer borrow. The transport borrows RX/TX storage until the POSTED completion
  after actual hardware/IRP access ends; neither cancel nor elapsed time releases
  it. Neither backend nor callouts can synchronously enter this engine.
- Two independently owned RX slots, one TX slot, one control slot. Pump after
  connection, completions and producer wakeups. A completed later RX waits for
  the older read so completion order cannot reorder PCM. The WDK adapter must
  establish that the stream is assigned in request submission order, or deliver an
  ordered byte stream before adapting to this contract. This does not assert that
  any installed Windows Bluetooth controller enforces such ordering.
- Stop/unplug invalidates PCM delivery immediately for that generation, cancels
  accepted reads/writes/open, waits for their terminal completions, then closes
  once. A successful late OPEN is closed after stop. Late/duplicate completions
  cannot overwrite the next session. Retry uses a new generation after IDLE.
  Failed CLOSE quarantines the handle; no free/reuse or blind retry, and a live
  adapter must supply a provable terminal removal/rundown path. Detach/reset the
  rings only once the SCO engine is releasable and endpoint worker is quiesced.

## WDK adapter contract — not implemented here

1. On a separately scoped HFP devnode under the Bluetooth stack, query
   `GUID_BTHDDI_PROFILE_DRIVER_INTERFACE` from the lower target and use the WDK
   definitions. Run `BRB_SCO_GET_SYSTEM_INFO`: record SCO/eSCO flags,
   MaxChannels, TransferUnit, PacketTypes and DataFormats. Treat 0xffff fields per
   the documentation, not as proven latency/capacity. No use of guessed sizes
   or default audio format when target geometry is not verified.
2. Only after matching authenticated HFP SLC and an explicit audio-open request,
   map OPEN to `BRB_SCO_OPEN_CHANNEL` on the exact peer; for a later inbound path
   implement registered server plus OPEN_CHANNEL_RESPONSE separately. Prefer
   CVSD air coding with requested local linear two's-complement 16-bit format
   when capability-confirmed. Read/write use `BRB_SCO_TRANSFER`,
   `SCO_TRANSFER_DIRECTION_IN/OUT`, one of Buffer or BufferMDL; CLOSE maps to
   `BRB_SCO_CLOSE_CHANNEL`. Submit through
   `IOCTL_INTERNAL_BTH_SUBMIT_BRB`, not a user-mode SCO socket. Two armed
   reads avoid the documented unbuffered receive gap. Use nonpaged request and
   packet memory; maintain callback references and release only after rundown.
   Map every actual NTSTATUS and device removal reason; the adapter must
   explicitly determine the valid completed byte count, never infer requested
   length equals completed length. For stop, request cancellation and use the
   documented flush operation where applicable; expiry is not proof of safe free.
   Only map CLOSE to `GONE_QUIESCED` with affirmative lower-stack removal and
   completed request/callback drain. A driver wrapper needs an explicit bounded
   fault path and test coverage for terminal cancellation.
3. HFP selects the **air** codec, not necessarily the bytes returned by WDK
   TRANSFER; the host audio bed could be local S16 or a different representation.
   Choose PCM pass-through only when actual BRB contract and target measurements
   prove the representation, byte order and sizes. Otherwise use a validated
   separate conversion. The test's LE converter is only for synthetic mock data.
   No CVSD wire codec, mSBC negotiation, real BRB adapter, registry/INF, signing,
   or hardware proof is included. The scalar frame bounds (160 samples, 512
   transport bytes) are prototype parameters, not hardware claims.

References: [Bluetooth HFP 1.8](https://www.bluetooth.com/specifications/specs/hands-free-profile-1-8/),
[Windows SCO capability](https://learn.microsoft.com/windows-hardware/drivers/ddi/bthddi/ns-bthddi-_brb_sco_get_system_info),
[OPEN format and callback](https://learn.microsoft.com/windows-hardware/drivers/ddi/bthddi/ns-bthddi-_brb_sco_open_channel),
[SCO transfer and receive queue](https://learn.microsoft.com/windows-hardware/drivers/ddi/bthddi/ns-bthddi-_brb_sco_transfer),
[disconnect callback](https://learn.microsoft.com/windows-hardware/drivers/bluetooth/supporting-bluetooth-event-notifications).

## Build-only verification

```sh
cc -std=c11 -O2 -Wall -Wextra -Wconversion -Wshadow -Werror -pedantic hfp_sco.c test_hfp_sco.c -o test_hfp_sco
./test_hfp_sco
cc -std=c11 -O1 -g -Wall -Wextra -Wconversion -Wshadow -Werror -pedantic -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie hfp_sco.c test_hfp_sco.c -o test_hfp_sco_san
ASAN_OPTIONS=detect_leaks=0 ./test_hfp_sco_san
```

The hosted tracer blocks LeakSanitizer; address/undefined behavior checks remain
active, and the transport uses no dynamic allocation. A Windows-native equivalent
to try in the existing x64 Developer Command Prompt (not run by this work):
`cl /nologo /std:c11 /W4 /WX hfp_sco.c test_hfp_sco.c /Fe:test_hfp_sco.exe`.
Run only the executable mock tests, never stage a driver.

Acceptance later: Windows mock tests, target adapter and verified trusted package,
observed SCO duplex (a known render signal genuinely heard on the earbuds and a
known separate acoustic input genuinely recovered), then local WASAPI capture of
the correct OPPO endpoint with simultaneous voice playback and recovery of A2DP
stereo after the call. No reboot, signature change, or touching installed A2DP
is authorized by this source artifact.
