/* SPDX-License-Identifier: GPL-3.0-or-later
 * Synthetic monitor inputs for the Cortex-M4 DMA test. No hardware access.
 */
#include "advanced_digital.h"
#include "air/air_syms.h"
#include "dmr/fec/dmrFec.h"
#include "dmr/fec/dmrCach.h"
#include "p25/p25_tsbk.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool start(void) { return true; }
static void stop(void) {}
static uint16_t accept(const int16_t *s, uint16_t n) { (void)s; return n; }

static void nxdn(bool wide)
{
    hal_baseband_t bb = { .tx_rate_hz = 24000, .tx_hi_hz = 3000, .tx_counts_per_khz = 600,
                          .tx_start = start, .tx_write = accept, .tx_stop = stop };
    const uint8_t speech[9] = {0xb1,0xa8,0x22,0x25,0x6b,0xd1,0x6c,0xcf,0x67};
    rt950_nx_tx_t tx;
    assert(rt950_nx_tx_open(&tx, wide, 7, 123, 9, false, &bb));
    unsigned sent = 0;
    for (unsigned i = 0; !tx.done && i < 200; i++) {
        while (sent < 28 && rt950_nx_tx_voice(&tx, speech))
            sent++;
        if (sent == 28)
            rt950_nx_tx_end(&tx, speech);
        int16_t block[480];
        uint16_t n = rt950_nx_tx_pull(&tx, block, 480);
        fwrite(block, 2, n, stdout);
    }
    assert(tx.done);
}

static void control(p25_tsbk_t msg)
{
    uint8_t block[P25_TSBK_BYTES], unit[P25_UNIT_BYTES_MAX];
    msg.last = true;
    p25_tsbk_make(&msg, block);
    unsigned n = p25_isp_unit(unit, 0x293, block);
    for (unsigned i = 0; i < n; i++) {
        int16_t sample = air_sym_level(air_sym_get(unit, i)) * 300;
        for (unsigned j = 0; j < 5; j++)
            fwrite(&sample, 2, 1, stdout);
    }
}

static void p25(bool tdma)
{
    for (unsigned i = 0; i < 5; i++) {
        control((p25_tsbk_t){ .kind = P25_TSBK_NET,
            .u.net = { .lra = 1, .wacn = 0xbee00, .sysid = 0x123, .ch = 0x1004 } });
        control((p25_tsbk_t){ .kind = P25_TSBK_IDEN,
            .u.iden = { .id = 2, .form = tdma ? P25_OP_IDEN_UP_TDMA : P25_OP_IDEN_UP,
                        .type = 3, .base = 438000000 / 5, .spacing = 100, .bw_khz8 = 100 } });
        control((p25_tsbk_t){ .kind = P25_TSBK_GRANT, .opcode = P25_OP_GRP_V_GRANT,
            .u.grant = { .ch = 0x2003, .tg = i < 2 ? 99 : 100, .src = 1234 } });
    }
}

static void p25_access(const char *action)
{
    for (unsigned i = 0; i < 8; i++) {
        control((p25_tsbk_t){ .kind = P25_TSBK_NET,
            .u.net = { .lra = 1, .wacn = 0xa4c21, .sysid = 0x123, .ch = 0x1004 } });
        if (!strcmp(action,"reg"))
            control((p25_tsbk_t){ .kind = P25_TSBK_RFSS,
                .u.site = { .sysid = 0x123, .rfss = 2, .site = 3, .ch = 0x1004 } });
        else if (!strcmp(action,"accept") || !strcmp(action,"deny"))
            control((p25_tsbk_t){ .kind = P25_TSBK_REG_RSP, .u.reg = {
                .rv = !strcmp(action,"deny") ? P25_RV_DENY : P25_RV_ACCEPT,
                .sysid = 0x123, .id = 123, .addr = 123 } });
        else if (!strcmp(action,"aff"))
            control((p25_tsbk_t){ .kind = P25_TSBK_AFF_RSP,
                .u.aff = { .global = true, .gav = P25_RV_ACCEPT, .tg = 100, .dst = 123 } });
        else {
            control((p25_tsbk_t){ .kind = P25_TSBK_IDEN, .u.iden = {
                .id = 2, .form = !strcmp(action,"tdma") ? P25_OP_IDEN_UP_TDMA : P25_OP_IDEN_UP,
                .type = 3, .tx_off = -20,
                .base = 438000000 / 5, .spacing = 100, .bw_khz8 = 100 } });
            control((p25_tsbk_t){ .kind = P25_TSBK_GRANT, .opcode = P25_OP_GRP_V_GRANT,
                .u.grant = { .ch = 0x2003, .tg = 100, .src = 123,
                    .svc = !strcmp(action,"protected") ? P25_SVC_PROTECTED : 0 } });
        }
    }
}

