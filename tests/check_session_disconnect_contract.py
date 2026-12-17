from pathlib import Path

source = (Path(__file__).parents[1] / "service" / "src" / "session.cpp").read_text(encoding="utf-8")


def section(start_marker: str, end_marker: str) -> str:
    start = source.index(start_marker)
    end = source.index(end_marker, start)
    return source[start:end]


driver_close = section(
    "case Cmd::SignalingClosedByDriverEvent:",
    "case Cmd::SignalingClosedByReceiveError:",
)
receive_close = section(
    "case Cmd::SignalingClosedByReceiveError:",
    "case Cmd::MediaClosed:",
)
manual_disconnect = section(
    "if (bt_action.Type == Oa2dpBtActionDisconnect)",
    "} else if (bt_action.Type == Oa2dpBtActionReconnect)",
)

assert "teardown(" in driver_close and "acl_disconnect_monitor_" not in driver_close
assert "teardown(" in receive_close and "acl_disconnect_monitor_" not in receive_close
assert "connect_intent_.settings_disconnect()" in manual_disconnect
assert "teardown(" in manual_disconnect
assert "const int radio_connected = radio_query_ok ? (before.fConnected ? 1 : 0) : -1;" in source
print("SESSION_DISCONNECT_CONTRACT=PASS driver-close receive-error manual-disconnect")
