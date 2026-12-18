#include "hfp_sco.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x); exit(1); } } while (0)
#define PEER UINT64_C(0x112233445566)
#define CHANNEL ((uintptr_t)0x500)
#define FRAMES ((size_t)4)

typedef struct {
    hfp_sco_request request[5];
    unsigned attempts[4], cancels[4];
    int inflight[5], reject[4];
    uint8_t pending_bytes[HFP_SCO_PACKET_MAX];
    int16_t input[4], capture[4];
    size_t input_count, capture_count, capture_limit;
    uint64_t generation;
    unsigned reads_pcm, writes_pcm;
} mock;

static int submit(void *ctx, const hfp_sco_request *r)
{
    mock *m = ctx;
    const hfp_sco_op o = r->token.op;
    CHECK(o >= HFP_SCO_OPEN && o <= HFP_SCO_CLOSE);
    const size_t slot = (o == HFP_SCO_READ && m->inflight[o]) ? 4u : (size_t)o;
    CHECK(!m->inflight[slot]);
    CHECK(r->peer == PEER && r->token.generation == m->generation);
    CHECK((r->channel == 0) == (o == HFP_SCO_OPEN));
    CHECK((r->data == NULL && r->bytes == 0) ==
          (o == HFP_SCO_OPEN || o == HFP_SCO_CLOSE));
    ++m->attempts[o];
    m->request[slot] = *r;
    if (m->reject[o]) return 0;
    m->inflight[slot] = 1;
    if (o == HFP_SCO_WRITE) memcpy(m->pending_bytes, r->data, r->bytes);
    return 1;
}
static void cancel(void *ctx, hfp_sco_token tok)
{
    mock *m = ctx;
    size_t slot = (size_t)tok.op;
    if (tok.op == HFP_SCO_READ && m->request[slot].token.serial != tok.serial) slot = 4;
    CHECK(m->inflight[slot]);
    CHECK(m->request[slot].token.serial == tok.serial);
    ++m->cancels[tok.op];
}
static size_t pcm_read(void *ctx, uint64_t gen, int16_t *p, size_t n)
{
    mock *m = ctx;
    CHECK(gen == m->generation && n == FRAMES && m->input_count <= n);
    memcpy(p, m->input, m->input_count * sizeof *p);
    ++m->reads_pcm;
    return m->input_count;
}
static size_t pcm_write(void *ctx, uint64_t gen, const int16_t *p, size_t n)
{
    mock *m = ctx;
    CHECK(gen == m->generation && n <= FRAMES);
    m->capture_count = n < m->capture_limit ? n : m->capture_limit;
    memcpy(m->capture, p, m->capture_count * sizeof *p);
    ++m->writes_pcm;
    return m->capture_count;
}
/* Only a fake host representation. It is explicitly NOT a CVSD codec. */
static size_t encode_le(void *ctx, const int16_t *p, size_t n, uint8_t *out, size_t cap)
{
    (void)ctx;
    if (n > cap / 2) return 0;
    for (size_t i = 0; i < n; ++i) {
        uint16_t u = (uint16_t)p[i];
        out[i * 2] = (uint8_t)(u & 0xffu);
        out[i * 2 + 1] = (uint8_t)(u >> 8);
    }
    return n * 2;
}
static size_t decode_le(void *ctx, const uint8_t *p, size_t n, int16_t *out, size_t cap)
{
    (void)ctx;
    if (n % 2 || n / 2 > cap) return 0;
    for (size_t i = 0; i < n / 2; ++i) {
        int v = p[i * 2] + 256 * p[i * 2 + 1];
        out[i] = (int16_t)(v >= 32768 ? v - 65536 : v);
    }
    return n / 2;
}

static void fixture(hfp_sco *s, mock *m)
{
    memset(m, 0, sizeof *m);
    m->generation = 1;
    m->input[0] = -32768;
    m->input[1] = 32767;
    m->input_count = 2;
    m->capture_limit = FRAMES;
    const hfp_sco_config cfg = {
        {m, submit, cancel}, {NULL, encode_le, decode_le}, {m, pcm_read, pcm_write},
        FRAMES, 8, 8
    };
    CHECK(hfp_sco_init(s, &cfg));
}

static hfp_sco_completion done_slot(hfp_sco *s, mock *m, size_t slot,
                                    hfp_sco_result result, size_t bytes)
{
    CHECK(slot < 5 && m->inflight[slot]);
    const hfp_sco_op op = m->request[slot].token.op;
    if (op == HFP_SCO_WRITE) {
        CHECK(memcmp(m->pending_bytes, m->request[op].data, m->request[op].bytes) == 0);
    }
    const hfp_sco_completion c = {m->request[slot].token, result,
                                  (op == HFP_SCO_OPEN && result == HFP_SCO_OK) ? CHANNEL : 0,
                                  bytes};
    m->inflight[slot] = 0;
    hfp_sco_complete(s, &c);
    return c;
}
static hfp_sco_completion done(hfp_sco *s, mock *m, hfp_sco_op op,
                               hfp_sco_result result, size_t bytes)
{
    return done_slot(s, m, (size_t)op, result, bytes);
}

