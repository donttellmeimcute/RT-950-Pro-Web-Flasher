/* SPDX-License-Identifier: GPL-3.0-or-later
 * Portable protocol integration for the RT-950 Pro discriminator/DAC path.
 */
#include "advanced_digital.h"
#include "air/air_syms.h"
#include <string.h>

#if !CONFIG_P25_TRUNK || !CONFIG_P25_PHASE2 || !CONFIG_DMR_TRUNK
#error Build with CONFIG_P25_TRUNK, CONFIG_P25_PHASE2 and CONFIG_DMR_TRUNK.
#endif

static void end_audio(rt950_adv_rx_t *r)
{
    bool was = r->admitted;
    r->admitted = false;
    if (was && r->sink && r->sink->end)
        r->sink->end(r->ctx);
}

static void emit_voice(rt950_adv_rx_t *r, rt950_adv_codec_t codec,
                       const uint8_t *data, uint8_t len)
{
    if (r->open && !r->tune_pending && r->admitted && r->sink && r->sink->voice)
        r->sink->voice(r->ctx, codec, data, len);
}

static void nx_update(const nxdn_call_t *c, void *ctx)
{
    rt950_adv_rx_t *r = ctx;
    bool individual = c->vcall.call_type == NXDN_CALL_INDIVIDUAL;
    bool group = c->vcall.call_type == NXDN_CALL_GROUP ||
                 c->vcall.call_type == NXDN_CALL_BROADCAST;
    uint8_t expected = r->mode == RT950_ADV_NXDN96 ?
                       NXDN_VOICE_9600_EHR : NXDN_VOICE_4800_EHR;
    bool match = (individual && r->nx_unit && c->vcall.dst == r->nx_unit) ||
                 (group && (!r->nx_group || c->vcall.dst == r->nx_group ||
                            c->vcall.dst == NXDN_ID_ALL));
    if (!c->have_vcall || c->vcall.cipher != NXDN_CIPHER_NONE ||
        (c->vcall.voice_opt & 7u) != expected ||
        (r->nx_ran && c->ran != r->nx_ran) || !match)
        end_audio(r);
    else
        r->admitted = true;
}

static void nx_voice(const uint8_t frame[NXDN_EHR_BYTES], void *ctx)
{
    emit_voice(ctx, RT950_ADV_AMBE_EHR, frame, NXDN_EHR_BYTES);
}

static void rx_end(void *ctx)
{
    end_audio(ctx);
}

static const nxdn_call_sink_t nx_sink = {
    .start = nx_update, .update = nx_update, .voice = nx_voice, .end = rx_end,
};

static void p25_unit(const p25_rx_unit_t *u, void *ctx)
{
    rt950_adv_rx_t *r = ctx;
    if (r->following && !r->tune_pending)
        p25_follow_unit(&r->follow, u, r->now_ms);
}

static void p1_update(const p25_call_t *c, void *ctx)
{
    rt950_adv_rx_t *r = ctx;
    if (r->mode != RT950_ADV_P25_PHASE1 || r->tune_pending)
        return;
    p25_follow_call(&r->follow, c, r->now_ms);
    bool match = c->have_lc &&
        ((r->tune.what == P25_FOLLOW_TUNE_GROUP &&
          c->lc.lcf == P25_LCF_GROUP && c->lc.tgid == r->tune.id) ||
         (r->tune.what == P25_FOLLOW_TUNE_UNIT &&
          c->lc.lcf == P25_LCF_UNIT && c->lc.dst == r->tune.id));
    if (!r->tune_pending && match && c->have_alg && c->algid == P25_ALGID_CLEAR)
        r->admitted = true;
    else
        end_audio(r);
}

static void p1_voice(const uint8_t frame[P25_IMBE_BYTES], uint8_t errs, void *ctx)
{
    (void)errs; /* decoder owns concealment; do not synthesize replacement data */
    emit_voice(ctx, RT950_ADV_IMBE, frame, P25_IMBE_BYTES);
}

static const p25_call_sink_t p1_sink = {
    .start = p1_update, .update = p1_update, .voice = p1_voice,
    .end = rx_end, .unit = p25_unit,
};

