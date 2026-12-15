// Simulate the session thread's publication path with scripted IOCTL results.
// Verify transitions and the retry bound without opening an audio device.
#include <cassert>
using DWORD=unsigned long;
constexpr DWORD ERROR_NOT_READY=21, ERROR_SUCCESS=0;
DWORD GetTickCount(){return 1000;}
#define LOGI(...) ((void)0)
#define LOGW(...) ((void)0)
struct Session{
 unsigned jack_retries_=0; DWORD jack_due_=0; bool sig_open_=true;
 struct Mock {DWORD rc=21; bool desired=false; unsigned calls=0;
 DWORD set_connected(bool b){++calls;desired=b;return rc;}} audio_;
 void publish_jack(bool retry=false);
};
void Session::publish_jack(bool retry)
{
    if (!retry)
        jack_retries_ = 12;
    const DWORD rc = audio_.set_connected(sig_open_);
    if (rc == ERROR_NOT_READY && jack_retries_) {
        // Limit retries to transient readiness errors. Keeping this asynchronous
        // allows disconnect and PnP teardown to supersede an earlier open.
        --jack_retries_;
        jack_due_ = GetTickCount() + 250;
        if (!retry)
            LOGW("jack not ready, deferring publication desired=%u", sig_open_ ? 1u : 0u);
        if (jack_retries_)
            return;
    }
    // Success and permanent errors both terminate the current retry series.
    // Record the final state so the guest trace can distinguish recovery.
    jack_retries_ = 0;
    LOGI("jack publication status=0x%08lx desired=%u retry=%u", rc, sig_open_ ? 1u : 0u, retry ? 1u : 0u);
}


// Simulate a transient failure, a superseding disconnect and a permanent failure.
// Exhaustion must leave no scheduled work even if the endpoint never appears.
int main(){
 Session s;s.publish_jack();assert(s.jack_due_==1250 && s.jack_retries_==11);
 s.audio_.rc=0;s.publish_jack(true);assert(!s.jack_retries_ && s.audio_.desired);
 s.audio_.rc=21;s.publish_jack();s.sig_open_=false;s.audio_.rc=0;s.publish_jack();assert(!s.jack_retries_ && !s.audio_.desired);
 s.audio_.rc=5;s.publish_jack();assert(!s.jack_retries_);
 Session t;t.publish_jack();while(t.jack_retries_ && t.audio_.calls<20)t.publish_jack(true);
 assert(t.audio_.calls==12 && !t.jack_retries_);return 0;
}