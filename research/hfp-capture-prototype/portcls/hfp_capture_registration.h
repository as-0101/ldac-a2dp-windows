#pragma once
#include <ntddk.h>
#include <portcls.h>
namespace hfp {
// Zero-initialize once per FDO/start operation. Do not copy. FDO must outlive
// this result. Serialize with FDO start/stop/removal at PASSIVE_LEVEL.
struct CaptureRegistration {
    PDEVICE_OBJECT Fdo;
    PPORT Topology, Wave;
    IUnregisterSubdevice *UndoTopology, *UndoWave;
    bool TopologyRegistered, WaveRegistered, Connected;
};
// Returns original installation NTSTATUS; *firstRollback conveys cleanup
// failure separately. State retains AddRefs only for unrevoked registrations
// on failure. Never discard state with retained references.
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS RegisterCapturePair(PDEVICE_OBJECT, PPORT, PPORT, CaptureRegistration*, NTSTATUS*);
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS RetryCaptureRollback(PDEVICE_OBJECT, CaptureRegistration*);
}