static void p2_update(const p25p2_call_t *c, void *ctx)
{
    rt950_adv_rx_t *r = ctx;
    if (r->tune_pending)
        return;
    if (p25p2_call_encrypted(c)) {
        end_audio(r);
        p25_follow_slot(&r->follow, P25_FOLLOW_SLOT_ENC, 0, r->now_ms);
        return;
    }
    /* Do not leak a different call on the carrier: require its addressed ID. */
    if (c->have_dst && c->dst == r->tune.id &&
        c->group == (r->tune.what == P25_FOLLOW_TUNE_GROUP) &&
        c->have_alg && c->algid == P25_ALGID_CLEAR)
        r->admitted = true;
    else
        end_audio(r);
}

static void p2_voice(const uint8_t frame[P25P2_VOICE_BYTES], uint8_t errs, void *ctx)
{
    rt950_adv_rx_t *r = ctx;
    if (!r->tune_pending && r->admitted) {
        const p25p2_call_t *c = &r->rx.p2.call;
        p25_follow_slot(&r->follow, P25_FOLLOW_SLOT_VOICE,
                        c->have_src ? c->src : 0, r->now_ms);
    }
    if (errs != 7)
        emit_voice(r, RT950_ADV_AMBE_EHR, frame, P25P2_VOICE_BYTES);
}

static void p2_end(p25p2_why_t why, void *ctx)
{
    rt950_adv_rx_t *r = ctx;
    end_audio(r);
    if (!r->tune_pending && (why == P25P2_WHY_END_PTT ||
        why == P25P2_WHY_IDLE || why == P25P2_WHY_HANGTIME))
        p25_follow_slot(&r->follow, P25_FOLLOW_SLOT_END, 0, r->now_ms);
}

static const p25p2_sink_t p2_sink = {
    .start = p2_update, .update = p2_update, .voice = p2_voice, .end = p2_end,
};

static void chunks(const air_chunk_t *c, void *ctx)
{
    rt950_adv_rx_t *r = ctx;
    if (r->open && !r->tune_pending)
        air_framer_rx(&r->framer, c);
}

static bool pipeline(rt950_adv_rx_t *r, const air_mode_t *m,
                     void *context, uint16_t frame_syms)
{
    air_framer_init(&r->framer, m, context, r->frame, NULL, frame_syms);
    return air_softmodem_rx_open(&r->modem, &m->profile, RT950_ADV_SAMPLE_RATE,
                                r->counts_per_khz, 0, chunks, r);
}

void rt950_adv_stop(rt950_adv_rx_t *r)
{
    if (!r)
        return;
    end_audio(r);
    if (r->following)
        p25_follow_end(&r->follow);
    r->open = r->following = r->tune_pending = false;
}

bool rt950_adv_nxdn_open(rt950_adv_rx_t *r, bool rate9600, uint8_t ran,
                         uint16_t group, uint16_t unit, uint16_t counts,
                         const rt950_adv_sink_t *sink, void *ctx)
{
    if (!r || !sink || ran > 63 || unit > NXDN_UNIT_MAX)
        return false;
    rt950_adv_stop(r);
    memset(r, 0, sizeof *r);
    r->sink = sink;
    r->ctx = ctx;
    r->counts_per_khz = counts;
    r->nx_ran = ran;
    r->nx_group = group;
    r->nx_unit = unit;
    r->mode = rate9600 ? RT950_ADV_NXDN96 : RT950_ADV_NXDN48;
    nxdn_call_rx_init(&r->rx.nx, ran, &nx_sink, r);
    r->open = pipeline(r, rate9600 ? &nxdn_air_mode_9600 : &nxdn_air_mode,
                       &r->rx.nx.rx, NXDN_FRAME_SYMS);
    return r->open;
}

void rt950_p25_tune(uint32_t hz, uint8_t what, uint32_t id, void *ctx)
{
    rt950_adv_rx_t *r = ctx;
    /* The hook runs within a decoder callback. Never change its framer or
     * hardware here; the radio task acknowledges a settled retune later. */
    end_audio(r);
    r->tune = (rt950_adv_tune_t){
        .hz = hz, .id = id, .what = what, .slot = r->follow.view.slot,
    };
    r->tune_pending = true;
}