static void start(hfp_sco *s, mock *m)
{
    CHECK(hfp_sco_start(s, m->generation, PEER));
    CHECK(s->state == HFP_SCO_OPENING);
    CHECK(!hfp_sco_releasable(s));
    (void)done(s, m, HFP_SCO_OPEN, HFP_SCO_OK, 0);
    CHECK(s->state == HFP_SCO_RUNNING && s->channel == CHANNEL);
}
static void drain(hfp_sco *s, mock *m, int write_first, hfp_sco_result read_status)
{
    CHECK(s->state == HFP_SCO_DRAINING);
    if (write_first) {
        (void)done(s, m, HFP_SCO_WRITE, HFP_SCO_CANCELLED, 0);
        (void)done_slot(s, m, 4, read_status, 0);
        CHECK(s->state == HFP_SCO_DRAINING && !m->inflight[HFP_SCO_CLOSE]);
        (void)done(s, m, HFP_SCO_READ, read_status, 0);
    } else {
        (void)done(s, m, HFP_SCO_READ, read_status, 0);
        (void)done(s, m, HFP_SCO_WRITE, HFP_SCO_CANCELLED, 0);
        CHECK(s->state == HFP_SCO_DRAINING && !m->inflight[HFP_SCO_CLOSE]);
        (void)done_slot(s, m, 4, read_status, 0);
    }
    CHECK(s->state == HFP_SCO_CLOSING && m->attempts[HFP_SCO_CLOSE] == 1);
    (void)done(s, m, HFP_SCO_CLOSE, HFP_SCO_OK, 0);
    CHECK(hfp_sco_releasable(s));
}
static void duplex_partial(void)
{
    hfp_sco s; mock m;
    fixture(&s, &m);
    start(&s, &m);
    hfp_sco_pump(&s, 1);
    hfp_sco_pump(&s, 1);
    CHECK(m.inflight[HFP_SCO_READ] && m.inflight[HFP_SCO_WRITE]);
    CHECK(m.attempts[HFP_SCO_WRITE] == 1 && m.attempts[HFP_SCO_READ] == 2);
    CHECK(m.request[HFP_SCO_READ].data != m.request[4].data);
    CHECK(m.request[HFP_SCO_READ].data != m.request[HFP_SCO_WRITE].data);
    const uint8_t expected_tx[8] = {0,128,255,127,0,0,0,0};
    const uint8_t from_radio[6] = {0x34,0x12,0x23,0xf1,0x11,0x11};
    CHECK(memcmp(m.request[HFP_SCO_WRITE].data, expected_tx, 8) == 0);
    m.capture_limit = 2;
    memcpy(m.request[HFP_SCO_READ].data, from_radio, sizeof from_radio);
    (void)done(&s, &m, HFP_SCO_READ, HFP_SCO_OK, sizeof from_radio);
    CHECK(m.capture[0] == 0x1234 && m.capture[1] == -3805);
    CHECK(s.stats.rx_samples_delivered == 2 && s.stats.rx_samples_dropped == 1);
    (void)done(&s, &m, HFP_SCO_WRITE, HFP_SCO_OK, 8);
    CHECK(s.stats.tx_packets == 1 && s.stats.tx_samples_padded == 2 &&
          s.stats.rx_wire_bytes == 6 && s.stats.tx_wire_bytes == 8);
    hfp_sco_stop(&s, 1);
    (void)done_slot(&s, &m, 4, HFP_SCO_CANCELLED, 0);
    (void)done(&s, &m, HFP_SCO_CLOSE, HFP_SCO_OK, 0);
    CHECK(hfp_sco_releasable(&s));
}

