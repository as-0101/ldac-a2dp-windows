// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
namespace oa2dp::v170 {
// Pure policy. One instance per paired device; only owner worker mutates it.
// The generation is assigned by the adapter on submission, not on completion.
enum class Phase { Down, Opening, Ready, Closing, Unknown };
enum class Event { Pair, Unpair, RadioOn, RadioOff, Connect, Disconnect,
    AclUp, AclDown, Run, Stop, Opened, OpenFailed, Closed, CloseFailed,
    Retry, Quiesce, CancelQuiesce };
enum class Action { None, Open, Close, Reconcile };
struct Policy {
    bool paired=false, radio=false, quiescing=false, blocked=false;
    bool acl=false, demand=false, explicit_connect=false;
    Phase phase=Phase::Down;
    uint64_t generation=0;
    bool allowed() const { return paired && radio && !quiescing && !blocked; }
    bool connected() const { return allowed() && phase==Phase::Ready; }
    Action plan() {
        if (!allowed()) {
            if (phase==Phase::Ready || phase==Phase::Opening) {
                phase=Phase::Closing; ++generation; return Action::Close;
            }
            if (phase==Phase::Unknown) return Action::Reconcile;
            return Action::None;
        }
        if (phase==Phase::Unknown) return Action::Reconcile;
        if (phase==Phase::Down && (acl || demand || explicit_connect)) {
            phase=Phase::Opening; ++generation; return Action::Open;
        }
        return Action::None;
    }
    Action apply(Event e, uint64_t token=0) {
        switch(e) {
        case Event::Pair: paired=true; break;
        case Event::Unpair: paired=false; blocked=true; explicit_connect=false; demand=false; acl=false; break;
        case Event::RadioOn: radio=true; break;
        case Event::RadioOff: radio=false; acl=false; demand=false; explicit_connect=false; break;
        case Event::Connect: if (paired && !quiescing && radio) {blocked=false; explicit_connect=true;} break;
        case Event::Disconnect: blocked=true; demand=false; explicit_connect=false; break;
        case Event::AclUp: acl=true; break;
        case Event::AclDown: acl=false; break; // ACL observation alone is not a close acknowledgement
        case Event::Run: demand=allowed(); break;
        case Event::Stop: demand=false; break;
        case Event::Quiesce: quiescing=true; demand=false; explicit_connect=false; break;
        case Event::CancelQuiesce: quiescing=false; break;
        case Event::Opened:
            if(token!=generation || phase!=Phase::Opening) return Action::None;
            phase=Phase::Ready; explicit_connect=false; break;
        case Event::OpenFailed:
            if(token!=generation || phase!=Phase::Opening) return Action::None;
            phase=Phase::Unknown; return Action::Reconcile; // no assumption that resources are closed
        case Event::Closed:
            if(token!=generation || (phase!=Phase::Closing && phase!=Phase::Unknown)) return Action::None;
            phase=Phase::Down; return Action::None; // owner schedules bounded retry, never immediate recursion
        case Event::CloseFailed:
            if(token!=generation || phase!=Phase::Closing) return Action::None;
            phase=Phase::Unknown; return Action::Reconcile;
        case Event::Retry: break;
        }
        return plan();
    }
};
}
