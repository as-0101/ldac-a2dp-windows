# SCO to HFP PCM integration proof (no hardware)

Pinned source base: `1e10214c3f2958e7df07012a8caa22bbe584fe1e`. This add-only directory
is not connected to an A2DP/HFP installation or a repository build list.

`pcm_join.cpp` connects the published SCO `hfp_sco_pump_ops` to the published kernel
`CapturePipe` and gives WaveRT render an independent bounded queue. Counts are
mono 8 kHz s16 samples, one sample per frame, never SCO bytes. Both queues return
actual counts. Audio buffers and the join live in nonpaged memory until native
SCO requests/indication callbacks and Windows wave callbacks are all drained.

1. Initialize and pin one `Pcm` per endpoint at PASSIVE before exposing any callback.
2. Use `TransportOps` at SCO creation. Call Start only with the correct session's
   **observed** SCO_RUNNING (e.g. HfpWdkState after servicing OPEN), not on an
   RFCOMM handshake or queued OPEN. HFP provider, bonded peer, signed install
   and ordinary native SCO callback lifetime still require separate proof.
3. Send local rendered samples to QueueRender; use CaptureToDma from the exact
   capture endpoint (one guarded API, do not access Mic directly). If false,
   do not advance/publish a DMA result. In a running period, nonzero StarvedFrames
   means explicit lack of received samples; it is not proof of captured voice.
   DMA publication/stream memory barriers and notification remain with WaveRT.
4. Serialize Start/Stop under the lifecycle owner. Close the join first with
   Stop, then stop/cancel SCO and the renderer/timer. Call ConfirmDrained with
   affirmative independent evidence of both terminal native request/indication
   callback closure and WaveRT callback drain. An elapsed timeout or the portable
   engine's IDLE alone is not native closure. Preserve the object and generation
   through failed close or outstanding callbacks. Future calls use a strictly
   greater generation. Do not interpret the two booleans as a native sensor.
5. Closure/order in this prototype is join lock -> capture pipe lock; no code calls
   back or waits under either. For native integration, validate actual PASSIVE/DPC
   context, bounded copy time, external DMA publication ordering and no reverse
   lock acquisition. This is not an installed endpoint or live call proof.

Production gate: build all C/WDK C++ objects, run a real signed adapter/capture pair,
observe genuine duplex and identify a local OPPO WASAPI capture endpoint. Validate
speech plus an off/muted control. An audio level bar alone is not enough.

## Reproduce offline from this directory

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -c ../hfp-sco-prototype/hfp_sco.c -o sco.o
c++ -std=c++17 -O2 -Wall -Wextra -Werror -Wconversion -Wshadow -pedantic -I../hfp-capture-prototype/km-tests -c pcm_join.cpp -o join.o
c++ -std=c++17 -O2 -Wall -Wextra -Werror -Wno-unknown-pragmas -pedantic -I../hfp-capture-prototype/km-tests -c ../hfp-capture-prototype/driver/hfp_capture_km.cpp -o capture.o
c++ -std=c++17 -O2 -Wall -Wextra -Werror -Wconversion -Wshadow -pedantic -I../hfp-capture-prototype/km-tests test_join.cpp sco.o join.o capture.o -o test_join
./test_join
```

The original capture source has MSVC's `#pragma code_seg`; GCC suppresses only
unknown pragmas on that translation unit. The captured payload comes from a
synthetic SCO transport (not Bluetooth/CVSD), the capture DMA math is the exact
published code, and the kernel lock headers are host shims.
