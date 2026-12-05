# BC1 audio-driver architecture review — 2026-12-05

Owner clarified that the active issue is the Windows audio-driver architecture, not Bluetooth radio/transport. The owner has a Device Manager driver-switch operation in progress; this was a source-only review and the VM was not touched.

Inspected source: `BC1-source-v1.5.0` (candidate snapshot; not proof of active guest binary or exact audible 1.3.0 source).

Concrete findings:
- Audio is a PortCls WaveRT + topology adapter. A 1 ms timer emulates playback position and pumps the cyclic buffer into a kernel PCM ring consumed by `oa2dpsvc`.
- The private service-control interface shares the PortCls FDO. `DriverEntry` hooks global CREATE/CLEANUP/CLOSE/DEVICE_CONTROL dispatch and routes the custom file to a private IOCTL handler, forwarding all other requests to PortCls. This is avoidable coupling.
- Endpoint-name changes dynamically unregister/re-register Wave and Topology subdevices. Teardown ignores unregister statuses and clears/releases references regardless, so failure cannot be reported or retried.
- Surprise/final removal invokes custom filter teardown before forwarding the PnP IRP to `PcDispatchIrp`. Microsoft's SYSVAD uses PortCls and also performs adapter cleanup before forwarding, so ordering by itself does not prove the defect.
- `CMiniportWaveRTStream::SetState` writes `m_KsState` outside the spinlock while the timer callback reads it under that lock. This is a concrete synchronization defect and should be fixed in an audio-only branch.
- STOP_DEVICE only marks `Started=FALSE`; it keeps the control interface, ring and registered subdevices. This lifecycle deserves explicit tests.

Engineering direction: leave Bluetooth transport unchanged. Isolate the service IOCTL channel from PortCls global dispatch; make subdevice unregister status/ownership explicit; serialize stream state and timer rundown. When the VM is available, collect the exact PnP/SetupAPI result and wait stack before attributing the driver-switch hang. Then test stream open, RUN→PAUSE→RUN, STOP, endpoint removal and driver replacement without Bluetooth pairing churn.

No code edit, build, install, guest operation, or audible runtime test was performed in this pass. This report is source analysis, not proof of the current hang cause.

Sources: [Microsoft SYSVAD adapter](https://github.com/microsoft/Windows-driver-samples/blob/main/audio/sysvad/adapter.cpp); [IUnregisterSubdevice interface](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/portcls/nn-portcls-iunregistersubdevice); [UnregisterSubdevice method](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/portcls/nf-portcls-iunregistersubdevice-unregistersubdevice).