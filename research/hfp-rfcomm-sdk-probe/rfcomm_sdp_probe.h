#pragma once

#include <cstdint>

namespace hfp_probe {

enum class Result { Pending, Connected, Refused, TimedOut, Cancelled };

// Small deterministic policy model for an RFCOMM/SDP attempt. This does not
// open a Bluetooth socket; tests inject the transport result and clock.
class Attempt {
public:
    explicit Attempt(uint32_t timeout_ms) : timeout_ms_(timeout_ms) {}
    void start(uint32_t now) { started_ = now; result_ = Result::Pending; }
    void complete(bool accepted) { if (result_ == Result::Pending) result_ = accepted ? Result::Connected : Result::Refused; }
    void cancel() { if (result_ == Result::Pending) result_ = Result::Cancelled; }
    Result poll(uint32_t now) {
        if (result_ == Result::Pending && static_cast<uint32_t>(now - started_) >= timeout_ms_)
            result_ = Result::TimedOut;
        return result_;
    }
    Result result() const { return result_; }
private:
    uint32_t timeout_ms_;
    uint32_t started_{};
    Result result_{Result::Cancelled};
};

} // namespace hfp_probe
