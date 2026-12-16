// SPDX-License-Identifier: MIT
#include "playback_retry.h"

#include <cstdio>

namespace {
int failures = 0;

void check(bool condition, const char *label)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL %s\n", label);
        ++failures;
    }
}
} // namespace

int main()
{
    oa2dp::PlaybackResumeRetry retry;

    // A pending playback demand may retry immediately after its channels are ready.
    // This covers audio demand that arrived before media negotiation completed.
    check(retry.due(100), "fresh resume is immediately eligible");

    // Failed AVDTP recovery is paced so a missing acknowledgement cannot spin the loop.
    // The deadline becomes eligible at exactly the configured retry interval.
    retry.attempted(1000, false);
    check(retry.pending(), "failed resume retains pending retry");
    check(!retry.due(2999), "failed resume waits for interval");
    check(retry.due(3000), "failed resume retries at deadline");

    // A successful START removes the pending retry; a fresh PCM demand can arm it again.
    // Unsigned subtraction keeps the same deadline check correct across GetTickCount wrap.
    retry.attempted(3000, true);
    check(!retry.pending(), "success clears retry deadline");
    retry.attempted(0xFFFFFF00u, false);
    check(!retry.due(0xFFFFFFFFu), "wrapped deadline not early");
    check(retry.due(0x000006D0u), "wrapped deadline expires correctly");
    retry.reset();
    check(retry.due(0), "reset clears retry deadline");

    return failures == 0 ? 0 : 1;
}
