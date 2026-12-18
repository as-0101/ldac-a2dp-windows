#pragma once
namespace hfp {
template<class Status, class TryRemove, class IsOk>
Status UndoPair(bool& topology, bool& wave, Status success, TryRemove remove, IsOk ok) {
    Status first=success;
    // Reverse registration order. Do not release either retained port here.
    if(wave) {const Status r=remove(true); if(ok(r)) wave=false; else first=r;}
    if(topology) {const Status r=remove(false); if(ok(r)) topology=false; else if(ok(first)) first=r;}
    return first;
}
}