static void tier3(const char *action)
{
    const t3_syscode_t site = { T3_MODEL_LARGE, 12, 0, T3_PAR_AB };
    const uint8_t sync[] = {0xdf,0xf5,0x7d,0x75,0xdf,0x5d};
    for (unsigned i = 0; i < 24; i++) {
        t3_csbk_t msg = { .lb = true, .op = T3_OP_C_ALOHA };
        msg.u.aloha.syscode = t3_syscode_join(&site);
        msg.u.aloha.nrand_wait = msg.u.aloha.backoff = 6;
        msg.u.aloha.version = 2;
        if (action) {
            msg.u.aloha.reg = true;
            if (i >= 4 && !(i & 1) && !strcmp(action,"ack"))
                msg = (t3_csbk_t){ .lb = true, .op = T3_OP_C_ACKD,
                    .u.ack = { .reason = T3_RC_REG_ACCEPTED, .dst = 123, .src = T3_ID_REGI } };
            if (i >= 4 && !(i & 1) && !strcmp(action,"grant"))
                msg = (t3_csbk_t){ .lb = true, .op = T3_OP_TV_GRANT,
                    .u.grant = { .lpcn = 4, .slot = 2, .dst = 9, .src = 123 } };
        } else if (i >= 12 && !(i & 1)) {
            msg = (t3_csbk_t){ .lb = true, .op = T3_OP_TV_GRANT,
                .u.grant = { .lpcn = 4, .slot = 2, .dst = i < 16 ? 99 : 9, .src = 1234 } };
        }
        uint8_t bytes[12], burst[33] = {0};
        assert(t3_csbk_build(&msg, T3_CRC_MASK_CSBK, bytes));
        dmrFecBptcEncode(bytes, burst);
        dmrFecSlotTypeEncode(1, T3_DT_CSBK, burst);
        for (unsigned j = 0; j < 6; j++) {
            burst[13 + j] |= sync[j] >> 4;
            burst[14 + j] |= sync[j] << 4;
        }
        uint32_t cach = dmrCachBuild(0, i & 1, 0, 0);
        putchar(cach >> 16); putchar(cach >> 8); putchar(cach);
        fwrite(burst, 1, sizeof burst, stdout);
    }
}

/* Reuse the pinned MIT RadioFoundry generator for slot ordering, voice
 * FEC, scrambling, ESS and PTT metadata. Only linked in this host program. */
#define main rf_phase2_tests
#include "p25p2Test.c"
#undef main

static void phase2_voice(void)
{
    new_channel(p25p2_seed(sys.wacn, sys.sysid, sys.nac));
    ess_make(P25_ALGID_CLEAR, 0);
    const int sequence[] = {T_IDLE, T_IDLE, T_PTT, T_PTT, T_V4, T_ACTIVE,
                            T_V4, T_V4, T_V4, T_V2, T_V4, T_ACTIVE};
    unsigned n = 0;
    for (unsigned i = 0; i < 24; i++) {
        unsigned pos = i % 12;
        int kind = p25p2_lch_of(pos) ? sequence[n++] : T_IDLE;
        tx_burst(tx[tx_n++], pos, kind, true);
    }
    tx_isch(0);
    for (int i = 0; i < tx_n; i++)
        for (unsigned j = 0; j < P25P2_BURST_SYMS; j++) {
            int16_t sample = air_sym_level(air_sym_get(tx[i], j)) * 300;
            for (int k = 0; k < 4; k++)
                fwrite(&sample, 2, 1, stdout);
        }
}

static void phase1_voice(void)
{
    p25_call_tx_t call;
    p25_lc_t lc = {.lcf = P25_LCF_GROUP, .tgid = 100, .src = 1234};
    p25_call_tx_begin(&call, 0x293, &lc, P25_SS_IDLE);
    const uint8_t imbe[] = {0x3d,0xdd,0x05,0xb6,0x31,0x6d,0x80,0xb1,0xd7,0x82,0x22};
    unsigned sent = 0;
    for (unsigned j = 0; j < 100 && !p25_call_tx_done(&call); j++) {
        if (p25_call_tx_wants_voice(&call)) {
            if (sent++ < 27)
                p25_call_tx_voice(&call, imbe);
            else
                p25_call_tx_end(&call, imbe);
        }
        uint16_t first;
        unsigned n = p25_call_tx_ready(&call, &first);
        for (unsigned i = 0; i < n; i++) {
            int16_t sample = air_sym_level(air_sym_get(call.unit, first+i)) * 300;
            for (int k = 0; k < 5; k++)
                fwrite(&sample, 2, 1, stdout);
        }
        p25_call_tx_sent(&call, n);
    }
    assert(p25_call_tx_done(&call));
}

static void tier3_voice(void)
{
    for (unsigned i = 0; i < 24; i++) {
        uint8_t burst[33] = {0};
        uint32_t cach = dmrCachBuild(0, i & 1, 0, 0);
        unsigned part = (i / 2) % 6;
        const uint8_t lcss[] = {0,1,3,3,3,2};
        uint16_t emb = dmrFecEmbEncode(1, false, lcss[part]);
        uint64_t center = !(i & 1) ? 0xdff57d75df5dULL :
            !part ? 0x755fd7df75f7ULL : ((uint64_t)(emb >> 8) << 40) | (emb & 255);
        for (unsigned k = 0; k < 24; k++)
            air_sym_put(burst, 54+k, (center >> (46-2*k)) & 3);
        putchar(cach >> 16); putchar(cach >> 8); putchar(cach);
        fwrite(burst, 1, sizeof burst, stdout);
    }
}

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    if (!strcmp(argv[1], "nx48")) nxdn(false);
    else if (!strcmp(argv[1], "nx96")) nxdn(true);
    else if (!strcmp(argv[1], "p1")) p25(false);
    else if (!strcmp(argv[1], "p2")) p25(true);
    else if (!strcmp(argv[1], "t3")) tier3(NULL);
    else if (!strncmp(argv[1], "t3-", 3)) tier3(argv[1]+3);
    else if (!strncmp(argv[1], "p25-", 4)) p25_access(argv[1]+4);
    else if (!strcmp(argv[1], "p1voice")) phase1_voice();
    else if (!strcmp(argv[1], "p2voice")) phase2_voice();
    else if (!strcmp(argv[1], "t3voice")) tier3_voice();
    else return 1;
    return ferror(stdout);
}
