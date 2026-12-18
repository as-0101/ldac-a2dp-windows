# SCO KMDF backend for Server 2022 — compile-only candidate

Base of the add-only/research change: `0254fdbd37575fbbf074752bfb07257f5d8306b3`.
No DriverEntry, INF, bind action, registry setting, service or A2DP build-list
change is included. Never add this backend to the working audio transport. The
host mock exercises the same adapter source through synthetic WDF and BRB
functions, not native Windows.

## Driver owner contract

1. On a future **separate** HFP profile devnode, obtain the documented
   `GUID_BTHDDI_PROFILE_DRIVER_INTERFACE`, and pass a referenced lower
   `WDFIOTARGET` and this driver's WDM device object. Create adds its own
   WDF, WDM and profile interface references. All public operations,
   including event waiting/draining, are serialized by one PASSIVE owner.
   Its PCM callbacks copy integer samples; they do not reenter the adapter.
2. Query system SCO capabilities with a bounded cancellation request
   (`BRB_SCO_GET_SYSTEM_INFO`, a Windows timeout does not prove the lower
   stack has already quiesced). If the exact target supports CVSD, validate
   actual local packet geometry/data format, true completion byte count
   separately for RX and TX, and that payloads are assigned in request
   submission order. Leave the verified flags and length selectors
   disabled by default until measured on that exact stack/controller.
   The legacy DDI wording around I/O Information is not proof that it
   reports audio data bytes. Record both Information and BRB BufferSize
   rather than substituting requested length for a successful transfer.
3. After authenticated HFP SLC and an explicit audio-open request from the
   call owner, Start submits one outbound OPEN. The WDK configuration asks
   for CVSD on air and linear signed 16-bit local audio. This request is not
   proof of the bytes the controller returns. There is no inbound listener,
   HFP codec implementation, mSBC, voice mixing, or audio endpoint registration.
   WDF completions do not call PCM. The PASSIVE owner waits on ReadyEvent
   and calls Service; Service processes ordered results and primes two RX
   plus one TX. Arm the service before entering a live session. The existing
   adapter allocates one short-lived WDF request/BRB per transfer; latency
   and queue depth are lab gates, not release claims.
4. WDF request objects and allocated BRBs are owned through completion.
   The completion removes any cancellation borrow under the spin lock,
   cleans native resources, publishes a copied result and stops touching
   the adapter. Cancel temporarily references the request under the lock
   and calls the framework unlocked; synchronous completion is allowed.
   An accepted request continues to borrow the engine packet until it
   reports terminal completion. A physical disconnect/BeginRemoval
   stops admission and PCM delivery; it does not free a borrowed buffer.
   We did not add a live flush loop. If a lower stack never completes a
   cancelled request, report a blocked drain and retain the buffer;
   a later bounded, tracked BRB_SCO_FLUSH_CHANNEL watchdog on an eligible
   stack may be used for recovery, not to certify rundown.
5. Close is explicit only after the engine drains. A close error, including
   STATUS_DEVICE_NOT_CONNECTED, quarantines the session. A successful Close
   alone also does not prove when the last native indication can use
   its registration context. This candidate owns one OPEN generation.
   Destruction after an accepted OPEN is allowed only after the driver
   owner confirms the lower target is permanently removed with indication
   callbacks drained, separately checks receipt of all WDF completions
   and SCO Add/Release reference pairs, and has stopped use of ReadyEvent.
   Call ConfirmLowerGone with that evidence, then Destroy. Start cannot
   reopen that retired backend. A release driver needs a verified
   normal-call unregister/rundown path to recycle sessions without removing
   the radio. Do not weaken this gate to get around STATUS_DEVICE_BUSY.

References: [Bluetooth driver interface](https://learn.microsoft.com/windows-hardware/drivers/ddi/bthddi/ns-bthddi-_bth_profile_driver_interface),
[BRB transfer](https://learn.microsoft.com/windows-hardware/drivers/ddi/bthddi/ns-bthddi-_brb_sco_transfer),
[BRB transfer status](https://learn.microsoft.com/previous-versions/ff536629(v=vs.85)),
[SCO indication references](https://learn.microsoft.com/windows-hardware/drivers/ddi/bthddi/ne-bthddi-_sco_indication_code),
[WDF cancellation synchronization](https://learn.microsoft.com/windows-hardware/drivers/wdf/synchronizing-cancellation-of-sent-requests).

## Verified host check

From research/hfp-sco-prototype (GCC and G++ 14.2, Linux):
```sh
cc -std=c11 -Wall -Wextra -Werror -Wconversion -Wshadow -pedantic -c hfp_sco.c -o sco.o
c++ -std=c++17 -DHFP_WDK_HOST_MOCK -Wall -Wextra -Werror -Wconversion -Wshadow -pedantic wdk/hfp_wdk.cpp wdk/tests/test_wdk.cpp sco.o -o test_wdk
./test_wdk
cc -std=c11 -Wall -Wextra -Werror -Wconversion -Wshadow -pedantic hfp_sco.c test_hfp_sco.c -o test_sco
./test_sco
```
The same tests also ran with ASan/UBSan. LeakSanitizer cannot run under the host
trace; the fake backend asserts its resource balances. Scheduler enumeration
is synthetic, not a multicore Windows/Driver Verifier run.

## Next, compile objects on the already provisioned WDK build environment

This command is a handoff, **not yet run**. In the already configured Visual
Studio x64 Developer Command Prompt with the existing SDK/WDK 10.0.26100.0
and compatible KMDF include directory, from research/hfp-sco-prototype:
```bat
call wdk\compile-wdk-objects.cmd "%WindowsSdkDir%Include%WindowsSDKVersion%" "<existing-WDF-include-dir-containing-wdf.h>" "<fresh-output-directory>"
```
If WindowsSDKVersion ends with a backslash it is accepted. Use the KMDF include
already selected by the existing WDK project; don't download or install another
toolchain. The command emits only C11 and C++17 object files, with no link,
signing, guest access, installer or global build configuration changes.
A real source compile, verified signed separate driver, safe runtime
callback teardown, RF/CVSD validation and Windows capture remain red gates.