static const p25_follow_hooks_t p25_hooks = { .tune = rt950_p25_tune };

bool rt950_adv_p25_open(rt950_adv_rx_t *r, const p25_follow_cfg_t *cfg,
                        uint16_t counts, const rt950_adv_sink_t *sink,
                        void *ctx, uint32_t now_ms)
{
    if (!r || !cfg || !sink || !cfg->cc || !cfg->ncc ||
        (cfg->ngroups && !cfg->groups) || (cfg->iden_set && !cfg->iden))
        return false;
    rt950_adv_stop(r);
    memset(r, 0, sizeof *r);
    r->sink = sink;
    r->ctx = ctx;
    r->counts_per_khz = counts;
    r->cfg = *cfg;
    r->cfg.flags &= (P25_FOLLOW_PLAN_ONLY | P25_FOLLOW_ALL_GROUPS |
                    P25_FOLLOW_NO_UNIT);
    r->cfg.flags |= P25_FOLLOW_SKIP_ENC;
    r->cfg.fallback_ms = 0;
    r->now_ms = now_ms;
    r->following = r->open = true;
    p25_follow_begin(&r->follow, &r->cfg, &p25_hooks, r, now_ms);
    return true;
}

bool rt950_p25_join(rt950_adv_rx_t *r, const p25_follow_cfg_t *cfg,
                    const rt950_adv_sink_t *sink, const p25_follow_hooks_t *hooks, uint32_t now)
{
    if (!cfg || !hooks || !hooks->send || hooks->tune != rt950_p25_tune ||
        cfg->ncc != 1 || !cfg->cc || !cfg->cc->tx_hz || !cfg->cc->hz ||
        !cfg->unit_id || cfg->unit_id >= 0xffffff || !cfg->talk_group ||
        !cfg->wacn || cfg->wacn > 0xfffff || !cfg->sysid || cfg->sysid > 0xfff ||
        cfg->nac > 0xfff || cfg->nac == P25_NAC_ANY || cfg->nac == P25_NAC_REPEAT_ANY ||
        !rt950_adv_p25_open(r, cfg, 0, sink, NULL, now))
        return false;
    p25_follow_end(&r->follow);
    r->cfg.flags = P25_FOLLOW_SKIP_ENC | P25_FOLLOW_NO_UNIT | P25_FOLLOW_TX;
    p25_follow_begin(&r->follow, &r->cfg, hooks, r, now);
    return true;
}

bool rt950_adv_tune_requested(const rt950_adv_rx_t *r, rt950_adv_tune_t *out)
{
    if (!r || !out || !r->open || !r->tune_pending)
        return false;
    *out = r->tune;
    return true;
}

bool rt950_adv_retuned(rt950_adv_rx_t *r, uint32_t hz, uint32_t now_ms)
{
    if (!r || !r->open || !r->following || !r->tune_pending || hz != r->tune.hz)
        return false;
    r->now_ms = now_ms;
    bool ok;
    if (r->tune.what != P25_FOLLOW_TUNE_CONTROL && r->tune.slot < 2) {
        r->mode = RT950_ADV_P25_PHASE2;
        p25p2_sys_t sys = { .wacn = r->follow.view.wacn,
                            .sysid = r->follow.view.sysid,
                            .nac = r->follow.view.nac };
        p25p2_rx_init(&r->rx.p2, &p2_sink, r);
        p25p2_rx_open(&r->rx.p2, r->tune.slot,
                      sys.wacn <= 0xfffffu && sys.sysid <= 0xfffu &&
                      sys.nac <= 0xfffu ? &sys : NULL);
        ok = pipeline(r, &p25p2_air_mode, &r->rx.p2, P25P2_BURST_SYMS);
    } else {
        bool control = r->tune.what == P25_FOLLOW_TUNE_CONTROL;
        r->mode = control ? RT950_ADV_P25_CONTROL : RT950_ADV_P25_PHASE1;
        p25_call_rx_init(&r->rx.p1, control ? r->cfg.nac : P25_NAC_ANY, &p1_sink, r);
        r->rx.p1.rx.trunk = true;
        ok = pipeline(r, &p25_air_mode, &r->rx.p1.rx, P25_UNIT_SYMS_MAX);
    }
    if (!ok) {
        rt950_adv_stop(r);
        return false;
    }
    r->tune_pending = false;
    p25_follow_retuned(&r->follow, now_ms);
    return true;
}

