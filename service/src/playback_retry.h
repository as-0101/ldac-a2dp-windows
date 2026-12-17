// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>

namespace oa2dp {

// A resumed Windows PCM stream may need more than one AVDTP recovery attempt.
// Keep retries spaced and wrap-safe so transient SUSPEND failures cannot strand playback.
class PlaybackResumeRetry final {
public:
    static constexpr std::uint32_t kRetryIntervalMs = 2000;

    void reset() noexcept { retry_at_ = 0; }

    bool due(std::uint32_t now) const noexcept
    {
        return retry_at_ == 0 || static_cast<std::int32_t>(now - retry_at_) >= 0;
    }

    bool pending() const noexcept { return retry_at_ != 0; }

    void attempted(std::uint32_t now, bool started) noexcept
    {
        retry_at_ = started ? 0 : now + kRetryIntervalMs;
    }

private:
    std::uint32_t retry_at_ = 0;
};

} // namespace oa2dp
