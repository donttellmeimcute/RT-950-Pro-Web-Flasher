/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "advanced_digital.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static rt950_adv_rx_t rx;
static rt950_nx_tx_t tx;
static rt950_t3_rx_t t3;
static unsigned heard, ended;
static const uint8_t silence[9] = {0xb9,0xe8,0x81,0x52,0x61,0x73,0x00,0x2a,0x6b};
static void voice(void *ctx, rt950_adv_codec_t codec, const uint8_t *frame, uint8_t len)
{
    (void)ctx;
    assert(codec == RT950_ADV_AMBE_EHR && len == 9);
    assert(!memcmp(frame, silence, len));
    heard++;
}
static void end(void *ctx) { (void)ctx; ended++; }
static const rt950_adv_sink_t sink = { .voice = voice, .end = end };

/* The softmodem checks a complete baseband tap descriptor even though
 * this test pulls PCM directly, without invoking any hardware callback. */
static bool tap_start(void) { return true; }
static uint16_t tap_write(const int16_t *b, uint16_t n) { (void)b; return n; }
static void tap_stop(void) { }

static void nxdn_loop(bool wide, uint16_t wanted)
{
    hal_baseband_t bb = { .tx_rate_hz = 24000, .tx_hi_hz = 3000,
                          .tx_counts_per_khz = 1000, .tx_start = tap_start,
                          .tx_write = tap_write, .tx_stop = tap_stop };
    heard = ended = 0;
    assert(rt950_nx_tx_open(&tx, wide, 7, 123, 456, false, &bb));
    assert(tx.modem.sps == (wide ? 5 : 10));
    assert(rt950_adv_nxdn_open(&rx, wide, 7, wanted, 321, 1000, &sink, NULL));
    unsigned frames = 0;
    uint64_t samples = 0;
    int16_t pcm[480];
    for (unsigned step = 0; step < 400 && !tx.done; ++step) {
        while (frames < 48 && rt950_nx_tx_voice(&tx, silence))
            frames++;
        if (frames == 48)
            rt950_nx_tx_end(&tx, silence);
        uint16_t n = rt950_nx_tx_pull(&tx, pcm, 480);
        if (n) {
            uint32_t us = (uint32_t)(samples * 1000000u / 24000u);
            rt950_adv_samples(&rx, pcm, n, us, us / 1000u);
            samples += n;
        }
    }
    assert(tx.done && frames == 48);
    rt950_adv_stop(&rx);
    if (wanted == 456) {
        assert(heard > 0 && heard <= 48);
        assert(ended > 0);
    } else {
        assert(heard == 0);
    }
    printf("NXDN%s selected group %u: %u voice frames\n", wide ? "96" : "48", wanted, heard);
}

static void p25_passive(void)
{
    p25_follow_cc_t cc = { .hz = 438000000, .tx_hz = 433000000 };
    p25_follow_cfg_t cfg = { .wacn = P25_FOLLOW_WACN_ANY,
        .sysid = P25_FOLLOW_SYSID_ANY, .nac = P25_NAC_ANY,
        .ncc = 1, .cc = &cc, .talk_group = 100, .phase2 = true,
        .flags = P25_FOLLOW_TX | P25_FOLLOW_BAD_CRC };
    assert(rt950_adv_p25_open(&rx, &cfg, 0, &sink, NULL, 0));
    assert(!(rx.cfg.flags & (P25_FOLLOW_TX | P25_FOLLOW_BAD_CRC)));
    assert(rx.cfg.flags & P25_FOLLOW_SKIP_ENC);
    rt950_adv_tune_t tune;
    assert(rt950_adv_tune_requested(&rx, &tune));
    assert(tune.hz == cc.hz && tune.what == P25_FOLLOW_TUNE_CONTROL);
    assert(!rt950_adv_retuned(&rx, cc.hz + 12500, 0));
    assert(rt950_adv_retuned(&rx, cc.hz, 50));
    assert(rx.mode == RT950_ADV_P25_CONTROL);
    assert(!rt950_adv_tune_requested(&rx, &tune));
    assert(!rx.follow.hooks->send);
    rt950_adv_stop(&rx);
    puts("P25 passive retune and transmit guard");
}

static void t3_passive(void)
{
    t3_cfg_t cfg = { .own_id = 12345, .nctrl = 1,
        .auth = { .model = T3_MODEL_SMALL, .category = T3_PAR_A, .net = 1 },
        .opts = T3_OPT_ALS | T3_OPT_KILL | T3_OPT_ACCEPT_BAD_CRC };
    cfg.ctrl[0] = (t3_chan_t){ .cc = T3_CC_ANY, .rx_hz = 438000000, .tx_hz = 433000000 };
    assert(rt950_t3_open(&t3, &cfg, 0));
    assert(t3.cfg.opts & T3_OPT_LISTEN_ONLY);
    assert(!(t3.cfg.opts & (T3_OPT_ALS | T3_OPT_KILL | T3_OPT_ACCEPT_BAD_CRC)));
    t3_act_t tune;
    assert(rt950_t3_poll(&t3, 0, &tune) && tune.type == T3_ACT_TUNE);
    assert(!rt950_t3_retuned(&t3, tune.chan.rx_hz + 12500, 0));
    assert(rt950_t3_retuned(&t3, tune.chan.rx_hz, 50));
    for (uint32_t ms = 50; ms < 10000; ms += 10) {
        if (rt950_t3_poll(&t3, ms, &tune)) {
            assert(tune.type == T3_ACT_TUNE);
            assert(rt950_t3_retuned(&t3, tune.chan.rx_hz, ms));
        }
    }
    rt950_t3_stop(&t3);
    puts("DMR Tier III passive control guard");
}

int main(void)
{
    nxdn_loop(false, 456);
    nxdn_loop(true, 456);
    nxdn_loop(false, 999);
    nxdn_loop(true, 999);
    p25_passive();
    t3_passive();
    return 0;
}