void rt950_adv_samples(rt950_adv_rx_t *r, const int16_t *pcm, uint16_t n,
                       uint32_t first_us, uint32_t now_ms)
{
    if (!r || !pcm || !n || !r->open || r->tune_pending)
        return;
    r->now_ms = now_ms;
    air_softmodem_rx(&r->modem, pcm, n, first_us);
}

void rt950_adv_tick(rt950_adv_rx_t *r, uint32_t now_ms)
{
    if (r && r->open && r->following) {
        r->now_ms = now_ms;
        p25_follow_tick(&r->follow, now_ms);
    }
}

/* NXDN: TX never reaches the PA in this module. */
bool rt950_nx_tx_open(rt950_nx_tx_t *t, bool rate9600, uint8_t ran,
                      uint16_t source, uint16_t destination, bool individual,
                      const hal_baseband_t *bb)
{
    if (!t)
        return false;
    memset(t, 0, sizeof *t);
    if (!bb || bb->tx_rate_hz != RT950_ADV_SAMPLE_RATE || !bb->tx_counts_per_khz ||
        ran > 63 || !source || source > NXDN_UNIT_MAX || !destination ||
        (individual && destination > NXDN_UNIT_MAX))
        return false;
    const air_mode_t *m = rate9600 ? &nxdn_air_mode_9600 : &nxdn_air_mode;
    if (!air_softmodem_tx_open(&t->modem, &m->profile, bb))
        return false;
    nxdn_vcall_t v = { .msg = NXDN_MSG_VCALL, .src = source, .dst = destination,
        .call_type = individual ? NXDN_CALL_INDIVIDUAL : NXDN_CALL_GROUP,
        .voice_opt = rate9600 ? NXDN_VOICE_9600_EHR : NXDN_VOICE_4800_EHR,
        .cipher = NXDN_CIPHER_NONE };
    nxdn_call_tx_begin(&t->call, &v, ran, NXDN_DIR_INBOUND, rate9600);
    t->open = true;
    return true;
}

bool rt950_nx_tx_voice(rt950_nx_tx_t *t, const uint8_t ehr[NXDN_EHR_BYTES])
{
    return t && t->open && !t->done && ehr && nxdn_call_tx_voice(&t->call, ehr);
}

void rt950_nx_tx_end(rt950_nx_tx_t *t, const uint8_t silence[NXDN_EHR_BYTES])
{
    if (t && t->open && !t->done && silence && !t->flushing)
        nxdn_call_tx_end(&t->call, silence);
}

uint16_t rt950_nx_tx_pull(rt950_nx_tx_t *t, int16_t *pcm, uint16_t capacity)
{
    if (!t || !pcm || !t->open || t->done || !t->modem.sps)
        return 0;
    uint16_t n = 0;
    while (capacity - n >= t->modem.sps) {
        if (nxdn_call_tx_done(&t->call)) {
            if (!t->flushing) {
                t->flushing = true;
                t->tail = air_softmodem_tx_tail(&t->modem);
            }
            if (!t->tail) {
                t->done = true;
                break;
            }
            --t->tail;
            n += air_softmodem_tx_sym(&t->modem, AIR_SOFTMODEM_TX_NONE, pcm + n);
            continue;
        }
        uint16_t first;
        if (!nxdn_call_tx_ready(&t->call, &first))
            break;
        uint8_t dibit = air_sym_get(nxdn_call_tx_syms(&t->call), first);
        n += air_softmodem_tx_sym(&t->modem, dibit, pcm + n);
        nxdn_call_tx_sent(&t->call, 1);
    }
    return n;
}

