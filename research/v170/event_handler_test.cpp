// SPDX-License-Identifier: MIT
// Portable stub test for the original and revised PortCls event handlers.
#include <cassert>
#include <cstdio>
#include <initializer_list>
using NTSTATUS=int;
constexpr NTSTATUS STATUS_SUCCESS=0, STATUS_INVALID_PARAMETER=-1, STATUS_INVALID_DEVICE_REQUEST=-2;
constexpr unsigned PCEVENT_VERB_ADD=1, PCEVENT_VERB_REMOVE=2, PCEVENT_VERB_SUPPORT=4;
struct CMiniportTopology { unsigned added=0; void AddEvent(void* entry) { assert(entry); ++added; } };
struct PCEVENT_REQUEST { void* MajorTarget; void* EventEntry; unsigned Verb; };
using PPCEVENT_REQUEST=PCEVENT_REQUEST*;
#define _In_
static NTSTATUS OldHandler(_In_ PPCEVENT_REQUEST Request)
{
    if (!Request || !Request->MajorTarget || !Request->EventEntry)
        return STATUS_INVALID_PARAMETER;
    if (Request->Verb == PCEVENT_VERB_ADD)
        ((CMiniportTopology *)Request->MajorTarget)->AddEvent(Request->EventEntry);
    return STATUS_SUCCESS;
}
static NTSTATUS EventHandler_Topology(_In_ PPCEVENT_REQUEST Request)
{
    // PortCls can query support or announce removal without a new event entry.
    // Only ADD registers an entry; PortCls owns removal from its event list.
    if (!Request || !Request->MajorTarget)
        return STATUS_INVALID_PARAMETER;
    switch (Request->Verb) {
    case PCEVENT_VERB_SUPPORT:
    case PCEVENT_VERB_REMOVE:
        return STATUS_SUCCESS;
    case PCEVENT_VERB_ADD:
        if (!Request->EventEntry)
            return STATUS_INVALID_PARAMETER;
        ((CMiniportTopology *)Request->MajorTarget)->AddEvent(Request->EventEntry);
        return STATUS_SUCCESS;
    default:
        return STATUS_INVALID_DEVICE_REQUEST;
    }
}
int main() {
    unsigned total=0, old_pass=0, new_pass=0;
    auto test=[&](auto fn, bool req, bool target, bool entry, unsigned verb) {
        CMiniportTopology mini;
        int dummy=0;
        PCEVENT_REQUEST r{target?&mini:nullptr,entry?&dummy:nullptr,verb};
        NTSTATUS expected=!req||!target?STATUS_INVALID_PARAMETER:
            verb==PCEVENT_VERB_ADD?(entry?STATUS_SUCCESS:STATUS_INVALID_PARAMETER):
            verb==PCEVENT_VERB_SUPPORT||verb==PCEVENT_VERB_REMOVE?STATUS_SUCCESS:STATUS_INVALID_DEVICE_REQUEST;
        unsigned added=req&&target&&entry&&verb==PCEVENT_VERB_ADD?1:0;
        return fn(req?&r:nullptr)==expected && mini.added==added;
    };
    // Cover null request/target/entry, every supported verb and malformed verbs.
    // Each ADD must have exactly one registration; all other verbs must have none.
    for(bool req:{false,true}) for(bool target:{false,true}) for(bool entry:{false,true})
        for(unsigned verb:{0u,1u,2u,3u,4u,8u}) {
            ++total; old_pass+=test(OldHandler,req,target,entry,verb);
            new_pass+=test(EventHandler_Topology,req,target,entry,verb);
        }
    std::printf("old=%u/%u new=%u/%u\n",old_pass,total,new_pass,total);
    assert(new_pass==total); assert(old_pass<total);
}
