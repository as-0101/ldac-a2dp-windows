# TASK011 R1 source checkpoint — 2026-12-04

Owner screenshots show OPPO Enco Buds2 and Xiaomi Soundbar 2.0 property-function lists with OpenA2DP Bluetooth Audio Transport and audio/headphone functions; each parent card reports “Device is working properly.” This confirms enumerated function nodes only, not per-child ProblemCode, live ACL/AVDTP, render endpoint or PCM flow. The latest reported two-device/no-audio condition remains unresolved.

An isolated local source copy was created from the previous KS-controls candidate; the original and KS candidate remain untouched. Changes in this copy:
- IOCTL ABI v4 adds a channel generation token to OPEN results/events and CLOSE input.
- The driver returns STATUS_NOT_FOUND for stale-generation CLOSE rather than reporting success against a potentially newer channel.
- The service preserves channel state when close fails, retries up to five times with backoff, gates stream/reconnect while teardown is pending, filters stale close events, and publishes disconnected only after confirmed closure.
- A user reconnect action re-arms a bounded retry batch.
- Added compile-time regression assertions for BUSY→retry success, stale-generation close, and stale close-event filtering.

Validation: Clang 23.1.6 compiled the regression translation unit with C++17, -Wall -Wextra -Werror, and -fsyntax-only; constexpr assertions passed. Full MSVC/WDK build and runtime test are not complete: this executor has no CMake or MSVC C++ runtime headers. TCP 5985 to WIN2022-CODEX 192.168.0.180 remains unavailable. No VM/device/service/driver/pairing/security or physical-host changes were made. Do not load this candidate. Next: review races and complete full build in the authorized Windows toolchain context, then test under the existing crash/rollback gate.

Local candidate: C:\A2DP-Research\BC1-source-teardown-retry
