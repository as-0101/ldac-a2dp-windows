// SPDX-License-Identifier: MIT
#include "reconnect_policy.h"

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
    check(oa2dp::decode_connect_preference(0) ==
              oa2dp::ProfileConnectPreference::Unspecified,
          "persisted unspecified value remains idle after unpair");
    check(oa2dp::decode_connect_preference(1) ==
              oa2dp::ProfileConnectPreference::AutoReconnect,
          "persisted auto reconnect value is restored");
    check(oa2dp::decode_connect_preference(2) ==
              oa2dp::ProfileConnectPreference::UserDisconnected,
          "persisted manual disconnect value is restored");
    check(oa2dp::decode_connect_preference(99) ==
              oa2dp::ProfileConnectPreference::UserDisconnected,
          "unknown persisted preference fails closed");

    oa2dp::ProfileConnectIntent intent;

    // A newly paired, disconnected peer is not contacted without a user/stack intent.
    // This preserves the distinction between pairing and an active audio connection.
    check(!intent.should_attempt(false, false), "fresh idle peer remains idle");

    // Settings Connect arms the profile until success; a failed open does not consume it.
    // The next reconnect poll can therefore retry a transient L2CAP error.
    intent.settings_connect();
    check(intent.armed(), "settings connect arms intent");
    check(intent.should_attempt(false, false), "connect intent attempts while ACL is false");
    check(intent.should_attempt(false, false), "failed attempt keeps retry eligible");

    // Link loss does not erase established intent, allowing the case-to-ear cycle to recover.
    // Only the explicit Windows Disconnect action can suppress that recovery.
    intent.observe_acl_connected();
    check(intent.armed(), "connected ACL arms profile intent");
    check(intent.should_attempt(false, false), "link loss preserves auto reconnect intent");
    intent.settings_disconnect();
    check(intent.manually_disconnected(), "settings disconnect latches user choice");
    check(!intent.armed(), "settings disconnect disarms profile intent");
    check(!intent.should_attempt(false, false), "disconnect blocks while ACL is false");
    check(!intent.should_attempt(false, true), "disconnect blocks while ACL is true");

    // Audio demand arms only an implicitly connected profile; it cannot override a manual choice.
    // The latch clears only when the user explicitly presses Connect again.
    intent.observe_audio_demand();
    check(!intent.should_attempt(false, true), "audio demand respects manual disconnect");
    intent.settings_connect();
    check(!intent.manually_disconnected(), "new connect clears disconnect latch");
    check(intent.should_attempt(false, false), "new connect restores retries");
    check(!intent.should_attempt(true, false), "open signalling is not opened twice");

    intent.reset();
    check(!intent.armed() && !intent.manually_disconnected(), "session reuse resets intent");

    // A recreated Session restores persisted policy without conflating pairing with intent.
    intent.restore(oa2dp::ProfileConnectPreference::AutoReconnect);
    check(intent.armed() && intent.should_attempt(false, false),
          "restored auto preference retries after session recreation");
    intent.restore(oa2dp::ProfileConnectPreference::UserDisconnected);
    check(intent.manually_disconnected() && !intent.should_attempt(false, true),
          "restored disconnect latch blocks retries even with ACL");
    intent.restore(oa2dp::ProfileConnectPreference::Unspecified);
    check(!intent.armed() && !intent.manually_disconnected() &&
              !intent.should_attempt(false, false),
          "unspecified preference preserves paired-idle behavior");
    return failures == 0 ? 0 : 1;
}
