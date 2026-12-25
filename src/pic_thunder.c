#include "pic_thunder.h"
#include <stdlib.h>
#include <string.h>

/* -------------------------------------------------------------------------
 * Fast Median-Cut Quantizer (5-5-5 bit histogram -> 16/32/64 palette)
 * ------------------------------------------------------------------------- */

typedef struct HistEntry {
    uint8_t  b, g, r;
    uint32_t count;
} HistEntry;

typedef struct ColorBox {
    int start;
    int count;
    uint8_t rmin, rmax;
    uint8_t gmin, gmax;
    uint8_t bmin, bmax;
    uint64_t pop;
} ColorBox;

static int g_sort_axis = 0;

static int cmp_hist_entry(const void *a, const void *b)
{
    const HistEntry *ha = (const HistEntry *)a;
    const HistEntry *hb = (const HistEntry *)b;
    if (g_sort_axis == 0) return (int)ha->b - (int)hb->b;
    if (g_sort_axis == 1) return (int)ha->g - (int)hb->g;
    return (int)ha->r - (int)hb->r;
}

static void box_update_bounds(ColorBox *box, const HistEntry *entries)
{
    int i;
    box->rmin = box->gmin = box->bmin = 255;
    box->rmax = box->gmax = box->bmax = 0;
    box->pop = 0;
    for (i = 0; i < box->count; i++) {
        const HistEntry *e = &entries[box->start + i];
        if (e->r < box->rmin) box->rmin = e->r;
        if (e->r > box->rmax) box->rmax = e->r;
        if (e->g < box->gmin) box->gmin = e->g;
        if (e->g > box->gmax) box->gmax = e->g;
        if (e->b < box->bmin) box->bmin = e->b;
        if (e->b > box->bmax) box->bmax = e->b;
        box->pop += e->count;
    }
}

static void build_monochrome_image(PicThunder *pt, int levels)
{
    uint32_t yhist[256];
    uint64_t total_px = (uint64_t)pt->w * (uint64_t)pt->h;
    int y, x, i;
    int thresh[3] = { 128, 128, 128 };

    memset(yhist, 0, sizeof(yhist));
    for (y = 0; y < pt->h; y++) {
        const uint8_t *row = pt->orig_bgr + (size_t)y * (size_t)pt->stride;
        for (x = 0; x < pt->w; x++) {
            uint32_t lum = (row[x * 3 + 2] * 77u + row[x * 3 + 1] * 150u + row[x * 3 + 0] * 29u) >> 8;
            yhist[lum]++;
        }
    }

    if (levels <= 2) {
        /* Otsu's automatic thresholding for crisp 2-level black & white */
        double sum_all = 0.0, sum_b = 0.0;
        uint64_t w_b = 0;
        double best_var = -1.0;
        int best_t = 128;

        for (i = 0; i < 256; i++)
            sum_all += (double)i * (double)yhist[i];

        for (i = 0; i < 255; i++) {
            w_b += yhist[i];
            if (w_b == 0) continue;
            uint64_t w_f = total_px - w_b;
            if (w_f == 0) break;
            sum_b += (double)i * (double)yhist[i];
            double m_b = sum_b / (double)w_b;
            double m_f = (sum_all - sum_b) / (double)w_f;
            double diff = m_b - m_f;
            double var = (double)w_b * (double)w_f * diff * diff;
            if (var > best_var) {
                best_var = var;
                best_t = i;
            }
        }
        thresh[0] = best_t;

        pt->num_colors = 2;
        pt->palette[0][0] = 24;  pt->palette[0][1] = 24;  pt->palette[0][2] = 28;
        pt->palette[1][0] = 242; pt->palette[1][1] = 244; pt->palette[1][2] = 246;
    } else {
        /* 4-level grayscale using quartile thresholds */
        uint64_t targets[3] = { total_px / 4, total_px / 2, (total_px * 3) / 4 };
        uint64_t acc = 0;
        int ti = 0;
        for (i = 0; i < 256 && ti < 3; i++) {
            acc += yhist[i];
            while (ti < 3 && acc >= targets[ti]) {
                thresh[ti++] = i;
            }
        }
        pt->num_colors = 4;
        pt->palette[0][0] = 22;  pt->palette[0][1] = 22;  pt->palette[0][2] = 26;
        pt->palette[1][0] = 96;  pt->palette[1][1] = 98;  pt->palette[1][2] = 104;
        pt->palette[2][0] = 172; pt->palette[2][1] = 175; pt->palette[2][2] = 180;
        pt->palette[3][0] = 242; pt->palette[3][1] = 244; pt->palette[3][2] = 248;
    }

    for (y = 0; y < pt->h; y++) {
        const uint8_t *srow = pt->orig_bgr + (size_t)y * (size_t)pt->stride;
        uint8_t *qrow = pt->quant_bgr + (size_t)y * (size_t)pt->stride;
        uint8_t *irow = pt->idx_map + (size_t)y * (size_t)pt->w;
        for (x = 0; x < pt->w; x++) {
            int lum = (int)((srow[x * 3 + 2] * 77u + srow[x * 3 + 1] * 150u + srow[x * 3 + 0] * 29u) >> 8);
            uint8_t idx;
            if (levels <= 2) {
                idx = (lum > thresh[0]) ? 1 : 0;
            } else {
                if (lum <= thresh[0]) idx = 0;
                else if (lum <= thresh[1]) idx = 1;
                else if (lum <= thresh[2]) idx = 2;
                else idx = 3;
            }
            irow[x] = idx;
            qrow[x * 3 + 0] = pt->palette[idx][0];
            qrow[x * 3 + 1] = pt->palette[idx][1];
            qrow[x * 3 + 2] = pt->palette[idx][2];
        }
        if (pt->w * 3 < pt->stride)
            memset(qrow + pt->w * 3, 0, (size_t)(pt->stride - pt->w * 3));
    }
}

