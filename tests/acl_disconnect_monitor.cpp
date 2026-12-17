// ACL query failures must not masquerade as a confirmed Bluetooth disconnect.
#include "acl_disconnect_monitor.h"

int main()
{
    int failures = 0;
    const auto check = [&failures](bool condition) {
        if (!condition)
            ++failures;
    };
    oa2dp::AclDisconnectMonitor monitor(3);
    check(!monitor.observe(true, false));
    check(!monitor.observe(true, false));
    check(monitor.observe(true, false));

    check(!monitor.observe(true, true));
    check(!monitor.observe(false, false));
    check(!monitor.observe(false, false));
    check(!monitor.observe(false, false));
    check(monitor.pending_samples() == 0);

    check(!monitor.observe(true, false));
    check(!monitor.observe(false, false));
    check(monitor.pending_samples() == 0);
    check(!monitor.observe(true, false));
    check(!monitor.observe(true, false));
    check(monitor.observe(true, false));

    check(!monitor.observe(true, false));
    check(!monitor.observe(true, true));
    check(monitor.pending_samples() == 0);
    check(!monitor.observe(true, false));
    check(!monitor.observe(true, false));

    return failures == 0 ? 0 : 1;
}
