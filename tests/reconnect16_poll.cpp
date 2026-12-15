// Exercise the production reconnect block with deterministic radio and clock values.
// No Bluetooth handle is opened and the service is not installed by this test.
#include <cassert>
struct BLUETOOTH_DEVICE_INFO {int dwSize; struct {int ullLong;} Address; bool fConnected;};
struct {int RemoteAddress;} info_;
int now=10, next_reconnect_=0, init_deadline_=0, calls=0;
bool manual_profile_disconnect_=false, sig_open_=false, reconnect_requested_=true, acl=false, success=false;
constexpr int kReconnectPollMs=5000, kPeerConfigGraceMs=100, ERROR_SUCCESS=0;
// Model time and the result from the radio separately from the outcome
// of opening the signalling channel, including authentication failure.
int GetTickCount(){return now;}
bool is_after(int a,int b){return a>=b;}
int BluetoothGetDeviceInfo(void*,BLUETOOTH_DEVICE_INFO* d){d->fConnected=acl;return 0;}
bool connect_signaling(){++calls; return success;}
void poll(){
        if (!manual_profile_disconnect_ && !sig_open_ && is_after(GetTickCount(), next_reconnect_)) {
            next_reconnect_ = GetTickCount() + kReconnectPollMs;
            BLUETOOTH_DEVICE_INFO d{};
            d.dwSize = sizeof(d);
            d.Address.ullLong = info_.RemoteAddress;
            bool connected = BluetoothGetDeviceInfo(nullptr, &d) == ERROR_SUCCESS && d.fConnected;
            // Consume the explicit request before opening L2CAP, even on failure.
            // Independent ACL-driven recovery remains available on a real link.
            const bool requested = reconnect_requested_;
            reconnect_requested_ = false;
            if ((connected || requested) && connect_signaling()) {
                init_deadline_ = GetTickCount() + kPeerConfigGraceMs;
            }
        }

}
// A failed explicit request with ACL down must not trigger another open.
// A fresh user action and later independent ACL recovery must still work.
int main(){
poll(); for(int i=0;i<10;i++){now+=5001;poll();}
if(calls!=1 || reconnect_requested_)return 11;
now+=5001;reconnect_requested_=true;poll();assert(calls==2);
now+=5001;acl=true;manual_profile_disconnect_=true;poll();assert(calls==2);
manual_profile_disconnect_=false;success=true;poll();assert(calls==3 && init_deadline_==now+100);
sig_open_=true;now+=5001;poll();assert(calls==3);return 0;
}