static void build_quantized_image(PicThunder *pt, int target_colors)
{
    uint32_t *hist;
    HistEntry *entries = NULL;
    uint8_t *lut = NULL;
    int num_entries = 0;
    int y, x, i;
    ColorBox boxes[64];
    int num_boxes = 1;

    if (target_colors == 2 || target_colors == 4) {
        build_monochrome_image(pt, target_colors);
        return;
    }

    hist = (uint32_t *)calloc(32768, sizeof(uint32_t));
    if (target_colors < 2) target_colors = 16;
    if (target_colors > 64) target_colors = 64;

    if (!hist)
        return;

    /* 1. Build 5-5-5 histogram */
    for (y = 0; y < pt->h; y++) {
        const uint8_t *row = pt->orig_bgr + (size_t)y * (size_t)pt->stride;
        for (x = 0; x < pt->w; x++) {
            uint32_t b5 = row[x * 3 + 0] >> 3;
            uint32_t g5 = row[x * 3 + 1] >> 3;
            uint32_t r5 = row[x * 3 + 2] >> 3;
            hist[(r5 << 10) | (g5 << 5) | b5]++;
        }
    }

    for (i = 0; i < 32768; i++) {
        if (hist[i] > 0)
            num_entries++;
    }

    entries = (HistEntry *)malloc((size_t)(num_entries > 0 ? num_entries : 1) * sizeof(HistEntry));
    lut = (uint8_t *)malloc(32768);
    if (!entries || !lut) {
        free(hist);
        free(entries);
        free(lut);
        return;
    }

    num_entries = 0;
    for (i = 0; i < 32768; i++) {
        if (hist[i] > 0) {
            uint8_t r5 = (uint8_t)((i >> 10) & 31);
            uint8_t g5 = (uint8_t)((i >> 5) & 31);
            uint8_t b5 = (uint8_t)(i & 31);
            entries[num_entries].r = (uint8_t)((r5 << 3) | (r5 >> 2));
            entries[num_entries].g = (uint8_t)((g5 << 3) | (g5 >> 2));
            entries[num_entries].b = (uint8_t)((b5 << 3) | (b5 >> 2));
            entries[num_entries].count = hist[i];
            num_entries++;
        }
    }

    if (num_entries == 0) {
        pt->num_colors = 1;
        pt->palette[0][0] = pt->palette[0][1] = pt->palette[0][2] = 0;
        memset(pt->idx_map, 0, (size_t)pt->w * (size_t)pt->h);
        memset(pt->quant_bgr, 0, (size_t)pt->stride * (size_t)pt->h);
        free(hist);
        free(entries);
        free(lut);
        return;
    }

    /* 2. Median-cut split */
    boxes[0].start = 0;
    boxes[0].count = num_entries;
    box_update_bounds(&boxes[0], entries);

    while (num_boxes < target_colors) {
        int best_box = -1;
        uint64_t best_score = 0;

        for (i = 0; i < num_boxes; i++) {
            if (boxes[i].count <= 1)
                continue;
            int dr = boxes[i].rmax - boxes[i].rmin;
            int dg = boxes[i].gmax - boxes[i].gmin;
            int db = boxes[i].bmax - boxes[i].bmin;
            int max_d = dr;
            if (dg > max_d) max_d = dg;
            if (db > max_d) max_d = db;
            uint64_t score = (uint64_t)(max_d + 1) * boxes[i].pop;
            if (score > best_score) {
                best_score = score;
                best_box = i;
            }
        }
        if (best_box < 0)
            break;

        {
            ColorBox *bx = &boxes[best_box];
            int dr = bx->rmax - bx->rmin;
            int dg = bx->gmax - bx->gmin;
            int db = bx->bmax - bx->bmin;
            uint64_t half = bx->pop / 2;
            uint64_t acc = 0;
            int split = 1;

            if (dg >= dr && dg >= db) g_sort_axis = 1;
            else if (dr >= dg && dr >= db) g_sort_axis = 2;
            else g_sort_axis = 0;

            qsort(entries + bx->start, (size_t)bx->count, sizeof(HistEntry), cmp_hist_entry);

            for (i = 0; i < bx->count - 1; i++) {
                acc += entries[bx->start + i].count;
                if (acc >= half) {
                    split = i + 1;
                    break;
                }
            }
            if (split < 1) split = 1;
            if (split >= bx->count) split = bx->count - 1;

            boxes[num_boxes].start = bx->start + split;
            boxes[num_boxes].count = bx->count - split;
            bx->count = split;
            box_update_bounds(bx, entries);
            box_update_bounds(&boxes[num_boxes], entries);
            num_boxes++;
        }
    }

    /* 3. Compute palette centroids */
    pt->num_colors = num_boxes;
    for (i = 0; i < num_boxes; i++) {
        uint64_t sr = 0, sg = 0, sb = 0, sp = 0;
        int k;
        for (k = 0; k < boxes[i].count; k++) {
            const HistEntry *e = &entries[boxes[i].start + k];
            sb += (uint64_t)e->b * e->count;
            sg += (uint64_t)e->g * e->count;
            sr += (uint64_t)e->r * e->count;
            sp += e->count;
        }
        if (sp > 0) {
            pt->palette[i][0] = (uint8_t)((sb + sp / 2) / sp);
            pt->palette[i][1] = (uint8_t)((sg + sp / 2) / sp);
            pt->palette[i][2] = (uint8_t)((sr + sp / 2) / sp);
        } else {
            pt->palette[i][0] = pt->palette[i][1] = pt->palette[i][2] = 0;
        }
    }

    /* 4. Map 5-5-5 LUT -> nearest palette color */
    for (i = 0; i < 32768; i++) {
        if (hist[i] == 0) {
            lut[i] = 0;
            continue;
        }
        int r = (int)(((i >> 10) & 31) << 3);
        int g = (int)(((i >> 5) & 31) << 3);
        int b = (int)((i & 31) << 3);
        int best = 0;
        int best_dist = 0x7FFFFFFF;
        int p;
        for (p = 0; p < pt->num_colors; p++) {
            int db = b - (int)pt->palette[p][0];
            int dg = g - (int)pt->palette[p][1];
            int dr = r - (int)pt->palette[p][2];
            int d = dr * dr * 3 + dg * dg * 6 + db * db * 2;
            if (d < best_dist) {
                best_dist = d;
                best = p;
            }
        }
        lut[i] = (uint8_t)best;
    }

    /* 5. Fill idx_map and quant_bgr */
    for (y = 0; y < pt->h; y++) {
        const uint8_t *srow = pt->orig_bgr + (size_t)y * (size_t)pt->stride;
        uint8_t *qrow = pt->quant_bgr + (size_t)y * (size_t)pt->stride;
        uint8_t *irow = pt->idx_map + (size_t)y * (size_t)pt->w;
        for (x = 0; x < pt->w; x++) {
            uint32_t b5 = srow[x * 3 + 0] >> 3;
            uint32_t g5 = srow[x * 3 + 1] >> 3;
            uint32_t r5 = srow[x * 3 + 2] >> 3;
            uint8_t idx = lut[(r5 << 10) | (g5 << 5) | b5];
            irow[x] = idx;
            qrow[x * 3 + 0] = pt->palette[idx][0];
            qrow[x * 3 + 1] = pt->palette[idx][1];
            qrow[x * 3 + 2] = pt->palette[idx][2];
        }
        if (pt->w * 3 < pt->stride)
            memset(qrow + pt->w * 3, 0, (size_t)(pt->stride - pt->w * 3));
    }

    free(hist);
    free(entries);
    free(lut);
}

