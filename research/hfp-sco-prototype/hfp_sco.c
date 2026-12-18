#include "hfp_sco.h"
#include <string.h>

static int submit(hfp_sco *s, hfp_sco_slot *slot, hfp_sco_op op,
                  uint8_t *buffer, size_t length)
{
    if (s->serial == UINT64_MAX) return 0;
    const hfp_sco_token token = {s->generation, ++s->serial, op};
    slot->token = token;
    slot->length = length;
    slot->pending = 1;
    slot->cancelling = 0;
    slot->ready = 0;
    const hfp_sco_request r = {slot->token, s->peer, s->channel, buffer, length};
    if (s->config.backend.submit(s->config.backend.ctx, &r)) return 1;
    slot->pending = 0;
    return 0;
}

static void cancel(hfp_sco *s, hfp_sco_slot *slot)
{
    if (!slot->pending || slot->cancelling) return;
    slot->cancelling = 1;
    s->config.backend.cancel(s->config.backend.ctx, slot->token);
}

static int rx_pending(const hfp_sco *s)
{
    for (size_t i = 0; i < HFP_SCO_RX_COUNT; ++i)
        if (s->rx[i].pending) return 1;
    return 0;
}

static void finish_drain(hfp_sco *s)
{
    if (s->state != HFP_SCO_DRAINING ||
        s->control.pending || rx_pending(s) || s->tx.pending) return;
    if (s->channel == 0) {
        s->state = HFP_SCO_IDLE;
        return;
    }
    s->state = HFP_SCO_CLOSING;
    if (!submit(s, &s->control, HFP_SCO_CLOSE, NULL, 0)) {
        s->state = HFP_SCO_QUARANTINED;
        ++s->stats.close_failures;
    }
}

int hfp_sco_init(hfp_sco *s, const hfp_sco_config *c)
{
    if (!s || !c || !c->backend.submit || !c->backend.cancel ||
        !c->codec.encode || !c->codec.decode || !c->pcm.read_playback_s16 ||
        !c->pcm.write_capture_s16 || c->frame_samples == 0 ||
        c->frame_samples > HFP_SCO_FRAME_SAMPLES_MAX || c->rx_capacity == 0 ||
        c->rx_capacity > HFP_SCO_PACKET_MAX || c->tx_capacity == 0 ||
        c->tx_capacity > HFP_SCO_PACKET_MAX) return 0;
    memset(s, 0, sizeof *s);
    s->config = *c;
    s->initialized = 1;
    return 1;
}

int hfp_sco_start(hfp_sco *s, uint64_t generation, uint64_t peer)
{
    if (!s || !s->initialized || s->state != HFP_SCO_IDLE ||
        generation == 0 || generation <= s->generation ||
        peer == 0 || (peer >> 48) != 0) return 0;
    s->generation = generation;
    s->peer = peer;
    s->state = HFP_SCO_OPENING;
    if (submit(s, &s->control, HFP_SCO_OPEN, NULL, 0)) return 1;
    ++s->stats.transport_failures;
    s->state = HFP_SCO_IDLE;
    return 0;
}

void hfp_sco_stop(hfp_sco *s, uint64_t generation)
{
    if (!s || !s->initialized || generation == 0 || generation != s->generation ||
        (s->state != HFP_SCO_OPENING && s->state != HFP_SCO_RUNNING)) return;
    s->state = HFP_SCO_DRAINING;
    cancel(s, &s->control);
    for (size_t i = 0; i < HFP_SCO_RX_COUNT; ++i) {
        s->rx[i].ready = 0;
        cancel(s, &s->rx[i]);
    }
    cancel(s, &s->tx);
    finish_drain(s);
}

void hfp_sco_pump(hfp_sco *s, uint64_t generation)
{
    if (!s || !s->initialized || s->state != HFP_SCO_RUNNING ||
        generation != s->generation) return;
    for (size_t i = 0; i < HFP_SCO_RX_COUNT; ++i) {
        hfp_sco_slot *slot = &s->rx[i];
        if (!slot->pending && !slot->ready &&
            !submit(s, slot, HFP_SCO_READ, s->rx_bytes[i], s->config.rx_capacity)) {
            ++s->stats.transport_failures;
            hfp_sco_stop(s, generation);
            return;
        }
    }
    if (!s->tx.pending) {
        const size_t n = s->config.frame_samples;
        const size_t got = s->config.pcm.read_playback_s16(
            s->config.pcm.ctx, generation, s->scratch, n);
        if (got > n) {
            ++s->stats.transport_failures;
            hfp_sco_stop(s, generation);
            return;
        }
        memset(s->scratch + got, 0, (n - got) * sizeof s->scratch[0]);
        s->stats.tx_samples_padded += n - got;
        const size_t bytes = s->config.codec.encode(
            s->config.codec.ctx, s->scratch, n, s->tx_bytes, s->config.tx_capacity);
        if (bytes == 0 || bytes > s->config.tx_capacity ||
            !submit(s, &s->tx, HFP_SCO_WRITE, s->tx_bytes, bytes)) {
            ++s->stats.transport_failures;
            hfp_sco_stop(s, generation);
        }
    }
}

