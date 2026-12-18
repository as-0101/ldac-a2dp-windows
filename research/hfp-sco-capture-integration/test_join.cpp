/* SPDX-License-Identifier: MIT */
#include "pcm_join.h"
#include <cstdio>
#include <cstdlib>
#include <array>
#include <algorithm>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); std::exit(1); } } while (false)
constexpr uint64_t Peer=0x112233445566;
constexpr uintptr_t Channel=1;
struct Entry { hfp_sco_request request{}; bool pending=false, cancelled=false; };
struct Mock {
    hfp_sco sco{};
    hfp_join::Pcm pcm;
    std::array<Entry,4> io{};
    Mock() {
        hfp_join::Init(&pcm);
        const hfp_sco_config cfg{{this, Submit, Cancel},{nullptr, Encode, Decode},
            hfp_join::TransportOps(&pcm), 4, 8, 8};
        CHECK(hfp_sco_init(&sco, &cfg));
    }
    static int Submit(void *p, const hfp_sco_request *r) {
        auto &m=*static_cast<Mock *>(p);
        const auto i=std::find_if(m.io.begin(),m.io.end(),[](const Entry &e){return !e.pending;});
        CHECK(i!=m.io.end()); *i={*r,true,false}; return 1;
    }
    static void Cancel(void *p, hfp_sco_token tok) {
        auto &m=*static_cast<Mock *>(p);
        for (auto &e:m.io) if (e.pending && e.request.token.serial==tok.serial) {
            CHECK(!e.cancelled); e.cancelled=true; return;
        }
        CHECK(false);
    }
    static size_t Encode(void *,const int16_t *s,size_t n,uint8_t *d,size_t cap) {
        if (n>cap/2) return 0;
        for (size_t i=0;i<n;++i) {
            const uint16_t u=static_cast<uint16_t>(s[i]);
            d[2*i]=static_cast<uint8_t>(u&255u); d[2*i+1]=static_cast<uint8_t>(u>>8);
        }
        return n*2;
    }
    static size_t Decode(void *,const uint8_t *s,size_t n,int16_t *d,size_t cap) {
        if (n%2 || n/2>cap) return 0;
        for (size_t i=0;i<n/2;++i) {
            const int u=s[2*i]+s[2*i+1]*256;
            d[i]=static_cast<int16_t>(u<32768?u:u-65536);
        }
        return n/2;
    }
    Entry &Find(hfp_sco_op op,size_t n=0) {
        for (auto &e:io) if (e.pending && e.request.token.op==op && !n--) return e;
        std::abort();
    }
    void Complete(Entry &e,hfp_sco_result status,size_t bytes=0) {
        CHECK(e.pending);
        const hfp_sco_completion c{e.request.token,status,
            e.request.token.op==HFP_SCO_OPEN && status==HFP_SCO_OK?Channel:0,bytes};
        e.pending=false;
        hfp_sco_complete(&sco,&c);
    }
    void Open(uint64_t gen) {
        CHECK(hfp_sco_start(&sco,gen,Peer));
        CHECK(!hfp_join::Start(&pcm,gen,sco.state)); // queued is not connected
        Complete(Find(HFP_SCO_OPEN),HFP_SCO_OK);
        CHECK(hfp_join::Start(&pcm,gen,sco.state));
    }
    void Drain(uint64_t gen) {
        hfp_join::Stop(&pcm,gen);
        hfp_sco_stop(&sco,gen);
        for (auto &e:io)
            if (e.pending && e.cancelled) Complete(e,HFP_SCO_CANCELLED);
        Complete(Find(HFP_SCO_CLOSE),HFP_SCO_OK);
        CHECK(hfp_sco_releasable(&sco));
        CHECK(!hfp_join::ConfirmDrained(&pcm,gen,true,false));
        CHECK(!hfp_join::ConfirmDrained(&pcm,gen,false,true));
        CHECK(hfp_join::ConfirmDrained(&pcm,gen,true,true)); // fake confirms both
    }
};
static void actual_published_dma_integrates()
{
    Mock m; m.Open(1);
    const int16_t waveOut[2]={310,-210};
    CHECK(hfp_join::QueueRender(&m.pcm,1,waveOut,2)==2);
    hfp_sco_pump(&m.sco,1);
    auto &rx0=m.Find(HFP_SCO_READ,0),&rx1=m.Find(HFP_SCO_READ,1);
    auto &out=m.Find(HFP_SCO_WRITE);
    int16_t tx[4]={};
    CHECK(Mock::Decode(nullptr,out.request.data,8,tx,4)==4);
    CHECK(tx[0]==310&&tx[1]==-210&&tx[2]==0&&tx[3]==0);
    const int16_t mic0[2]={101,-303},mic1[2]={707,-909};
    CHECK(Mock::Encode(nullptr,mic0,2,rx0.request.data,8)==4);
    CHECK(Mock::Encode(nullptr,mic1,2,rx1.request.data,8)==4);
    m.Complete(rx1,HFP_SCO_OK,4);
    CHECK(m.sco.stats.rx_samples_delivered==0);
    m.Complete(rx0,HFP_SCO_OK,4);
    m.Complete(out,HFP_SCO_OK,8);
    int16_t dma[8]={-1,-1,-1,-1,-1,-1,-1,-1};
    hfp::CaptureCommit c{};
    CHECK(hfp_join::CaptureToDma(&m.pcm,1,dma,8,4,&c));
    CHECK(c.FreshFrames==4&&c.StarvedFrames==0&&c.EndFrame==4);
    CHECK(dma[0]==101&&dma[1]==-303&&dma[2]==707&&dma[3]==-909&&dma[4]==-1);
    CHECK(hfp_join::CaptureToDma(&m.pcm,1,dma,8,6,&c));
    CHECK(c.FreshFrames==0&&c.StarvedFrames==2&&dma[4]==0&&dma[5]==0);
    m.Drain(1);
}
static void stop_blocks_late_data_and_reuse_until_rundown()
{
    Mock m; m.Open(7); hfp_sco_pump(&m.sco,7);
    auto &late=m.Find(HFP_SCO_READ);
    const int16_t edge[2]={33,66};
    CHECK(Mock::Encode(nullptr,edge,2,late.request.data,8)==4);
    hfp_join::Stop(&m.pcm,7);
    m.Complete(late,HFP_SCO_OK,4); // lower delivered late, bridge rejects it
    CHECK(m.sco.stats.rx_samples_delivered==0&&m.sco.stats.rx_samples_dropped==2);
    int16_t dma[4]={81,82,83,84};
    hfp::CaptureCommit c{};
    CHECK(!hfp_join::CaptureToDma(&m.pcm,7,dma,4,2,&c)&&dma[0]==81);
    CHECK(hfp_join::QueueRender(&m.pcm,7,edge,2)==0);
    CHECK(!hfp_join::Start(&m.pcm,8,HFP_SCO_RUNNING));
    CHECK(!hfp_join::ConfirmDrained(&m.pcm,8,true,true));
    m.Drain(7);
    CHECK(!hfp_join::Start(&m.pcm,7,HFP_SCO_RUNNING));
    m.Open(8);
    CHECK(!hfp_join::CaptureToDma(&m.pcm,7,dma,4,2,&c)&&dma[0]==81);
    CHECK(hfp_join::QueueRender(&m.pcm,7,edge,2)==0);
    CHECK(hfp_join::CaptureToDma(&m.pcm,8,dma,4,2,&c)&&c.FreshFrames==0&&c.StarvedFrames==2);
    m.Drain(8);
}
static void render_capacity_and_sample_units()
{
    Mock m; m.Open(1);
    std::array<int16_t,hfp_join::RenderFrames> fill{};
    fill.front()=9; fill.back()=103;
    CHECK(hfp_join::QueueRender(&m.pcm,1,fill.data(),fill.size())==fill.size());
    CHECK(hfp_join::QueueRender(&m.pcm,1,fill.data(),2)==0);
    hfp_sco_pump(&m.sco,1);
    auto &out=m.Find(HFP_SCO_WRITE);
    int16_t tx[4]={};
    CHECK(Mock::Decode(nullptr,out.request.data,8,tx,4)==4&&tx[0]==9);
    CHECK(hfp_join::QueueRender(&m.pcm,1,fill.data(),6)==4); // capacity freed in samples
    CHECK(hfp_join::QueueRender(&m.pcm,1,nullptr,1)==0);
    m.Drain(1);
}
int main()
{
    actual_published_dma_integrates(); std::puts("PASS SCO RX -> actual CapturePipe -> DMA; render PCM -> SCO TX");
    stop_blocks_late_data_and_reuse_until_rundown(); std::puts("PASS late data, dual rundown and generation");
    render_capacity_and_sample_units(); std::puts("PASS bounded render capacity and sample units");
    std::puts("3/3 host integration tests; no WDK/controller/WASAPI");
}