/* -------------------------------------------------------------------------
 * Yanagisawa PIC Chain (Lightning) Renderer
 * ------------------------------------------------------------------------- */

static inline void put_pixel_idx(PicThunder *pt, int x, int y, uint8_t idx)
{
    uint8_t *p = pt->canvas_bgr + (size_t)y * (size_t)pt->stride + (size_t)x * 3u;
    p[0] = pt->palette[idx][0];
    p[1] = pt->palette[idx][1];
    p[2] = pt->palette[idx][2];
}

/* Returns 1 if (x, y) is an unchained color-change point matching color `c` */
static inline int is_chain_target(const PicThunder *pt, int x, int y, uint8_t c)
{
    size_t pos;
    if (x < 0 || x >= pt->w || y < 0 || y >= pt->h)
        return 0;
    pos = (size_t)y * (size_t)pt->w + (size_t)x;
    if (pt->chain_mark[pos])
        return 0;
    if (pt->idx_map[pos] != c)
        return 0;
    /* Must be a horizontal color-change point (left neighbor has a different color) */
    if (x > 0 && pt->idx_map[pos - 1] == c)
        return 0;
    return 1;
}

/* Follows one chain step downward in classic PIC order: 0, -1, +1, -2, +2 */
static int advance_chain_step(PicThunder *pt)
{
    static const int dx_order[5] = { 0, -1, 1, -2, 2 };
    int ny = pt->chain_y + 1;
    int ymax = (pt->view_y1 > 0 && pt->view_y1 <= pt->h) ? pt->view_y1 : pt->h;
    int k;

    if (ny >= ymax)
        return 0;

    for (k = 0; k < 5; k++) {
        int nx = pt->chain_x + dx_order[k];
        if (is_chain_target(pt, nx, ny, pt->chain_color)) {
            pt->chain_x = nx;
            pt->chain_y = ny;
            pt->chain_mark[(size_t)ny * (size_t)pt->w + (size_t)nx] = 1;
            put_pixel_idx(pt, nx, ny, pt->chain_color);
            return 1;
        }
    }
    return 0;
}

