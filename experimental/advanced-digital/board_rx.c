/* SPDX-License-Identifier: GPL-3.0-or-later
 * RT-950 Pro passive channel owner. Keep the two large demodulators mutually
 * exclusive and keep all pointers handed to the follower alive across polls.
 */
#include "board_rx.h"
#include "advanced_digital.h"
#include "app/radio.h"
#include "dmr/fec/dmrCach.h"
#include "dmr/fec/dmrFec.h"
#include <string.h>

_Static_assert(DV_SAMPLE_RATE == RT950_ADV_SAMPLE_RATE, "baseband rate");
_Static_assert(DV_ADC_BLOCK * 50u == DV_SAMPLE_RATE, "20 ms blocks");
_Static_assert(RADIO_MOD_NXDN48 == 11 && RADIO_MOD_DMR_T3 == 14, "native mode IDs");

#define state_storage (*board_rx_workspace())
static p25_follow_cc_t control;
static uint8_t mode, fragments;
static uint32_t rows[4], time_us, block_ms;
static dv_output_t audio;
static bool initial, speaking;

static void voice(void *unused, rt950_adv_codec_t codec, const uint8_t *data, uint8_t n)
{
    (void)unused;
    if (n != (codec == RT950_ADV_IMBE ? 11 : 9))
        return;
    if (!speaking)
        audio(DV_LINK, NULL, 0);
    speaking = true;
    audio(DV_VOICE, data, n);
}

static void end(void *unused)
{
    (void)unused;
    if (speaking)
        audio(DV_END, NULL, 0);
    speaking = false;
}

static const rt950_adv_sink_t sink = { .voice = voice, .end = end };

void board_rx_stop(void)
{
    if (mode == RADIO_MOD_DMR_T3)
        rt950_t3_stop(&state_storage.t3);
    else if (mode)
        rt950_adv_stop(&state_storage.air);
    mode = 0;
    initial = speaking = false;
}

bool board_rx_start(uint8_t selected, uint32_t hz, const rt950_channel_config_t *c,
                    dv_output_t out, uint32_t now)
{
    board_rx_stop();
    if (!out || selected < RADIO_MOD_NXDN48 || selected > RADIO_MOD_DMR_T3)
        return false;
    /* A locally changed VFO must not inherit another mode's filter or plan. */
    if (c && c->mode != selected)
        c = NULL;
    memset(&state_storage, 0, sizeof state_storage);
    audio = out;
    mode = selected;
    control = (p25_follow_cc_t){ .hz = hz, .site = 0xff };
    uint32_t group = c ? c->destination_id : 0;
    if (mode == RADIO_MOD_DMR_T3) {
        t3_cfg_t cfg = { .nctrl = 1, .opts = T3_OPT_LEARN_SYSCODE | T3_OPT_NO_ROAM,
                         .auth = { .category = T3_PAR_A }, .plan.learn = true };
        cfg.ctrl[0] = (t3_chan_t){ .rx_hz = hz, .cc = c ? c->color_code : T3_CC_ANY };
        if (group) {
            cfg.ntg = 1;
            cfg.tg[0] = (t3_tg_t){ .id = group, .flags = T3_TG_LISTEN };
        } else {
            cfg.opts |= T3_OPT_MONITOR;
        }
        if (c && c->t3_base_hz)
            cfg.plan.fixed = (t3_fixed_plan_t){ .base_hz = c->t3_base_hz,
                .first = c->t3_first, .sep = c->t3_spacing };
        return rt950_t3_open(&state_storage.t3, &cfg, now);
    }
    if (mode == RADIO_MOD_P25_TRUNK) {
        uint16_t nac = c ? c->rx_nac : 0xffff;
        p25_follow_cfg_t cfg = { .wacn = P25_FOLLOW_WACN_ANY, .sysid = P25_FOLLOW_SYSID_ANY,
            .nac = nac == 0xffff || nac == 0xf7e || nac == 0xf7f ? P25_NAC_ANY : nac,
            .ncc = 1, .cc = &control, .talk_group = group, .phase2 = true,
            .flags = P25_FOLLOW_NO_UNIT | (group ? 0 : P25_FOLLOW_ALL_GROUPS) };
        return rt950_adv_p25_open(&state_storage.air, &cfg, 0, &sink, NULL, now);
    }
    initial = true;
    /* Zero selects adaptive level tracking, never assume a lab tap's scale. */
    return rt950_adv_nxdn_open(&state_storage.air, mode == RADIO_MOD_NXDN96, c ? c->ran : 0,
                               group, 0, 0, &sink, NULL);
}

