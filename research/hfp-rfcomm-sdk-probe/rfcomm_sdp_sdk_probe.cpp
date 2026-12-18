#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2bth.h>
#include <bluetoothapis.h>
#include "rfcomm_sdp_probe.h"

#include <cstdint>

namespace {

// Compile-time API contract only. These function pointers are never invoked.
using LookupBeginFn = decltype(&WSALookupServiceBeginW);
using LookupNextFn = decltype(&WSALookupServiceNextW);
using LookupEndFn = decltype(&WSALookupServiceEnd);
using SetServiceFn = decltype(&WSASetServiceW);
using SocketFn = decltype(&::socket);
static_assert(sizeof(SOCKADDR_BTH) > sizeof(SOCKADDR), "Bluetooth sockaddr missing");
static_assert(AF_BTH != 0 && NS_BTH != 0, "Bluetooth namespace declarations missing");

// A deterministic address builder used by tests. It refuses zero addresses and
// RFCOMM server channels outside the Bluetooth-defined 1..30 range.
bool make_rfcomm_address(uint64_t address, uint32_t channel, SOCKADDR_BTH &out)
{
    if (address == 0 || channel == 0 || channel > 30)
        return false;
    out = {};
    out.addressFamily = AF_BTH;
    out.btAddr = address;
    out.port = channel;
    return true;
}

} // namespace

int main()
{
    // Reference symbols so the compile/link probe checks the SDK import library
    // surface without initiating WSAStartup, SDP queries, RFCOMM, or radio I/O.
    volatile LookupBeginFn lookup_begin = &WSALookupServiceBeginW;
    volatile LookupNextFn lookup_next = &WSALookupServiceNextW;
    volatile LookupEndFn lookup_end = &WSALookupServiceEnd;
    volatile SetServiceFn set_service = &WSASetServiceW;
    volatile SocketFn socket_fn = &::socket;
    (void)lookup_begin; (void)lookup_next; (void)lookup_end;
    (void)set_service; (void)socket_fn;

    SOCKADDR_BTH address{};
    if (!make_rfcomm_address(0x112233445566ULL, 7, address) ||
        make_rfcomm_address(0, 7, address) || make_rfcomm_address(1, 31, address))
        return 1;

    hfp_probe::Attempt attempt(100);
    attempt.start(0xfffffff0u); // check DWORD tick wrap
    if (attempt.poll(0x10u) != hfp_probe::Result::Pending)
        return 2;
    if (attempt.poll(0x54u) != hfp_probe::Result::TimedOut)
        return 3;
    attempt.start(100);
    attempt.complete(false);
    if (attempt.result() != hfp_probe::Result::Refused)
        return 4;
    attempt.start(200);
    attempt.complete(true);
    if (attempt.result() != hfp_probe::Result::Connected)
        return 5;
    attempt.start(300);
    attempt.cancel();
    if (attempt.poll(500) != hfp_probe::Result::Cancelled)
        return 6;
    return 0;
}