int pic_thunder_init(PicThunder *pt, const LoadedImage *src, int num_colors)
{
    size_t img_bytes, px_count;

    memset(pt, 0, sizeof(*pt));
    if (!src || !src->bgr || src->w <= 0 || src->h <= 0)
        return 0;

    pt->w = src->w;
    pt->h = src->h;
    pt->stride = src->stride;
    img_bytes = (size_t)pt->stride * (size_t)pt->h;
    px_count = (size_t)pt->w * (size_t)pt->h;

    pt->orig_bgr   = (uint8_t *)malloc(img_bytes);
    pt->quant_bgr  = (uint8_t *)malloc(img_bytes);
    pt->canvas_bgr = (uint8_t *)malloc(img_bytes);
    pt->idx_map    = (uint8_t *)malloc(px_count);
    pt->chain_mark = (uint8_t *)malloc(px_count);
    if (!pt->orig_bgr || !pt->quant_bgr || !pt->canvas_bgr ||
        !pt->idx_map || !pt->chain_mark) {
        pic_thunder_free(pt);
        return 0;
    }

    memcpy(pt->orig_bgr, src->bgr, img_bytes);
    build_quantized_image(pt, num_colors);
    pic_thunder_reset(pt);
    return 1;
}

void pic_thunder_free(PicThunder *pt)
{
    if (!pt) return;
    free(pt->orig_bgr);
    free(pt->quant_bgr);
    free(pt->canvas_bgr);
    free(pt->idx_map);
    free(pt->chain_mark);
    memset(pt, 0, sizeof(*pt));
}

