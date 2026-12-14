/* SPDX-License-Identifier: GPL-3.0-or-later
 * RT-950 Pro 24 kHz advanced digital protocol bridge (experimental).
 * No RF or UI dependencies. The board must implement calibrated ADC/DAC,
 * retune acknowledgement, audio scheduling and transmit safety separately.
 */
#ifndef RT950_ADVANCED_DIGITAL_H
#define RT950_ADVANCED_DIGITAL_H
#include "air/air_softmodem.h"
#include "nxdn/nxdn.h"
#include "p25/p25_follow.h"
#include "p25/p25p2_rx.h"
#include "dmr/trunk/t3_ms.h"

#define RT950_ADV_SAMPLE_RATE 24000u

typedef enum {
    RT950_ADV_NXDN48, RT950_ADV_NXDN96,
    RT950_ADV_P25_CONTROL, RT950_ADV_P25_PHASE1, RT950_ADV_P25_PHASE2
} rt950_adv_mode_t;
typedef enum { RT950_ADV_AMBE_EHR, RT950_ADV_IMBE } rt950_adv_codec_t;
typedef struct {
    uint32_t hz, id;
    uint8_t what, slot; /* P25_FOLLOW_TUNE_*, slot 0/1 or 0xff */
} rt950_adv_tune_t;
typedef struct {
    /* Encoded clear voice, in air order, valid only during callback.
     * EHR = 9 bytes; IMBE = 11. Queue for paced 20 ms playout.
     */
    void (*voice)(void *ctx, rt950_adv_codec_t codec, const uint8_t *data, uint8_t len);
    void (*end)(void *ctx);
} rt950_adv_sink_t;
typedef struct {
    const rt950_adv_sink_t *sink;
    void *ctx;
    uint16_t counts_per_khz, nx_group, nx_unit;
    uint8_t nx_ran;
    uint32_t now_ms;
    bool open, following, tune_pending, admitted;
    rt950_adv_mode_t mode;
    rt950_adv_tune_t tune;
    air_softmodem_t modem;
    air_framer_t framer;
    uint8_t frame[P25_UNIT_BYTES_MAX];
    union {
        nxdn_call_rx_t nx;
        p25_call_rx_t p1;
        p25p2_rx_t p2;
    } rx;
    p25_follow_cfg_t cfg;
    p25_follow_t follow;
} rt950_adv_rx_t;

/* State must be zero-initialized before first use. The sink lives until stop. */
bool rt950_adv_nxdn_open(rt950_adv_rx_t *r, bool rate9600, uint8_t ran,
                         uint16_t group, uint16_t unit, uint16_t counts_per_khz,
                         const rt950_adv_sink_t *sink, void *ctx);
/* Passive P25 Phase 1/2 grant follower. cfg's cc/groups/iden arrays must live
 * until stop. TX and bad-CRC following are disabled in this bridge.
 */
bool rt950_adv_p25_open(rt950_adv_rx_t *r, const p25_follow_cfg_t *cfg,
                        uint16_t counts_per_khz, const rt950_adv_sink_t *sink,
                        void *ctx, uint32_t now_ms);
/* Explicit access requires a pinned network and a single control pair.
 * The ordinary open functions remain passive regardless of input flags. */
bool rt950_p25_join(rt950_adv_rx_t *r, const p25_follow_cfg_t *cfg,
                    const rt950_adv_sink_t *sink, const p25_follow_hooks_t *hooks, uint32_t now);
void rt950_p25_tune(uint32_t hz, uint8_t what, uint32_t id, void *ctx);
/* Call only on the owner's task. Drop ADC samples until the requested
 * receiver frequency is actually tuned, settled, and its DMA queue flushed.
 */
bool rt950_adv_tune_requested(const rt950_adv_rx_t *r, rt950_adv_tune_t *out);
bool rt950_adv_retuned(rt950_adv_rx_t *r, uint32_t hz, uint32_t now_ms);
void rt950_adv_samples(rt950_adv_rx_t *r, const int16_t *pcm, uint16_t n,
                       uint32_t first_us, uint32_t now_ms);
void rt950_adv_tick(rt950_adv_rx_t *r, uint32_t now_ms);
void rt950_adv_stop(rt950_adv_rx_t *r);

/* NXDN conventional TX framing and shaped 24 kHz baseband only.
 * Never keys RF. The board must enforce RX-only, calibrated deviation,
 * PA watchdog, PTT and underrun handling.
 */
typedef struct {
    nxdn_call_tx_t call;
    air_softmodem_tx_t modem;
    uint8_t tail;
    bool open, flushing, done;
} rt950_nx_tx_t;
bool rt950_nx_tx_open(rt950_nx_tx_t *t, bool rate9600, uint8_t ran,
                      uint16_t source, uint16_t destination, bool individual,
                      const hal_baseband_t *bb);
bool rt950_nx_tx_voice(rt950_nx_tx_t *t, const uint8_t ehr[NXDN_EHR_BYTES]);
void rt950_nx_tx_end(rt950_nx_tx_t *t, const uint8_t silence[NXDN_EHR_BYTES]);
/* Returns samples produced; zero can mean waiting for another voice frame.
 * A caller must not keep a transmitter keyed through an underrun.
 */
uint16_t rt950_nx_tx_pull(rt950_nx_tx_t *t, int16_t *pcm, uint16_t capacity);

/* Passive Tier III controller. Input is already FEC-decoded DMR signaling,
 * extracted by the RT-950 DMR demodulator and board_rx.c.
 */
typedef struct {
    t3_cfg_t cfg;
    t3_ms_t ms;
    t3_act_t tune;
    bool open, pending;
    uint32_t settled_at;
} rt950_t3_rx_t;
bool rt950_t3_open(rt950_t3_rx_t *t, const t3_cfg_t *cfg, uint32_t now_ms);
bool rt950_t3_join(rt950_t3_rx_t *t, const t3_cfg_t *cfg, uint32_t now);
bool rt950_t3_poll(rt950_t3_rx_t *t, uint32_t now_ms, t3_act_t *out);
bool rt950_t3_retuned(rt950_t3_rx_t *t, uint32_t hz, uint32_t now_ms);
void rt950_t3_data(rt950_t3_rx_t *t, uint32_t now_ms, uint8_t slot,
                   uint8_t type, uint8_t cc, const uint8_t data[T3_CSBK_BYTES]);
void rt950_t3_slc(rt950_t3_rx_t *t, uint32_t now_ms, uint32_t slc);
void rt950_t3_voice_activity(rt950_t3_rx_t *t, uint32_t now_ms, uint8_t slot, uint8_t cc);
void rt950_t3_stop(rt950_t3_rx_t *t);
#endif