/* Default entry is passive, even if the caller passed transmit flags. */
bool rt950_t3_open(rt950_t3_rx_t *t, const t3_cfg_t *cfg, uint32_t now)
{
    if (!t || !cfg || !cfg->nctrl || cfg->nctrl > T3_CTRL_MAX ||
        cfg->ntg > T3_TG_MAX || cfg->auth.nsites > T3_SITES_MAX ||
        (cfg->auth.nsites && !cfg->auth.sites))
        return false;
    memset(t, 0, sizeof *t);
    t->cfg = *cfg;
    if (cfg->auth.nsites)
        memcpy(t->cfg.sites, cfg->auth.sites, cfg->auth.nsites * sizeof(uint16_t));
    t->cfg.auth.sites = t->cfg.sites;
    t->cfg.opts &= (T3_OPT_ALLCALL | T3_OPT_EMERGENCY_ANY | T3_OPT_MONITOR |
                   T3_OPT_LEARN_SYSCODE | T3_OPT_PRIVATE | T3_OPT_NO_ROAM);
    t->cfg.opts |= T3_OPT_LISTEN_ONLY;
    t->open = true;
    t->settled_at = now;
    t3_ms_start(&t->ms, &t->cfg, now);
    return true;
}

bool rt950_t3_join(rt950_t3_rx_t *t, const t3_cfg_t *cfg, uint32_t now)
{
    if (!cfg || !cfg->own_id || cfg->nctrl != 1 || !cfg->ctrl[0].tx_hz ||
        cfg->ctrl[0].cc > 15 || cfg->ntg != 1 || !cfg->tg[0].id ||
        cfg->auth.nsites != 1 || !cfg->plan.fixed.split_hz ||
        !rt950_t3_open(t, cfg, now))
        return false;
    t3_ms_stop(&t->ms);
    t->cfg.opts = T3_OPT_NO_ROAM;
    t->cfg.tg[0].flags = T3_TG_LISTEN | T3_TG_TALK;
    t3_ms_start(&t->ms, &t->cfg, now);
    return true;
}

bool rt950_t3_poll(rt950_t3_rx_t *t, uint32_t now, t3_act_t *out)
{
    if (!t || !t->open || !out)
        return false;
    if (t->pending) {
        *out = t->tune;
        return true;
    }
    t3_act_t act;
    if (!t3_ms_poll(&t->ms, now, &act))
        return false;
    if (act.type == T3_ACT_SEND && !(t->cfg.opts & T3_OPT_LISTEN_ONLY)) {
        *out = act;
        return true;
    }
    if (act.type != T3_ACT_TUNE)
        return false;
    t->tune = act;
    t->pending = true;
    *out = act;
    return true;
}

bool rt950_t3_retuned(rt950_t3_rx_t *t, uint32_t hz, uint32_t now)
{
    if (!t || !t->open || !t->pending || hz != t->tune.chan.rx_hz)
        return false;
    t->pending = false;
    t->settled_at = now + T3_SETTLE_MS;
    return true;
}

static bool t3_ready(const rt950_t3_rx_t *t, uint32_t now)
{
    return t && t->open && !t->pending && (int32_t)(now - t->settled_at) >= 0;
}

void rt950_t3_data(rt950_t3_rx_t *t, uint32_t now, uint8_t slot,
                   uint8_t type, uint8_t cc, const uint8_t data[T3_CSBK_BYTES])
{
    if (t3_ready(t, now) && data && slot >= 1 && slot <= 2 && cc <= 15)
        t3_ms_rx(&t->ms, now, slot, type, cc, data);
}

void rt950_t3_slc(rt950_t3_rx_t *t, uint32_t now, uint32_t slc)
{
    if (t3_ready(t, now))
        t3_ms_slc(&t->ms, now, slc);
}

void rt950_t3_voice_activity(rt950_t3_rx_t *t, uint32_t now, uint8_t slot, uint8_t cc)
{
    if (t3_ready(t, now) && slot >= 1 && slot <= 2 && cc <= 15) {
        t3_ms_activity(&t->ms, now, slot);
        t3_ms_call_burst(&t->ms, now, slot, cc);
    }
}

void rt950_t3_stop(rt950_t3_rx_t *t)
{
    if (t && t->open) {
        t3_ms_stop(&t->ms);
        t->open = t->pending = false;
    }
}