void pic_thunder_reset(PicThunder *pt)
{
    if (!pt || !pt->canvas_bgr) return;
    memset(pt->canvas_bgr, 0, (size_t)pt->stride * (size_t)pt->h);
    memset(pt->chain_mark, 0, (size_t)pt->w * (size_t)pt->h);
    pt->view_y0 = 0;
    pt->view_y1 = pt->h;
    pt->scan_x = 0;
    pt->scan_y = 0;
    pt->cur_idx = 0;
    pt->in_chain = 0;
    pt->phase = PIC_PHASE_DRAWING;
    pt->hold_rem_ms = 160.0;   /* ~160ms pause before fade */
    pt->fade_elapsed_ms = 0.0;
    pt->fade_total_ms = 380.0; /* ~380ms smooth crossfade to full color */
    pt->paused = 0;
}

void pic_thunder_set_view_range(PicThunder *pt, int y0, int y1)
{
    if (!pt || !pt->canvas_bgr || pt->h <= 0) return;
    if (y0 < 0) y0 = 0;
    if (y1 > pt->h) y1 = pt->h;
    if (y1 <= y0) {
        y0 = 0;
        y1 = pt->h;
    }
    pt->view_y0 = y0;
    pt->view_y1 = y1;
    pt->scan_x = 0;
    pt->scan_y = y0;
    pt->in_chain = 0;
    /* Pre-fill offscreen rows with quantized image so panning during effect won't show black */
    if (y0 > 0) {
        memcpy(pt->canvas_bgr, pt->quant_bgr, (size_t)y0 * (size_t)pt->stride);
    }
    if (y1 < pt->h) {
        memcpy(pt->canvas_bgr + (size_t)y1 * (size_t)pt->stride,
               pt->quant_bgr + (size_t)y1 * (size_t)pt->stride,
               (size_t)(pt->h - y1) * (size_t)pt->stride);
    }
}

void pic_thunder_finish_now(PicThunder *pt)
{
    if (!pt || !pt->canvas_bgr || !pt->orig_bgr) return;
    memcpy(pt->canvas_bgr, pt->orig_bgr, (size_t)pt->stride * (size_t)pt->h);
    pt->scan_x = 0;
    pt->scan_y = pt->h;
    pt->in_chain = 0;
    pt->phase = PIC_PHASE_DONE;
    pt->paused = 0;
}