static void stop_and_completion_orders(void)
{
    for (int order = 0; order < 2; ++order) {
        for (int status = HFP_SCO_OK; status <= HFP_SCO_ERROR; ++status) {
            hfp_sco s; mock m;
            fixture(&s, &m);
            start(&s, &m);
            hfp_sco_pump(&s, 1);
            hfp_sco_stop(&s, 1); /* Includes unplug notification. */
            hfp_sco_stop(&s, 1);
            hfp_sco_pump(&s, 1);
            CHECK(m.cancels[HFP_SCO_READ] == 2 && m.cancels[HFP_SCO_WRITE] == 1);
            CHECK(!hfp_sco_releasable(&s) && !hfp_sco_start(&s, 2, PEER));
            drain(&s, &m, order, (hfp_sco_result)status);
            CHECK(m.writes_pcm == 0 && m.reads_pcm == 1);
        }
    }
}
static void cancelled_open(void)
{
    for (int success = 0; success < 2; ++success) {
        hfp_sco s; mock m;
        fixture(&s, &m);
        CHECK(hfp_sco_start(&s, 1, PEER));
        hfp_sco_stop(&s, 1);
        CHECK(m.cancels[HFP_SCO_OPEN] == 1 && s.state == HFP_SCO_DRAINING);
        CHECK(!hfp_sco_releasable(&s));
        const hfp_sco_completion old = done(&s, &m, HFP_SCO_OPEN,
            success ? HFP_SCO_OK : HFP_SCO_CANCELLED, 0);
        if (success) {
            CHECK(s.state == HFP_SCO_CLOSING && m.attempts[HFP_SCO_CLOSE] == 1);
            (void)done(&s, &m, HFP_SCO_CLOSE, HFP_SCO_OK, 0);
        }
        CHECK(hfp_sco_releasable(&s));
        CHECK(!hfp_sco_start(&s, 1, PEER));
        m.generation = 2;
        start(&s, &m);
        hfp_sco_complete(&s, &old);
        hfp_sco_stop(&s, 1);
        hfp_sco_pump(&s, 1);
        CHECK(s.state == HFP_SCO_RUNNING && s.stats.stale_completions == 1);
        CHECK(m.attempts[HFP_SCO_WRITE] == 0);
        hfp_sco_stop(&s, 2);
        (void)done(&s, &m, HFP_SCO_CLOSE, HFP_SCO_GONE_QUIESCED, 0);
        CHECK(hfp_sco_releasable(&s));
    }
}

