# RFCOMM/SDP Windows SDK contract probe (offline research)

Source extracted from `4bed68cf566f5a5892ffe124c88ada15a9a659cd`. Build these detached sources with the Windows SDK and `Ws2_32.lib`; the executable references Winsock entry points but never calls `WSAStartup`, lookup, service registration, or socket/radio operations. It does not implement an SDP parser, a transport, or an HFP handshake; this folder is not in the driver build.

The deterministic model checks timer wrap and terminal outcomes. It does not enforce real I/O deadlines or distinguish stale completions across `start` calls. Before reuse in a live adapter, require strict 48-bit paired-peer validation, bounded nonzero timeout, per-attempt identity/cancellation, and packet/input bounds on the real SDP/RFCOMM path. No controller, hardware, Windows Server runtime interoperability or release claim.