int pic_thunder_tick(PicThunder *pt, int speed_level, double dt_ms)
{
    if (!pt || !pt->canvas_bgr || pt->paused)
        return 0;

    if (pt->phase == PIC_PHASE_DONE)
        return 0;

    if (dt_ms < 4.0) dt_ms = 4.0;
    if (dt_ms > 200.0) dt_ms = 200.0;

    if (pt->phase == PIC_PHASE_HOLD) {
        pt->hold_rem_ms -= dt_ms;
        if (pt->hold_rem_ms <= 0.0)
            pt->phase = PIC_PHASE_FADE;
        return 0;
    }

    if (pt->phase == PIC_PHASE_FADE) {
        int y, x;
        uint32_t alpha, inv;
        pt->fade_elapsed_ms += dt_ms;
        if (pt->fade_elapsed_ms >= pt->fade_total_ms) {
            memcpy(pt->canvas_bgr, pt->orig_bgr, (size_t)pt->stride * (size_t)pt->h);
            pt->phase = PIC_PHASE_DONE;
            return 1;
        }
        alpha = (uint32_t)((pt->fade_elapsed_ms * 256.0) / pt->fade_total_ms);
        if (alpha > 256u) alpha = 256u;
        inv = 256u - alpha;
        for (y = 0; y < pt->h; y++) {
            const uint8_t *qrow = pt->quant_bgr + (size_t)y * (size_t)pt->stride;
            const uint8_t *orow = pt->orig_bgr  + (size_t)y * (size_t)pt->stride;
            uint8_t *crow       = pt->canvas_bgr + (size_t)y * (size_t)pt->stride;
            int row_bytes = pt->w * 3;
            for (x = 0; x < row_bytes; x++) {
                crow[x] = (uint8_t)((qrow[x] * inv + orow[x] * alpha) >> 8);
            }
        }
        return 1;
    }

    /* PIC_PHASE_DRAWING: scale pixel budget by visible height, dt_ms, and speed_level (1..5) */
    {
        static const double mult[5] = { 0.35, 0.65, 1.0, 2.0, 4.0 };
        int sidx = speed_level - 1;
        int y0 = (pt->view_y0 >= 0 && pt->view_y0 < pt->h) ? pt->view_y0 : 0;
        int y1 = (pt->view_y1 > y0 && pt->view_y1 <= pt->h) ? pt->view_y1 : pt->h;
        double vis_px = (double)pt->w * (double)(y1 - y0);
        int budget;
        int cost = 0;

        if (sidx < 0) sidx = 0;
        if (sidx > 4) sidx = 4;

        /* Target ~1.8s at speed 3 regardless of resolution, zoom, or frame time */
        budget = (int)((vis_px * 2.5 * (dt_ms / 1800.0)) * mult[sidx]);
        if (budget < 400)
            budget = 400;

        while (cost < budget && (pt->scan_y < y1 || pt->in_chain)) {
            if (pt->in_chain) {
                if (advance_chain_step(pt)) {
                    cost += 6;
                } else {
                    pt->in_chain = 0;
                }
                continue;
            }

            {
                int x = pt->scan_x;
                int y = pt->scan_y;
                size_t pos = (size_t)y * (size_t)pt->w + (size_t)x;
                uint8_t c = pt->idx_map[pos];

                if (pt->chain_mark[pos]) {
                    pt->cur_idx = c;
                    cost += 1;
                } else if (x == 0 || c != pt->cur_idx) {
                    pt->cur_idx = c;
                    put_pixel_idx(pt, x, y, c);
                    pt->chain_mark[pos] = 1;
                    pt->in_chain = 1;
                    pt->chain_x = x;
                    pt->chain_y = y;
                    pt->chain_color = c;
                    cost += 4;
                } else {
                    put_pixel_idx(pt, x, y, pt->cur_idx);
                    cost += 1;
                }

                pt->scan_x++;
                if (pt->scan_x >= pt->w) {
                    pt->scan_x = 0;
                    pt->scan_y++;
                }
            }
        }

        if (pt->scan_y >= y1 && !pt->in_chain) {
            pt->phase = PIC_PHASE_HOLD;
        }
        return 1;
    }
}