static void same_generation_late_and_bad_lengths(void)
{
    hfp_sco s; mock m;
    fixture(&s, &m);
    start(&s, &m);
    hfp_sco_pump(&s, 1);
    m.request[HFP_SCO_READ].data[0] = 0x55;
    const hfp_sco_completion old = done(&s, &m, HFP_SCO_READ, HFP_SCO_OK, 1);
    CHECK(m.writes_pcm == 0 && s.stats.invalid_rx == 1);
    hfp_sco_pump(&s, 1);
    CHECK(m.inflight[HFP_SCO_READ]);
    hfp_sco_complete(&s, &old);
    CHECK(s.rx[0].pending && m.writes_pcm == 0 && s.stats.stale_completions == 1);
    (void)done(&s, &m, HFP_SCO_READ, HFP_SCO_OK, 9);
    CHECK(s.state == HFP_SCO_DRAINING && m.cancels[HFP_SCO_WRITE] == 1);
    (void)done(&s, &m, HFP_SCO_WRITE, HFP_SCO_CANCELLED, 0);
    (void)done_slot(&s, &m, 4, HFP_SCO_CANCELLED, 0);
    (void)done(&s, &m, HFP_SCO_CLOSE, HFP_SCO_OK, 0);
    CHECK(hfp_sco_releasable(&s));
}
static void short_write_stops(void)
{
    hfp_sco s; mock m;
    fixture(&s, &m);
    start(&s, &m);
    hfp_sco_pump(&s, 1);
    (void)done(&s, &m, HFP_SCO_WRITE, HFP_SCO_OK, 6);
    CHECK(s.state == HFP_SCO_DRAINING && s.stats.tx_packets == 0 &&
          m.cancels[HFP_SCO_READ] == 2);
    (void)done(&s, &m, HFP_SCO_READ, HFP_SCO_CANCELLED, 0);
    (void)done_slot(&s, &m, 4, HFP_SCO_CANCELLED, 0);
    (void)done(&s, &m, HFP_SCO_CLOSE, HFP_SCO_OK, 0);
    CHECK(hfp_sco_releasable(&s));
}
static void rejected_submission(void)
{
    hfp_sco s; mock m;
    fixture(&s, &m);
    CHECK(!hfp_sco_start(&s, 0, PEER));
    CHECK(!hfp_sco_start(&s, 1, UINT64_C(0x1012233445566)));
    m.reject[HFP_SCO_OPEN] = 1;
    CHECK(!hfp_sco_start(&s, 1, PEER));
    CHECK(hfp_sco_releasable(&s));
    m.generation = 2;
    m.reject[HFP_SCO_OPEN] = 0;
    start(&s, &m);
    m.reject[HFP_SCO_WRITE] = 1;
    hfp_sco_pump(&s, 2);
    CHECK(s.state == HFP_SCO_DRAINING && m.cancels[HFP_SCO_READ] == 2 &&
          !m.inflight[HFP_SCO_WRITE] && m.cancels[HFP_SCO_WRITE] == 0);
    (void)done(&s, &m, HFP_SCO_READ, HFP_SCO_CANCELLED, 0);
    (void)done_slot(&s, &m, 4, HFP_SCO_CANCELLED, 0);
    (void)done(&s, &m, HFP_SCO_CLOSE, HFP_SCO_OK, 0);
    CHECK(hfp_sco_releasable(&s));
}
static void out_of_order_and_empty_rx(void)
{
    hfp_sco s; mock m;
    fixture(&s, &m);
    start(&s, &m);
    hfp_sco_pump(&s, 1);
    const uint8_t first[] = {1,0};
    const uint8_t second[] = {2,0};
    memcpy(m.request[HFP_SCO_READ].data, first, sizeof first);
    memcpy(m.request[4].data, second, sizeof second);
    (void)done_slot(&s, &m, 4, HFP_SCO_OK, sizeof second);
    CHECK(m.writes_pcm == 0 && m.attempts[HFP_SCO_READ] == 2);
    hfp_sco_pump(&s, 1);
    CHECK(m.attempts[HFP_SCO_READ] == 2); /* held payload cannot be overwritten */
    (void)done(&s, &m, HFP_SCO_READ, HFP_SCO_OK, sizeof first);
    CHECK(m.writes_pcm == 2 && m.capture[0] == 2 && s.stats.rx_samples_delivered == 2);
    hfp_sco_pump(&s, 1);
    CHECK(m.attempts[HFP_SCO_READ] == 4);
    (void)done(&s, &m, HFP_SCO_READ, HFP_SCO_OK, 0);
    CHECK(m.writes_pcm == 2 && s.stats.invalid_rx == 1);
    hfp_sco_stop(&s, 1);
    (void)done_slot(&s, &m, 4, HFP_SCO_CANCELLED, 0);
    (void)done(&s, &m, HFP_SCO_WRITE, HFP_SCO_CANCELLED, 0);
    (void)done(&s, &m, HFP_SCO_CLOSE, HFP_SCO_OK, 0);
    CHECK(hfp_sco_releasable(&s));
}
static void stop_discards_held_completion(void)
{
    hfp_sco s; mock m;
    fixture(&s, &m);
    start(&s, &m);
    hfp_sco_pump(&s, 1);
    memset(m.request[4].data, 0, 2);
    m.request[4].data[0] = 99;
    (void)done_slot(&s, &m, 4, HFP_SCO_OK, 2);
    hfp_sco_stop(&s, 1);
    CHECK(m.cancels[HFP_SCO_READ] == 1 && m.cancels[HFP_SCO_WRITE] == 1 &&
          m.writes_pcm == 0);
    (void)done(&s, &m, HFP_SCO_READ, HFP_SCO_CANCELLED, 0);
    (void)done(&s, &m, HFP_SCO_WRITE, HFP_SCO_CANCELLED, 0);
    (void)done(&s, &m, HFP_SCO_CLOSE, HFP_SCO_OK, 0);
    CHECK(hfp_sco_releasable(&s) && m.writes_pcm == 0);
}
static void close_quarantines(void)
{
    for (int sync_reject = 0; sync_reject < 2; ++sync_reject) {
        hfp_sco s; mock m;
        fixture(&s, &m);
        start(&s, &m);
        m.reject[HFP_SCO_CLOSE] = sync_reject;
        hfp_sco_stop(&s, 1);
        if (!sync_reject) (void)done(&s, &m, HFP_SCO_CLOSE, HFP_SCO_ERROR, 0);
        CHECK(s.state == HFP_SCO_QUARANTINED && s.channel == CHANNEL &&
              s.stats.close_failures == 1);
        CHECK(!hfp_sco_releasable(&s) && !hfp_sco_start(&s, 2, PEER));
        hfp_sco_stop(&s, 1);
        CHECK(m.attempts[HFP_SCO_CLOSE] == 1);
        CHECK(!hfp_sco_confirm_provider_gone(&s, 2));
        CHECK(hfp_sco_confirm_provider_gone(&s, 1));
        CHECK(s.state == HFP_SCO_RETIRED && hfp_sco_releasable(&s));
        CHECK(!hfp_sco_start(&s, 2, PEER));
    }
}

int main(void)
{
#define RUN(fn) do { fn(); puts("PASS " #fn); } while (0)
    RUN(duplex_partial);
    RUN(stop_and_completion_orders);
    RUN(cancelled_open);
    RUN(same_generation_late_and_bad_lengths);
    RUN(short_write_stops);
    RUN(rejected_submission);
    RUN(out_of_order_and_empty_rx);
    RUN(stop_discards_held_completion);
    RUN(close_quarantines);
    puts("9/9 test groups passed; fake host PCM; NO Windows/BRB/radio execution");
    return 0;
}