bool board_rx_request(uint32_t now, board_tune_t *t)
{
    if (mode == RADIO_MOD_DMR_T3) {
        t3_act_t act;
        if (!rt950_t3_poll(&state_storage.t3, now, &act))
            return false;
        *t = (board_tune_t){ act.chan.rx_hz, DV_DMR, act.slot,
                             act.payload ? "T3 voice RX" : "T3 control RX" };
    } else if (mode == RADIO_MOD_P25_TRUNK) {
        rt950_adv_tune_t req;
        if (!state_storage.air.tune_pending)
            rt950_adv_tick(&state_storage.air, now);
        if (!rt950_adv_tune_requested(&state_storage.air, &req))
            return false;
        bool cc = req.what == P25_FOLLOW_TUNE_CONTROL;
        bool tdma = !cc && req.slot < 2;
        *t = (board_tune_t){ req.hz, tdma ? DV_DMR : DV_P25, 0,
            cc ? "P25 control RX" : !tdma ? "P25 P1 RX" :
            req.slot ? "P25 P2 S2 RX" : "P25 P2 S1 RX" };
    } else if (initial) {
        *t = (board_tune_t){ control.hz, DV_DMR, 0,
            mode == RADIO_MOD_NXDN96 ? "NXDN96 RX" : "NXDN48 RX" };
    } else {
        return false;
    }
    return true;
}

bool board_rx_settled(uint32_t hz, uint32_t now)
{
    time_us = now * 1000u;
    fragments = 0;
    if (mode == RADIO_MOD_DMR_T3)
        return rt950_t3_retuned(&state_storage.t3, hz, now);
    if (mode == RADIO_MOD_P25_TRUNK)
        return rt950_adv_retuned(&state_storage.air, hz, now);
    if (!initial || hz != control.hz)
        return false;
    initial = false;
    return true;
}

void board_rx_samples(const int16_t *block, uint32_t now)
{
    block_ms = now;
    if (mode && mode != RADIO_MOD_DMR_T3 && !initial) {
        rt950_adv_samples(&state_storage.air, block, DV_ADC_BLOCK, time_us, now);
        time_us += 20000u;
    }
}

void board_rx_cach(uint32_t word)
{
    uint8_t tact, at, tc, lcss;
    uint32_t payload, slc;
    dmrCachDeinterleave(word, &tact, &payload);
    dmrCachTactDecode(tact, &at, &tc, &lcss);
    if (lcss == DMR_LCSS_FIRST) {
        rows[0] = payload;
        fragments = 1;
    } else if (lcss == DMR_LCSS_CONT && fragments && fragments < 3) {
        rows[fragments++] = payload;
    } else {
        if (lcss == DMR_LCSS_LAST && fragments == 3) {
            rows[3] = payload;
            if (dmrShortLcDecode(rows, &slc))
                rt950_t3_slc(&state_storage.t3, block_ms, slc);
        }
        fragments = 0;
    }
}

void board_rx_data(uint8_t slot, uint8_t type, uint8_t cc, const uint8_t *burst)
{
    uint8_t payload[T3_CSBK_BYTES];
    if (type >= T3_DT_CSBK && type <= T3_DT_MBC_CONT &&
        dmrFecBptcDecode(burst, payload) >= 0)
        rt950_t3_data(&state_storage.t3, block_ms, slot, type, cc, payload);
}

bool board_rx_t3_voice(uint8_t slot, uint8_t cc, uint32_t now)
{
    const t3_act_t *a = &state_storage.t3.tune;
    if (mode != RADIO_MOD_DMR_T3 || state_storage.t3.pending || !a->payload ||
        state_storage.t3.ms.state != T3_FOLLOW || slot != a->slot ||
        (a->chan.cc != T3_CC_ANY && a->chan.cc != cc) ||
        (int32_t)(now - state_storage.t3.settled_at) < 0)
        return false;
    rt950_t3_voice_activity(&state_storage.t3, now, slot, cc);
    return true;
}
