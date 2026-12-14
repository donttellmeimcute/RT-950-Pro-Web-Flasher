/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RT950_BOARD_RX_H
#define RT950_BOARD_RX_H
#include "app/digital_rx.h"
#include "advanced_digital.h"

typedef union {
    rt950_adv_rx_t air;
    rt950_t3_rx_t t3;
} board_rx_workspace_t;
board_rx_workspace_t *board_rx_workspace(void);
#include "app/rt950_config.h"

/* Single owner: the radio task. No callback may retune synchronously. */
typedef struct {
    uint32_t hz;
    dv_mode_t codec;
    uint8_t slot;
    const char *label;
} board_tune_t;

bool board_rx_start(uint8_t mode, uint32_t hz, const rt950_channel_config_t *record,
                    dv_output_t out, uint32_t now);
typedef enum { BOARD_IDLE, BOARD_P25_ISP, BOARD_P25_TALK, BOARD_T3_ACCESS, BOARD_T3_TALK } board_tx_kind_t;
typedef struct {
    board_tx_kind_t kind;
    uint32_t hz, at;
    uint8_t slot, color, block[12];
    bool needs_ptt;
} board_tx_t;
const char *board_access_status(void);
bool board_access_ptt(bool down, uint32_t now);
const board_tx_t *board_access_next(uint32_t now);
bool board_access_release(uint8_t *block, uint32_t now);
void board_access_done(bool ok, uint32_t now);
void board_rx_stop(void);
bool board_rx_request(uint32_t now, board_tune_t *tune);
bool board_rx_settled(uint32_t hz, uint32_t now);
void board_rx_samples(const int16_t *block, uint32_t now);
void board_rx_cach(uint32_t word);
void board_rx_data(uint8_t slot, uint8_t type, uint8_t cc, const uint8_t *burst);
bool board_rx_t3_voice(uint8_t slot, uint8_t cc, uint32_t now);
#endif
