/* SPDX-License-Identifier: MIT */
/* HOST TEST ONLY. Includes exact ring.c body and real portable ring core.
 * pthread mutex models kernel lock exclusion; no WDK, IRP or IRQL validation. */
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <stdatomic.h>
#include <sched.h>
#include "oa2dp/pcm_ring.h"
#define _Inout_
#define _In_
#define _Out_
#define _Out_writes_bytes_(x)
#define _In_reads_bytes_(x)
#define OA2DP_AUDIO_TAG 0x1234
#define OA2DP_IOCTL_VERSION 2u
#define OA2DP_PCM_FRAME_BYTES 8u
#define OA2DP_PCM_MAX_FRAMES 512u
#define OA2DP_RING_MAX_CHANNELS 2
#define POOL_FLAG_NON_PAGED 1
#define TRUE 1
#define FALSE 0
#define STATUS_SUCCESS 0
#define STATUS_DEVICE_NOT_READY -1
#define STATUS_INVALID_PARAMETER -2
#define STATUS_INSUFFICIENT_RESOURCES -3
#define STATUS_INVALID_BUFFER_SIZE -4
#define STATUS_NOT_SUPPORTED -5
#define STATUS_DEVICE_BUSY -6
typedef int NTSTATUS; typedef int BOOLEAN; typedef int KIRQL; typedef uint32_t ULONG; typedef uint16_t USHORT; typedef uint8_t UCHAR; typedef int32_t LONG; typedef size_t ULONG_PTR; typedef size_t SIZE_T; typedef void VOID; typedef void *PVOID; typedef pthread_mutex_t KSPIN_LOCK;
typedef struct {ULONG Version, SampleRate, FrameBytes, MaxFrames;} OA2DP_PCM_INFO;
typedef struct {KSPIN_LOCK Lock; oa2dp_pcm_ring *Ring; oa2dp_ring_writer Writer; BOOLEAN Active,Running,StreamReserved;} OA2DP_AUDIO_RING;
static void KeInitializeSpinLock(KSPIN_LOCK *l){assert(!pthread_mutex_init(l,NULL));}
static void KeAcquireSpinLock(KSPIN_LOCK *l,KIRQL *i){*i=0;assert(!pthread_mutex_lock(l));}
static void KeReleaseSpinLock(KSPIN_LOCK *l,KIRQL i){(void)i;assert(!pthread_mutex_unlock(l));}
static void *ExAllocatePool2(int flags,size_t size,int tag){(void)flags;(void)tag;return calloc(1,size);}
static void ExFreePoolWithTag(void *p,int tag){(void)tag;free(p);}
#define RtlZeroMemory(p,n) memset(p,0,n)
#define InterlockedOr(p,v) __atomic_fetch_or((p),(v),__ATOMIC_SEQ_CST)
#define InterlockedAnd(p,v) __atomic_fetch_and((p),(v),__ATOMIC_SEQ_CST)
#include "ring_body.inc"
static void setup(OA2DP_AUDIO_RING *r){OA2DP_PCM_INFO i;assert(!Oa2dpRingCreate(r,OA2DP_MVP_RATE,2,0));assert(!Oa2dpRingReserveStream(r,OA2DP_MVP_RATE,2,0));assert(!Oa2dpRingStart(r,&i));assert(i.Version==2&&i.SampleRate==OA2DP_MVP_RATE&&i.FrameBytes==8&&i.MaxFrames==512);}
static void finish(OA2DP_AUDIO_RING *r){Oa2dpRingDestroy(r);assert(!pthread_mutex_destroy(&r->Lock));}
static void cases(void){OA2DP_AUDIO_RING r; setup(&r);uint64_t src[]={1,2,3,4,5,6,7,8},dst[8]={0};ULONG_PTR n=99;
Oa2dpRingPump(&r,(const UCHAR*)src,sizeof src,6*8,4,2,32);
assert(!Oa2dpRingRead(&r,dst,5*8,&n)&&!n);assert(!Oa2dpRingRead(&r,dst,4*8,&n)&&n==32);assert(dst[0]==7&&dst[1]==8&&dst[2]==1&&dst[3]==2);
for(unsigned bytes=0;bytes<4200;bytes++){if(bytes&&bytes%8==0&&bytes<=4096)continue;n=99;assert(Oa2dpRingRead(&r,dst,bytes,&n)==STATUS_INVALID_BUFFER_SIZE&&!n);}
Oa2dpRingPump(&r,(const UCHAR*)src,sizeof src,0,8,2,32);Oa2dpRingStop(&r);assert(Oa2dpRingRead(&r,dst,8,&n)==STATUS_DEVICE_NOT_READY&&!n);Oa2dpRingPump(&r,(const UCHAR*)src,sizeof src,0,8,2,32);OA2DP_PCM_INFO i;assert(!Oa2dpRingStart(&r,&i));assert(!Oa2dpRingRead(&r,dst,8,&n)&&!n);
Oa2dpRingPump(&r,(const UCHAR*)src,sizeof src,0,8,2,32);assert(!Oa2dpRingRead(&r,dst,sizeof dst,&n)&&n==sizeof dst&&!memcmp(src,dst,sizeof dst));Oa2dpRingDestroy(&r);assert(Oa2dpRingRead(&r,dst,8,&n)==STATUS_DEVICE_NOT_READY&&!n);assert(Oa2dpRingStart(&r,&i)==STATUS_DEVICE_NOT_READY);Oa2dpRingPump(&r,(const UCHAR*)src,sizeof src,0,8,2,32);finish(&r);puts("exact read, wrap, no partial, invalid lengths, stop/start/discard, destroy: PASS");}
typedef struct {OA2DP_AUDIO_RING r;atomic_uint operations;atomic_bool done;} Fixture;
static void *writer(void *arg){Fixture *f=arg;uint64_t x[32];for(int j=0;j<32;j++)x[j]=0x1122334455667788ULL;while(!atomic_load(&f->done)){Oa2dpRingPump(&f->r,(const UCHAR*)x,sizeof x,0,32,2,32);atomic_fetch_add(&f->operations,1);}return NULL;}
static void *reader(void *arg){Fixture *f=arg;uint64_t x[32];ULONG_PTR n;while(!atomic_load(&f->done)){NTSTATUS s=Oa2dpRingRead(&f->r,x,sizeof x,&n);assert(s==STATUS_SUCCESS||s==STATUS_DEVICE_NOT_READY);assert(!n||n==sizeof x);for(size_t j=0;j<n/8;j++)assert(x[j]==0x1122334455667788ULL);atomic_fetch_add(&f->operations,1);}return NULL;}
int main(void){cases();unsigned long total=0;for(int k=0;k<200;k++){Fixture f;setup(&f.r);atomic_init(&f.operations,0);atomic_init(&f.done,0);pthread_t a,b;assert(!pthread_create(&a,NULL,writer,&f));assert(!pthread_create(&b,NULL,reader,&f));while(atomic_load(&f.operations)<2000)sched_yield();Oa2dpRingDestroy(&f.r);unsigned base=atomic_load(&f.operations);while(atomic_load(&f.operations)<base+500)sched_yield();atomic_store(&f.done,1);assert(!pthread_join(a,NULL));assert(!pthread_join(b,NULL));total+=atomic_load(&f.operations);finish(&f.r);}printf("200 concurrent destroy cycles, %lu operations: PASS\n",total);return 0;}
