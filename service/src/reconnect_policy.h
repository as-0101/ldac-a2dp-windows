// SPDX-License-Identifier: MIT
#pragma once

namespace oa2dp {

enum class ProfileConnectPreference : unsigned long {
    Unspecified = 0,
    AutoReconnect = 1,
    UserDisconnected = 2,
};

constexpr ProfileConnectPreference decode_connect_preference(unsigned long value) noexcept
{
    switch (value) {
    case static_cast<unsigned long>(ProfileConnectPreference::Unspecified):
        return ProfileConnectPreference::Unspecified;
    case static_cast<unsigned long>(ProfileConnectPreference::AutoReconnect):
        return ProfileConnectPreference::AutoReconnect;
    case static_cast<unsigned long>(ProfileConnectPreference::UserDisconnected):
        return ProfileConnectPreference::UserDisconnected;
    default:
        // Fail closed for unknown persisted values.
        return ProfileConnectPreference::UserDisconnected;
    }
}

// A successful Connect remains the user's desired profile state across a transient link loss.
// Only an explicit Windows Disconnect clears that intent and blocks ACL-driven retries.
class ProfileConnectIntent final {
public:
    void reset() noexcept
    {
        manually_disconnected_ = false;
        armed_ = false;
    }

    void settings_connect() noexcept
    {
        manually_disconnected_ = false;
        armed_ = true;
    }

    void settings_disconnect() noexcept
    {
        manually_disconnected_ = true;
        armed_ = false;
    }

    void observe_acl_connected() noexcept
    {
        if (!manually_disconnected_)
            armed_ = true;
    }

    void observe_peer_signaling() noexcept
    {
        if (!manually_disconnected_)
            armed_ = true;
    }

    void observe_audio_demand() noexcept
    {
        if (!manually_disconnected_)
            armed_ = true;
    }

    bool manually_disconnected() const noexcept { return manually_disconnected_; }
    bool armed() const noexcept { return armed_; }

    ProfileConnectPreference preference() const noexcept
    {
        if (manually_disconnected_)
            return ProfileConnectPreference::UserDisconnected;
        return armed_ ? ProfileConnectPreference::AutoReconnect
                      : ProfileConnectPreference::Unspecified;
    }

    void restore(ProfileConnectPreference preference) noexcept
    {
        manually_disconnected_ = preference == ProfileConnectPreference::UserDisconnected;
        armed_ = preference == ProfileConnectPreference::AutoReconnect;
    }

    bool should_attempt(bool signaling_open, bool acl_connected) const noexcept
    {
        return !manually_disconnected_ && !signaling_open && (armed_ || acl_connected);
    }

private:
    bool manually_disconnected_ = false;
    bool armed_ = false;
};

} // namespace oa2dp
