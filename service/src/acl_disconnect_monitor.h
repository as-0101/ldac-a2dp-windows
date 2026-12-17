// SPDX-License-Identifier: MIT
#pragma once

namespace oa2dp {

// Count only authoritative successful API responses that report ACL down.
// Query failures are unknown and break the consecutive-negative streak.
class AclDisconnectMonitor final {
public:
    explicit constexpr AclDisconnectMonitor(unsigned confirm_samples) noexcept
        : confirm_samples_(confirm_samples ? confirm_samples : 1) {}

    bool observe(bool query_succeeded, bool connected) noexcept
    {
        if (!query_succeeded || connected) {
            disconnected_samples_ = 0;
            return false;
        }
        if (++disconnected_samples_ >= confirm_samples_) {
            disconnected_samples_ = 0;
            return true;
        }
        return false;
    }

    void reset() noexcept { disconnected_samples_ = 0; }
    unsigned pending_samples() const noexcept { return disconnected_samples_; }

private:
    const unsigned confirm_samples_;
    unsigned disconnected_samples_ = 0;
};

} // namespace oa2dp
