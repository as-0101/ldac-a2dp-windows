#include <cstdint>
#include <cstring>
using ULONG=std::uint32_t; using UINT64=std::uint64_t; using SHORT=std::int16_t; using BOOLEAN=bool; using KIRQL=int; using KSPIN_LOCK=int;
#define TRUE true
#define FALSE false
inline void RtlZeroMemory(void* p,size_t n){std::memset(p,0,n);}
inline void KeInitializeSpinLock(KSPIN_LOCK* p){*p=0;}
inline void KeAcquireSpinLock(KSPIN_LOCK*,KIRQL* q){*q=0;}
inline void KeReleaseSpinLock(KSPIN_LOCK*,KIRQL){}
inline void KeMemoryBarrier(){}
