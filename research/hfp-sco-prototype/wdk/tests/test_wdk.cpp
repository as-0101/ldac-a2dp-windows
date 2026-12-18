/* SPDX-License-Identifier: MIT */
#include "../hfp_wdk.h"
#include <cstdio>
#include <vector>

#define REQUIRE(x) do { if (!(x)) { std::fprintf(stderr,"%d: %s\n",__LINE__,#x); std::exit(1); } } while (false)
constexpr BTH_ADDR Peer = 0x112233445566;

struct Fixture {
    MockTarget target;
    MockDevice device;
    int profileRefs = 1;
    HFP_WDK *a = nullptr;
    std::vector<int16_t> captured;
    HFP_WDK_CONFIG cfg{};
    Fixture() {
        cfg.Target=&target; cfg.ReferenceObject=&device; cfg.Peer=Peer;
        cfg.Profile={{&profileRefs,MockProfileRef,MockProfileUnref},MockAllocateBrb,MockFreeBrb,MockInitBrb};
        cfg.PacketType=4; cfg.MaxLatency=20; cfg.RetransmissionEffort=MockRetryDefault;
        cfg.RxLength=HfpWdkLengthIoInformation; cfg.TxLength=HfpWdkLengthBrbSize;
        cfg.LocalPcmS16Verified=true; cfg.RxSubmissionOrderVerified=true;
        cfg.FrameSamples=4; cfg.RxCapacity=8; cfg.TxCapacity=8;
        cfg.Codec={this, encode, decode}; cfg.Pcm={this, play, capture};
    }
    static size_t encode(void *,const int16_t *p,size_t n,uint8_t *out,size_t cap) {
        if (n>cap/2) return 0;
        for (size_t i=0;i<n;++i) {
            const auto v=static_cast<uint16_t>(p[i]);
            out[i*2]=static_cast<uint8_t>(v&0xffu);
            out[i*2+1]=static_cast<uint8_t>(v>>8);
        }
        return n*2;
    }
    static size_t decode(void *,const uint8_t *p,size_t n,int16_t *out,size_t cap) {
        if (n%2 || n/2>cap) return 0;
        for (size_t i=0;i<n/2;++i) {
            const int v=p[2*i]+256*p[2*i+1];
            out[i]=static_cast<int16_t>(v<32768 ? v : v-65536);
        }
        return n/2;
    }
    static size_t play(void *,uint64_t, int16_t *out,size_t n) {
        REQUIRE(KeGetCurrentIrql()==PASSIVE_LEVEL && n==4);
        out[0]=0x3456;
        return 1;
    }
    static size_t capture(void *ctx,uint64_t, const int16_t *in,size_t n) {
        REQUIRE(KeGetCurrentIrql()==PASSIVE_LEVEL);
        auto &v=static_cast<Fixture *>(ctx)->captured;
        v.insert(v.end(),in,in+n);
        return n;
    }
    void prepare() {
        REQUIRE(HfpWdkCreate(cfg,&a)==STATUS_SUCCESS);
        REQUIRE(device.refs==2 && profileRefs==2 && target.refs==2);
        _BRB_SCO_GET_SYSTEM_INFO caps{};
        REQUIRE(HfpWdkQueryCapabilities(a,&caps)==STATUS_SUCCESS && target.query_count==1);
        REQUIRE(caps.TransferUnit==0xffffu && caps.MaxChannels==1);
    }
    WDFREQUEST op(BRB_TYPE type, size_t pos=0, ULONG direction=0) {
        for (auto *r:target.pending) {
            if (r->brb->BrbHeader.Type!=type ||
                (direction && r->brb->BrbScoTransfer.TransferFlags!=direction)) continue;
            if (!pos--) return r;
        }
        return nullptr;
    }
    void opened(bool inline_complete=false) {
        target.open_inline=inline_complete;
        REQUIRE(HfpWdkStart(a,1)==STATUS_SUCCESS);
        REQUIRE(HfpWdkState(a)==HFP_SCO_OPENING);
        if (!inline_complete) {
            auto *q=op(BRB_SCO_OPEN_CHANNEL);
            REQUIRE(q && q->brb->BrbScoOpenChannel.BtAddress==Peer);
            MockComplete(q,STATUS_SUCCESS);
        }
        REQUIRE(HfpWdkReadyEvent(a)->set && HfpWdkState(a)==HFP_SCO_OPENING);
        HfpWdkService(a);
        REQUIRE(HfpWdkState(a)==HFP_SCO_RUNNING && target.pending.size()==3);
    }
    void finish() {
        REQUIRE(HfpWdkDestroy(&a)==STATUS_SUCCESS && !a);
        REQUIRE(device.refs==1 && profileRefs==1 && target.refs==1);
        REQUIRE(MockLiveBrb==0 && MockLiveRequest==0 && MockLiveMemory==0);
    }
};
static void capabilities_and_safe_gates()
{
    { Fixture f;
      f.cfg.RxSubmissionOrderVerified=false; f.prepare();
      REQUIRE(HfpWdkStart(f.a,1)==STATUS_NOT_SUPPORTED && f.target.pending.empty());
      f.finish(); }
    { Fixture f;
      f.cfg.TxLength=HfpWdkLengthUnverified; f.prepare();
      REQUIRE(HfpWdkStart(f.a,1)==STATUS_NOT_SUPPORTED && f.target.pending.empty());
      f.finish(); }
    { Fixture f;
      f.cfg.LocalPcmS16Verified=false; f.prepare();
      REQUIRE(HfpWdkStart(f.a,1)==STATUS_NOT_SUPPORTED && f.target.pending.empty());
      f.finish(); }
    { Fixture f;
      REQUIRE(HfpWdkCreate(f.cfg,&f.a)==STATUS_SUCCESS);
      REQUIRE(HfpWdkStart(f.a,1)==STATUS_INVALID_DEVICE_STATE);
      f.target.query_status=STATUS_PENDING;
      _BRB_SCO_GET_SYSTEM_INFO caps{};
      REQUIRE(HfpWdkQueryCapabilities(f.a,&caps)==STATUS_DEVICE_PROTOCOL_ERROR);
      REQUIRE(HfpWdkStart(f.a,1)==STATUS_INVALID_DEVICE_STATE);
      f.finish(); }
}
static void two_reads_order_length_and_close()
{
    Fixture f; f.prepare(); f.opened(true);
    auto *r1=f.op(BRB_SCO_TRANSFER,0,SCO_TRANSFER_DIRECTION_IN);
    auto *r2=f.op(BRB_SCO_TRANSFER,1,SCO_TRANSFER_DIRECTION_IN);
    auto *tx=f.op(BRB_SCO_TRANSFER,0,SCO_TRANSFER_DIRECTION_OUT);
    REQUIRE(r1 && r2 && tx && r1!=r2 &&
        r1->brb->BrbScoTransfer.Buffer!=r2->brb->BrbScoTransfer.Buffer);
    auto *txdata=static_cast<uint8_t *>(tx->brb->BrbScoTransfer.Buffer);
    REQUIRE(txdata[0]==0x56 && txdata[1]==0x34 && txdata[2]==0);
    auto *b1=static_cast<uint8_t *>(r1->brb->BrbScoTransfer.Buffer);
    auto *b2=static_cast<uint8_t *>(r2->brb->BrbScoTransfer.Buffer);
    b1[0]=1; b1[1]=0; b2[0]=2; b2[1]=0;
    MockComplete(r2,STATUS_SUCCESS,2,8); // RX must use selected IoStatus.Information
    HfpWdkService(f.a);
    REQUIRE(f.captured.empty() && f.target.pending.size()==2);
    MockComplete(r1,STATUS_SUCCESS,2,8);
    MockComplete(tx,STATUS_SUCCESS,0,8); // TX must use selected BRB BufferSize
    REQUIRE(f.captured.empty()); // not from WDF completion callback
    HfpWdkService(f.a);
    REQUIRE((f.captured==std::vector<int16_t>{1,2}) && f.target.pending.size()==3);
    const auto detail=HfpWdkLastTrace(f.a,HFP_SCO_READ);
    REQUIRE(detail.Information==2 && detail.BufferSize==8 && detail.IoStatus==STATUS_SUCCESS);
    MockIndicate(f.target,ScoIndicationAddReference,Peer);
    REQUIRE(f.device.refs==3);
    HfpWdkStop(f.a,1);
    REQUIRE(HfpWdkState(f.a)==HFP_SCO_DRAINING && f.target.cancel_count==3);
    HfpWdkService(f.a);
    REQUIRE(HfpWdkState(f.a)==HFP_SCO_CLOSING);
    MockComplete(f.op(BRB_SCO_CLOSE_CHANNEL),STATUS_SUCCESS);
    HfpWdkService(f.a);
    REQUIRE(HfpWdkState(f.a)==HFP_SCO_IDLE);
    REQUIRE(HfpWdkDestroy(&f.a)==STATUS_DEVICE_BUSY); // not just Close success
    REQUIRE(HfpWdkConfirmLowerGone(f.a)==STATUS_DEVICE_BUSY); // ref remains
    MockIndicate(f.target,ScoIndicationReleaseReference,Peer);
    REQUIRE(HfpWdkConfirmLowerGone(f.a)==STATUS_SUCCESS);
    f.finish();
}
static void failed_close_and_wrong_peer()
{
    Fixture f; f.prepare(); f.opened();
    MockIndicate(f.target,ScoIndicationRemoteDisconnect,Peer+1);
    HfpWdkService(f.a);
    REQUIRE(HfpWdkState(f.a)==HFP_SCO_RUNNING && f.target.cancel_count==0);
    MockIndicate(f.target,ScoIndicationRemoteDisconnect,Peer);
    HfpWdkService(f.a);
    REQUIRE(f.captured.empty() && f.target.cancel_count==3 &&
        HfpWdkState(f.a)==HFP_SCO_CLOSING);
    MockComplete(f.op(BRB_SCO_CLOSE_CHANNEL),STATUS_DEVICE_NOT_CONNECTED);
    HfpWdkService(f.a);
    REQUIRE(HfpWdkState(f.a)==HFP_SCO_QUARANTINED);
    REQUIRE(HfpWdkDestroy(&f.a)==STATUS_DEVICE_BUSY && f.a);
    REQUIRE(HfpWdkStart(f.a,2)==STATUS_INVALID_DEVICE_STATE);
    REQUIRE(HfpWdkConfirmLowerGone(f.a)==STATUS_SUCCESS &&
        HfpWdkState(f.a)==HFP_SCO_RETIRED);
    f.finish();
}
static void cancel_open_late_success()
{
    Fixture f; f.prepare(); f.target.cancel_inline=false;
    REQUIRE(HfpWdkStart(f.a,1)==STATUS_SUCCESS);
    HfpWdkStop(f.a,1);
    REQUIRE(HfpWdkState(f.a)==HFP_SCO_DRAINING && f.target.cancel_count==1);
    REQUIRE(HfpWdkDestroy(&f.a)==STATUS_DEVICE_BUSY);
    MockComplete(f.op(BRB_SCO_OPEN_CHANNEL),STATUS_SUCCESS);
    HfpWdkService(f.a);
    REQUIRE(HfpWdkState(f.a)==HFP_SCO_CLOSING && f.target.pending.size()==1);
    MockComplete(f.op(BRB_SCO_CLOSE_CHANNEL),STATUS_SUCCESS);
    HfpWdkService(f.a);
    REQUIRE(HfpWdkConfirmLowerGone(f.a)==STATUS_SUCCESS);
    f.finish();
}
static void synchronous_errors_cleanup()
{
    for (int format=0;format<2;++format) {
        Fixture f; f.prepare();
        if (format) ++f.target.fail_format; else ++f.target.fail_send;
        REQUIRE(HfpWdkStart(f.a,1)==(format?STATUS_INVALID_PARAMETER:STATUS_INVALID_DEVICE_STATE));
        REQUIRE(f.target.pending.empty() && HfpWdkState(f.a)==HFP_SCO_IDLE);
        f.finish();
    }
}
static void terminal_removal_does_not_free_borrowed_buffers()
{
    Fixture f; f.prepare(); f.opened(); f.target.cancel_inline=false;
    HfpWdkBeginRemoval(f.a);
    REQUIRE(f.target.cancel_count==3 && HfpWdkState(f.a)==HFP_SCO_DRAINING);
    REQUIRE(HfpWdkConfirmLowerGone(f.a)==STATUS_DEVICE_BUSY);
    REQUIRE(HfpWdkDestroy(&f.a)==STATUS_DEVICE_BUSY);
    while (!f.target.pending.empty()) MockComplete(f.target.pending.back(),STATUS_CANCELLED);
    HfpWdkService(f.a);
    REQUIRE(HfpWdkState(f.a)==HFP_SCO_QUARANTINED && f.target.pending.empty());
    REQUIRE(HfpWdkConfirmLowerGone(f.a)==STATUS_SUCCESS);
    f.finish();
}
static void invalid_reported_length_and_bluetooth_error()
{
    for (int malformed=0;malformed<2;++malformed) {
        Fixture f; f.prepare(); f.opened();
        auto *q=f.op(BRB_SCO_TRANSFER,0,SCO_TRANSFER_DIRECTION_IN);
        REQUIRE(q);
        MockComplete(q,STATUS_SUCCESS,malformed?9:2,8,STATUS_SUCCESS,malformed?0:1);
        HfpWdkService(f.a);
        REQUIRE(HfpWdkState(f.a)==HFP_SCO_CLOSING || HfpWdkState(f.a)==HFP_SCO_DRAINING);
        REQUIRE(f.captured.empty());
        if (HfpWdkState(f.a)==HFP_SCO_DRAINING) HfpWdkService(f.a);
        MockComplete(f.op(BRB_SCO_CLOSE_CHANNEL),STATUS_SUCCESS);
        HfpWdkService(f.a);
        REQUIRE(HfpWdkConfirmLowerGone(f.a)==STATUS_SUCCESS);
        f.finish();
    }
}
int main()
{
#define TEST(fn) do { fn(); std::puts("PASS " #fn); } while(false)
    TEST(capabilities_and_safe_gates);
    TEST(two_reads_order_length_and_close);
    TEST(failed_close_and_wrong_peer);
    TEST(cancel_open_late_success);
    TEST(synchronous_errors_cleanup);
    TEST(terminal_removal_does_not_free_borrowed_buffers);
    TEST(invalid_reported_length_and_bluetooth_error);
    std::puts("7/7 WDK host-seam groups; NO real WDK or Bluetooth driver execution");
}