static int matches(const hfp_sco_slot *slot, hfp_sco_token token)
{
    return slot->pending && slot->token.generation == token.generation &&
           slot->token.serial == token.serial && slot->token.op == token.op;
}

/* Leave a completion buffered if an earlier submitted READ is still in flight.
 * The backend must prove its stream is assigned in submission order, or supply
 * an ordered stream before adapting to this interface. Completion order alone
 * must never reorder PCM. Slots retain their payload until consumed. */
static void flush_rx(hfp_sco *s)
{
    while (s->state == HFP_SCO_RUNNING) {
        size_t first = HFP_SCO_RX_COUNT;
        for (size_t i = 0; i < HFP_SCO_RX_COUNT; ++i) {
            const hfp_sco_slot *slot = &s->rx[i];
            if ((slot->pending || slot->ready) &&
                (first == HFP_SCO_RX_COUNT || slot->token.serial < s->rx[first].token.serial))
                first = i;
        }
        if (first == HFP_SCO_RX_COUNT || s->rx[first].pending) return;
        hfp_sco_slot *slot = &s->rx[first];
        const size_t bytes = slot->completed_bytes;
        slot->ready = 0;
        if (bytes == 0) { ++s->stats.invalid_rx; continue; }
        const size_t n = s->config.codec.decode(
            s->config.codec.ctx, s->rx_bytes[first], bytes, s->scratch, s->config.frame_samples);
        if (n == 0 || n > s->config.frame_samples) {
            ++s->stats.invalid_rx; /* never fabricate mic samples */
            continue;
        }
        const size_t accepted = s->config.pcm.write_capture_s16(
            s->config.pcm.ctx, s->generation, s->scratch, n);
        if (accepted > n) {
            ++s->stats.transport_failures;
            hfp_sco_stop(s, s->generation);
            return;
        }
        ++s->stats.rx_packets;
        s->stats.rx_wire_bytes += bytes;
        s->stats.rx_samples_delivered += accepted;
        s->stats.rx_samples_dropped += n - accepted;
    }
}

void hfp_sco_complete(hfp_sco *s, const hfp_sco_completion *c)
{
    if (!s || !s->initialized || !c) return;
    const hfp_sco_op op = c->token.op;
    hfp_sco_slot *slot = NULL;
    switch (op) {
    case HFP_SCO_OPEN:
    case HFP_SCO_CLOSE: slot = &s->control; break;
    case HFP_SCO_READ:
        for (size_t i = 0; i < HFP_SCO_RX_COUNT; ++i) {
            if (matches(&s->rx[i], c->token)) { slot = &s->rx[i]; break; }
        }
        break;
    case HFP_SCO_WRITE: slot = &s->tx; break;
    }
    if (!slot || c->token.generation != s->generation || !matches(slot, c->token)) {
        ++s->stats.stale_completions;
        return;
    }
    slot->pending = 0;
    if (op == HFP_SCO_OPEN) {
        if (c->result == HFP_SCO_OK && c->opened_channel != 0) {
            s->channel = c->opened_channel;
            if (s->state == HFP_SCO_OPENING) s->state = HFP_SCO_RUNNING;
        } else if (c->opened_channel != 0) {
            /* Backend contract violation: ownership is unclear. Fail closed. */
            s->channel = c->opened_channel;
            s->state = HFP_SCO_QUARANTINED;
            ++s->stats.transport_failures;
        } else if (s->state == HFP_SCO_OPENING) {
            s->state = HFP_SCO_IDLE;
            ++s->stats.transport_failures;
        }
        finish_drain(s);
        return;
    }
    if (op == HFP_SCO_CLOSE) {
        if (c->result == HFP_SCO_OK || c->result == HFP_SCO_GONE_QUIESCED) {
            s->channel = 0;
            s->state = HFP_SCO_IDLE;
        } else {
            s->state = HFP_SCO_QUARANTINED;
            ++s->stats.close_failures;
        }
        return;
    }
    if (s->state == HFP_SCO_DRAINING) {
        finish_drain(s);           /* never publish data after Stop */
        return;
    }
    if (s->state != HFP_SCO_RUNNING) return;
    if (c->result != HFP_SCO_OK || c->bytes > slot->length ||
        (op == HFP_SCO_WRITE && c->bytes != slot->length)) {
        ++s->stats.transport_failures;
        hfp_sco_stop(s, c->token.generation);
        return;
    }
    if (op == HFP_SCO_WRITE) {
        ++s->stats.tx_packets;
        s->stats.tx_wire_bytes += c->bytes;
    } else {
        slot->completed_bytes = c->bytes;
        slot->ready = 1;
        flush_rx(s);
    }
}

int hfp_sco_releasable(const hfp_sco *s)
{
    return s && s->initialized && (s->state == HFP_SCO_IDLE || s->state == HFP_SCO_RETIRED) &&
           !s->channel &&
           !s->control.pending && !rx_pending(s) && !s->tx.pending;
}

int hfp_sco_confirm_provider_gone(hfp_sco *s, uint64_t generation)
{
    if (!s || !s->initialized || generation == 0 || generation != s->generation ||
        s->state != HFP_SCO_QUARANTINED || s->control.pending || s->tx.pending ||
        rx_pending(s)) return 0;
    s->channel = 0;
    s->state = HFP_SCO_RETIRED;
    return 1;
}
