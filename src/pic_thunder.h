#ifndef PICTHUNDER_PIC_THUNDER_H
#define PICTHUNDER_PIC_THUNDER_H

#include "img_loader.h"
#include <stdint.h>

typedef enum PicPhase {
    PIC_PHASE_DRAWING = 0,
    PIC_PHASE_HOLD    = 1,
    PIC_PHASE_FADE    = 2,
    PIC_PHASE_DONE    = 3
} PicPhase;

typedef struct PicThunder {
    int       w;
    int       h;
    int       stride;

    uint8_t  *orig_bgr;      /* Original full-color BGR24 (owned copy) */
    uint8_t  *quant_bgr;     /* Quantized BGR24 (for fade source) */
    uint8_t  *canvas_bgr;    /* Current display BGR24 (top-down) */

    uint8_t  *idx_map;       /* Palette index per pixel (w * h) */
    uint8_t  *chain_mark;    /* 1 if already drawn by a chain (w * h) */
    uint8_t   palette[64][3];/* BGR palette (up to 64 colors) */
    int       num_colors;

    int       scan_x;
    int       scan_y;
    int       view_y0;       /* Visible Y range start (0..h) */
    int       view_y1;       /* Visible Y range end (view_y0..h) */
    uint8_t   cur_idx;

    /* Active chain state (allows animating long lightning chains visibly) */
    int       in_chain;
    int       chain_x;
    int       chain_y;
    uint8_t   chain_color;

    PicPhase  phase;
    double    hold_rem_ms;
    double    fade_elapsed_ms;
    double    fade_total_ms;
    int       paused;
} PicThunder;

int  pic_thunder_init(PicThunder *pt, const LoadedImage *src, int num_colors);
void pic_thunder_free(PicThunder *pt);
void pic_thunder_reset(PicThunder *pt);
void pic_thunder_set_view_range(PicThunder *pt, int y0, int y1);
void pic_thunder_finish_now(PicThunder *pt);

/* Advances animation by dt_ms milliseconds (speed_level: 1..5). Returns 1 if canvas changed. */
int  pic_thunder_tick(PicThunder *pt, int speed_level, double dt_ms);

#endif /* PICTHUNDER_PIC_THUNDER_H */
