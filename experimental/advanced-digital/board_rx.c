/* SPDX-License-Identifier: GPL-3.0-or-later
 * RT-950 Pro digital channel owner. Keep the two large demodulators mutually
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
static const rt950_channel_config_t *access;
static board_tx_t uplink;
static bool requested, sent_request, busy[2], valid_at[2];
static uint32_t requested_ms;

static bool enqueue_isp(uint32_t hz, const uint8_t *block, void *ctx)
{
    rt950_adv_rx_t *r = ctx;
    const p25_follow_view_t *v = &r->follow.view;
    if (!access || uplink.kind || r->tune_pending || hz != access->tx_hz ||
        v->cc_hz != access->rx_hz || !v->sys_ok || v->unverified ||
        v->wacn != access->network >> 12 || v->sysid != (access->network & 0xfff) ||
        v->nac != access->rx_nac)
        return false;
    uplink = (board_tx_t){ .kind = BOARD_P25_ISP, .hz = hz, .at = r->now_ms,
                           .needs_ptt = (block[0] & 0x3f) == P25_ISP_GRP_V_REQ };
    memcpy(uplink.block, block, P25_TSBK_BYTES);
    return true;
}

static const p25_follow_hooks_t hooks = { .tune = rt950_p25_tune, .send = enqueue_isp };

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
    access = NULL;
    uplink.kind = BOARD_IDLE;
    requested = sent_request = false;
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
    if (c && selected >= RADIO_MOD_P25_TRUNK && c->rx_hz == hz &&
        (c->flags & (RT950_CH_VALID | RT950_CH_RX_ONLY)) == RT950_CH_VALID &&
        c->network && c->tx_hz && c->tx_hz != hz && group && c->source_id)
        access = c;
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
        if (access) {
            t3_syscode_t sys;
            t3_syscode_split(c->network, &sys);
            cfg.own_id = c->source_id;
            cfg.ctrl[0].tx_hz = c->tx_hz;
            cfg.auth.model = sys.model;
            cfg.auth.net = sys.net;
            cfg.auth.sites = &sys.site;
            cfg.auth.nsites = 1;
            cfg.auth.category = sys.par == T3_PAR_B ? T3_PAR_B : T3_PAR_A;
            cfg.plan.learn = false;
            cfg.plan.fixed.tx_low = c->tx_hz < hz;
            cfg.plan.fixed.split_hz = c->tx_hz < hz ? hz - c->tx_hz : c->tx_hz - hz;
            return rt950_t3_join(&state_storage.t3, &cfg, now);
        }
        return rt950_t3_open(&state_storage.t3, &cfg, now);
    }
    if (mode == RADIO_MOD_P25_TRUNK) {
        uint16_t nac = c ? c->rx_nac : 0xffff;
        p25_follow_cfg_t cfg = { .wacn = P25_FOLLOW_WACN_ANY, .sysid = P25_FOLLOW_SYSID_ANY,
            .nac = nac == 0xffff || nac == 0xf7e || nac == 0xf7f ? P25_NAC_ANY : nac,
            .ncc = 1, .cc = &control, .talk_group = group, .phase2 = true,
            .flags = P25_FOLLOW_NO_UNIT | (group ? 0 : P25_FOLLOW_ALL_GROUPS) };
        if (access) {
            cfg.wacn = c->network >> 12;
            cfg.sysid = c->network & 0xfff;
            cfg.unit_id = c->source_id;
            control.tx_hz = c->tx_hz;
            return rt950_p25_join(&state_storage.air, &cfg, &sink, &hooks, now);
        }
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
        if (act.type == T3_ACT_SEND) {
            t3_ms_t *ms = &state_storage.t3.ms;
            bool call = ms->ax.svc == T3_SVC_GROUP_VOICE;
            if (access && !uplink.kind && !act.payload && !act.udt &&
                ms->state == T3_CAMPED && ms->confirmed && !ms->unverified && !ms->aloha.offset &&
                ms->syscode == access->network && (act.burst[0] & 63) == T3_OP_C_RAND &&
                (ms->ax.svc == T3_SVC_REGISTER || (call && requested))) {
                uplink = (board_tx_t){ .kind = BOARD_T3_ACCESS, .hz = access->tx_hz,
                    .at = now, .slot = act.slot, .color = access->color_code, .needs_ptt = call };
                memcpy(uplink.block, act.burst, T3_CSBK_BYTES);
            } else {
                t3_ms_sent(ms, now, false);
            }
            return false;
        }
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
    valid_at[0] = valid_at[1] = false;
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
    if (access && tc < 2) {
        t3_ms_t *ms = &state_storage.t3.ms;
        busy[tc] = at;
        valid_at[tc] = true;
        unsigned index = t3_ms_at_tc(ms, tc + 1) - 1;
        t3_ms_slot(ms, block_ms, tc + 1, valid_at[index], busy[index]);
    }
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

const char *board_access_status(void)
{
    if (!access)
        return NULL;
    if (mode == RADIO_MOD_P25_TRUNK) {
        const p25_follow_view_t *v = &state_storage.air.follow.view;
        if (v->state != P25_FOLLOW_CONTROL)
            return NULL;
        if (v->reg == P25_REG_DENIED || v->req == P25_REQ_DENIED)
            return "P25 denied";
        if (v->req == P25_REQ_NO_CHAN)
            return "No P1 grant";
        if (v->reg == P25_REG_AFF)
            return "P25 affiliating";
        if (v->reg == P25_REG_READY)
            return requested ? "Requesting TG" : "P25 ready";
    } else {
        const t3_ms_t *ms = &state_storage.t3.ms;
        if (ms->state != T3_CAMPED)
            return NULL;
        if (ms->aloha.offset)
            return "T3 offset RX";
        if (ms->reg == T3_REG_DENIED)
            return "T3 denied";
        if (ms->reg == T3_REG_OK || ms->reg == T3_REG_NOT_NEEDED)
            return requested ? "Requesting TG" : "T3 ready";
    }
    return NULL;
}

bool board_access_ptt(bool down, uint32_t now)
{
    if (!access)
        return false;
    if (down)
        requested_ms = now;
    sent_request = false;
    if (mode == RADIO_MOD_P25_TRUNK) {
        p25_follow_t *f = &state_storage.air.follow;
        p25_follow_ptt(f, down, now);
        requested = down && f->view.req == P25_REQ_WAIT;
        if (!down && f->view.req == P25_REQ_TALK)
            p25_follow_talk_end(f, now);
    } else {
        t3_ms_t *ms = &state_storage.t3.ms;
        if (!down && requested)
            t3_ms_cancel(ms, now);
        requested = down && ms->state == T3_CAMPED && ms->confirmed &&
            ms->syscode == access->network && !ms->unverified &&
            (ms->reg == T3_REG_OK || ms->reg == T3_REG_NOT_NEEDED) &&
            t3_ms_request(ms, now, access->destination_id, true, false);
    }
    if (!down && uplink.needs_ptt)
        uplink.kind = BOARD_IDLE;
    return requested;
}

const board_tx_t *board_access_next(uint32_t now)
{
    if (!access)
        return NULL;
    if (requested && now - requested_ms > 5000)
        board_access_ptt(false, now);
    if (!uplink.kind && requested && sent_request) {
        if (mode == RADIO_MOD_P25_TRUNK) {
            const p25_follow_view_t *v = &state_storage.air.follow.view;
            if (!state_storage.air.tune_pending && v->req == P25_REQ_TALK &&
                v->reg == P25_REG_READY && v->sys_ok && !v->unverified && !v->enc &&
                v->src == access->source_id && v->tg == access->destination_id &&
                v->slot == 0xff && v->talk_hz && v->talk_hz != v->voice_hz)
                uplink = (board_tx_t){ .kind = BOARD_P25_TALK, .hz = v->talk_hz,
                                       .at = now, .needs_ptt = true };
        } else {
            t3_ms_t *ms = &state_storage.t3.ms;
            const t3_call_t *c = &ms->call;
            if (!state_storage.t3.pending && state_storage.t3.tune.payload &&
                state_storage.t3.tune.chan.rx_hz == c->chan.rx_hz && state_storage.t3.tune.slot == c->slot &&
                ms->ax.result == T3_RES_GRANTED && t3_ms_can_talk(ms) && c->ours && c->group &&
                c->op == T3_OP_TV_GRANT && !c->offset && !c->als && c->src == access->source_id &&
                c->dst == access->destination_id && c->chan.tx_hz && c->chan.tx_hz != c->chan.rx_hz &&
                (int32_t)(now - state_storage.t3.settled_at) >= 0) {
                uplink = (board_tx_t){ .kind = BOARD_T3_TALK, .hz = c->chan.tx_hz, .at = now,
                    .slot = c->slot, .color = c->chan.cc == T3_CC_ANY ? access->color_code : c->chan.cc,
                    .needs_ptt = true };
            }
        }
    }
    if (uplink.kind == BOARD_T3_TALK && (!t3_ms_can_talk(&state_storage.t3.ms) ||
        !state_storage.t3.ms.call.ours || state_storage.t3.ms.call.offset ||
        state_storage.t3.ms.call.chan.tx_hz != uplink.hz ||
        state_storage.t3.ms.call.slot != uplink.slot || state_storage.t3.ms.call.dst != access->destination_id))
        uplink.kind = BOARD_IDLE;
    if (uplink.kind == BOARD_T3_ACCESS &&
        (state_storage.t3.ms.state != T3_CAMPED || state_storage.t3.ms.unverified ||
         state_storage.t3.ms.aloha.offset || state_storage.t3.ms.syscode != access->network ||
         !state_storage.t3.ms.ax.to_air))
        board_access_done(false, now);
    return uplink.kind ? &uplink : NULL;
}

/* The full DMR DAC takes over the follower's storage during a grant.
 * Freeze the release CSBK before handing it to DMA. */
bool board_access_release(uint8_t *block, uint32_t now)
{
    if (uplink.kind != BOARD_T3_TALK || !access || !requested)
        return false;
    t3_ms_t *ms = &state_storage.t3.ms;
    t3_ms_end_call(ms, now);
    if (!ms->tx.then_return || ms->tx.count != T3_N_MAINT)
        return false;
    memcpy(block, ms->tx.burst, T3_CSBK_BYTES);
    return true;
}

void board_access_done(bool ok, uint32_t now)
{
    if (uplink.needs_ptt)
        sent_request = ok;
    switch (uplink.kind) {
    case BOARD_T3_ACCESS:
        t3_ms_sent(&state_storage.t3.ms, now, ok);
        if (ok)
            state_storage.t3.pending = true;
        break;
    case BOARD_P25_ISP:
        state_storage.air.tune_pending = true;
        break;
    case BOARD_P25_TALK:
        p25_follow_talk_end(&state_storage.air.follow, now);
        requested = false;
        break;
    default:
        break;
    }
    uplink.kind = BOARD_IDLE;
}
