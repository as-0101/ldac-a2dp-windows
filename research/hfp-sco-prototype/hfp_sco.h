#ifndef HFP_SCO_H
#define HFP_SCO_H
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Windows-facing PCM: mono, 8000 Hz, signed int16 samples (native LE on Windows).
 * API counts samples, transport counts bytes. This API is PASSIVE and serialized.
 * The backend posts completions, never invokes them inline; no callback re-enters.
 * All provided context, codec and backend must outlive a non-IDLE engine. */
enum { HFP_SCO_FRAME_SAMPLES_MAX = 160, HFP_SCO_PACKET_MAX = 512, HFP_SCO_RX_COUNT = 2 };
typedef enum { HFP_SCO_IDLE, HFP_SCO_OPENING, HFP_SCO_RUNNING, HFP_SCO_DRAINING,
               HFP_SCO_CLOSING, HFP_SCO_QUARANTINED, HFP_SCO_RETIRED } hfp_sco_state;
typedef enum { HFP_SCO_OPEN, HFP_SCO_READ, HFP_SCO_WRITE, HFP_SCO_CLOSE } hfp_sco_op;
typedef enum { HFP_SCO_OK, HFP_SCO_CANCELLED, HFP_SCO_ERROR,
               HFP_SCO_GONE_QUIESCED } hfp_sco_result;

typedef struct { uint64_t generation, serial; hfp_sco_op op; } hfp_sco_token;
typedef struct {
    hfp_sco_token token;
    uint64_t peer;                 /* resolved & paired BR/EDR peer, low 48 bits */
    uintptr_t channel;            /* opaque backend handle; zero before open */
    uint8_t *data;                 /* read: writable; write: read-only by contract */
    size_t bytes;                  /* read capacity; write requested length */
} hfp_sco_request;
typedef struct {
    hfp_sco_token token;
    hfp_sco_result result;
    uintptr_t opened_channel;     /* nonzero only on successful OPEN */
    size_t bytes;                  /* actual completed read/write byte count */
} hfp_sco_completion;

typedef struct {
    void *ctx;
    /* Copy request metadata during submit(). Returning nonzero borrows only
     * data until exactly one posted completion; zero => no borrow/completion.
     * The backend must publish completion after hardware/IRP buffer access ends.
     * cancel() requests cancellation only; never releases the borrow. */
    int (*submit)(void *ctx, const hfp_sco_request *request);
    void (*cancel)(void *ctx, hfp_sco_token token);
} hfp_sco_backend;

/* Packet representation is a backend-specific choice, never inferred from the
 * HFP negotiated CVSD codec. Factory must choose codec for a verified host
 * transfer representation/geometry. Both functions return zero on invalid data;
 * encoder returns bytes written, decoder returns samples written. */
typedef struct {
    void *ctx;
    size_t (*encode)(void *, const int16_t *, size_t, uint8_t *, size_t);
    size_t (*decode)(void *, const uint8_t *, size_t, int16_t *, size_t);
} hfp_sco_codec;

typedef struct {
    void *ctx;
    size_t (*read_playback_s16)(void *, uint64_t generation, int16_t *, size_t count);
    size_t (*write_capture_s16)(void *, uint64_t generation, const int16_t *, size_t count);
} hfp_sco_pump_ops;

typedef struct {
    hfp_sco_backend backend;
    hfp_sco_codec codec;
    hfp_sco_pump_ops pcm;
    size_t frame_samples, rx_capacity, tx_capacity;
} hfp_sco_config;
typedef struct {
    uint64_t rx_packets, rx_wire_bytes, rx_samples_delivered, rx_samples_dropped;
    uint64_t tx_packets, tx_wire_bytes, tx_samples_padded, invalid_rx;
    uint64_t stale_completions, transport_failures, close_failures;
} hfp_sco_stats;
typedef struct {
    hfp_sco_token token;
    size_t length, completed_bytes;
    int pending, cancelling, ready;
} hfp_sco_slot;
typedef struct {
    hfp_sco_config config;
    hfp_sco_state state;
    uint64_t generation, serial, peer;
    uintptr_t channel;
    hfp_sco_slot control, rx[HFP_SCO_RX_COUNT], tx;
    hfp_sco_stats stats;
    uint8_t rx_bytes[HFP_SCO_RX_COUNT][HFP_SCO_PACKET_MAX], tx_bytes[HFP_SCO_PACKET_MAX];
    int16_t scratch[HFP_SCO_FRAME_SAMPLES_MAX];
    int initialized;
} hfp_sco;

/* init is for fresh, not-yet-owned memory; no reinitializing an active object. */
int hfp_sco_init(hfp_sco *, const hfp_sco_config *);
int hfp_sco_start(hfp_sco *, uint64_t generation, uint64_t peer);
void hfp_sco_pump(hfp_sco *, uint64_t generation);
void hfp_sco_stop(hfp_sco *, uint64_t generation);
void hfp_sco_complete(hfp_sco *, const hfp_sco_completion *);
/* Only IDLE and RETIRED are proof that all borrows and the handle have been relinquished. */
int hfp_sco_releasable(const hfp_sco *);
/* WDK teardown only: caller has proved terminal lower removal, no future
 * indications and all backend completion/loan rundown for this generation.
 * Failed CLOSE, timeout or transport disconnect is not that proof. Never call
 * this to obtain permission to reconnect the same backend. */
int hfp_sco_confirm_provider_gone(hfp_sco *, uint64_t generation);
#ifdef __cplusplus
}
#endif
#endif
