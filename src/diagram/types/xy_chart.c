#include "../diagram.h"

/* =========================================================================
 * Mermaid XY Chart Compiler (xychart-beta / xychart) — Pure C, Zero-CRT
 * Supports:
 *  - title "..."
 *  - x-axis [cat1, cat2, ...] or x-axis "Label"
 *  - y-axis "Label" min --> max
 *  - bar [v1, v2, ...] & line [v1, v2, ...] (multiple series supported!)
 * ========================================================================= */

#define XY_MAX_PTS    32
#define XY_MAX_SERIES 6

typedef struct XySeries {
    int is_line;
    int vals100[XY_MAX_PTS];
    int count;
} XySeries;

typedef struct XyCtx {
    WCHAR    title[128];
    WCHAR    y_label[64];
    WCHAR    x_cats[XY_MAX_PTS][32];
    int      x_cat_count;
    int      has_y_range;
    int      y_min100;
    int      y_max100;
    XySeries series[XY_MAX_SERIES];
    int      series_count;
} XyCtx;

static void xy_trim(const WCHAR* s, size_t len, const WCHAR** os, size_t* ol) {
    while (len > 0 && (*s == L' ' || *s == L'\t')) { s++; len--; }
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t')) len--;
    if (len >= 2 && s[0] == L'"' && s[len - 1] == L'"') { s++; len -= 2; }
    *os = s; *ol = len;
}

static int xy_parse_num_list(const WCHAR* s, const WCHAR* end, int out_vals[XY_MAX_PTS]) {
    int count = 0;
    const WCHAR* p = s;
    while (p < end && *p != L'[') p++;
    if (p < end && *p == L'[') p++;
    while (p < end && *p != L']' && count < XY_MAX_PTS) {
        const WCHAR* tok;
        char na[32];
        size_t nl = 0;
        int v = 0;
        while (p < end && (*p == L' ' || *p == L'\t' || *p == L',')) p++;
        tok = p;
        while (p < end && *p != L',' && *p != L']' && *p != L' ') {
            if (*p < 128 && nl < 31) na[nl++] = (char)*p;
            p++;
        }
        na[nl] = 0;
        if (nl > 0 && xp_parse_fixed100(na, nl, &v, NULL)) {
            out_vals[count++] = v;
        }
        (void)tok;
    }
    return count;
}

void diagram_build_xy(DiagScene* sc, const WCHAR* src, size_t len,
                      const DiagTheme* dth, const DiagMeasurer* meas) {
    XyCtx* ctx = (XyCtx*)xp_calloc(1, sizeof(XyCtx));
    const WCHAR* p = src;
    const WCHAR* end = src + len;
    int i, j, max_n = 0;
    int y_min = 0, y_max = 10000;
    int pad_l = 66, pad_r = 28, pad_t = 48, pad_b = 46;
    int plot_w, plot_h;
    int bar_series_cnt = 0;

    if (!ctx) return;

    while (p < end) {
        const WCHAR* ls = p;
        const WCHAR* le;
        while (p < end && *p != L'\n') p++;
        le = p;
        if (p < end && *p == L'\n') p++;
        while (le > ls && (le[-1] == L'\r' || le[-1] == L' ' || le[-1] == L'\t')) le--;
        while (ls < le && (*ls == L' ' || *ls == L'\t')) ls++;
        if (ls >= le) continue;
        if (ls + 1 < le && ls[0] == L'%' && ls[1] == L'%') continue;
        if (le - ls >= 7 && xp_wcsnicmp(ls, L"xychart", 7) == 0) continue;

        if (le - ls > 6 && xp_wcsnicmp(ls, L"title ", 6) == 0) {
            const WCHAR* ts; size_t tl;
            xy_trim(ls + 6, (size_t)(le - (ls + 6)), &ts, &tl);
            if (tl > 0) {
                size_t c = tl < 127 ? tl : 127;
                memcpy(ctx->title, ts, c * sizeof(WCHAR));
                ctx->title[c] = 0;
            }
            continue;
        }

        if (le - ls > 7 && xp_wcsnicmp(ls, L"x-axis ", 7) == 0) {
            const WCHAR* q = ls + 7;
            while (q < le && *q != L'[') q++;
            if (q < le && *q == L'[') {
                q++;
                while (q < le && *q != L']' && ctx->x_cat_count < XY_MAX_PTS) {
                    const WCHAR* cm = q;
                    const WCHAR* ts; size_t tl;
                    while (cm < le && *cm != L',' && *cm != L']') cm++;
                    xy_trim(q, (size_t)(cm - q), &ts, &tl);
                    if (tl > 0) {
                        size_t c = tl < 31 ? tl : 31;
                        memcpy(ctx->x_cats[ctx->x_cat_count], ts, c * sizeof(WCHAR));
                        ctx->x_cats[ctx->x_cat_count][c] = 0;
                        ctx->x_cat_count++;
                    }
                    q = (cm < le && *cm == L',') ? (cm + 1) : cm;
                }
            }
            continue;
        }

        if (le - ls > 7 && xp_wcsnicmp(ls, L"y-axis ", 7) == 0) {
            const WCHAR* q = ls + 7;
            const WCHAR* arr;
            while (q < le && (*q == L' ' || *q == L'\t')) q++;
            if (q < le && *q == L'"') {
                const WCHAR* eq = q + 1;
                while (eq < le && *eq != L'"') eq++;
                {
                    size_t c = (size_t)(eq - (q + 1));
                    if (c > 63) c = 63;
                    memcpy(ctx->y_label, q + 1, c * sizeof(WCHAR));
                    ctx->y_label[c] = 0;
                }
                q = (eq < le) ? (eq + 1) : le;
            }
            arr = q;
            while (arr + 2 < le && !(arr[0] == L'-' && arr[1] == L'-' && arr[2] == L'>')) arr++;
            if (arr + 2 < le) {
                char a1[32], a2[32];
                size_t l1 = 0, l2 = 0;
                const WCHAR* s1 = q;
                const WCHAR* s2 = arr + 3;
                int v1 = 0, v2 = 0;
                while (s1 < arr && l1 < 31) { if (*s1 < 128) a1[l1++] = (char)*s1; s1++; }
                while (s2 < le  && l2 < 31) { if (*s2 < 128) a2[l2++] = (char)*s2; s2++; }
                a1[l1] = 0; a2[l2] = 0;
                if (xp_parse_fixed100(a1, l1, &v1, NULL) && xp_parse_fixed100(a2, l2, &v2, NULL) && v2 > v1) {
                    ctx->has_y_range = 1;
                    ctx->y_min100 = v1;
                    ctx->y_max100 = v2;
                }
            }
            continue;
        }

        if ((le - ls > 4 && xp_wcsnicmp(ls, L"bar ", 4) == 0) ||
            (le - ls > 5 && xp_wcsnicmp(ls, L"line ", 5) == 0)) {
            if (ctx->series_count < XY_MAX_SERIES) {
                XySeries* sr = &ctx->series[ctx->series_count];
                sr->is_line = (ls[0] == L'l' || ls[0] == L'L') ? 1 : 0;
                sr->count = xy_parse_num_list(ls, le, sr->vals100);
                if (sr->count > 0) {
                    if (!sr->is_line) bar_series_cnt++;
                    ctx->series_count++;
                }
            }
            continue;
        }
    }

    for (i = 0; i < ctx->series_count; i++) {
        if (ctx->series[i].count > max_n) max_n = ctx->series[i].count;
    }
    if (ctx->x_cat_count > max_n) max_n = ctx->x_cat_count;

    if (ctx->series_count == 0 || max_n == 0) {
        diag_set_error(sc, 1, 1, L"No data series found in xychart.");
        xp_free(ctx);
        return;
    }

    /* Auto-compute Y range if omitted */
    if (ctx->has_y_range) {
        y_min = ctx->y_min100;
        y_max = ctx->y_max100;
    } else {
        int hi = -0x3FFFFFFF, lo = 0;
        for (i = 0; i < ctx->series_count; i++) {
            for (j = 0; j < ctx->series[i].count; j++) {
                if (ctx->series[i].vals100[j] > hi) hi = ctx->series[i].vals100[j];
                if (ctx->series[i].vals100[j] < lo) lo = ctx->series[i].vals100[j];
            }
        }
        if (hi <= lo) hi = lo + 1000;
        y_min = lo;
        y_max = hi + (hi - lo) / 8;
    }
    if (y_max <= y_min) y_max = y_min + 100;

    plot_w = max_n * 54;
    if (plot_w < 340) plot_w = 340;
    if (plot_w > 640) plot_w = 640;
    plot_h = 220;
    pad_t  = ctx->title[0] ? 48 : 24;

    sc->width  = pad_l + plot_w + pad_r;
    sc->height = pad_t + plot_h + pad_b;
    (void)meas;

    if (ctx->title[0]) {
        diag_cmd_text(sc, 16, 8, sc->width - 32, 26, ctx->title, xp_wcslen(ctx->title),
                      dth->text, 15, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
    }

    /* Horizontal grid lines + Y ticks */
    for (i = 0; i <= 4; i++) {
        int vy = y_min + MulDiv(y_max - y_min, i, 4);
        int py = pad_t + plot_h - MulDiv(plot_h, i, 4);
        WCHAR lb[24];
        xp_int_to_wstr(vy / 100, lb, 24);
        diag_cmd_line(sc, pad_l, py, pad_l + plot_w, py, dth->border, 1, i == 0 ? DDASH_SOLID : DDASH_DOTTED);
        diag_cmd_text(sc, 6, py - 9, pad_l - 12, 18, lb, xp_wcslen(lb),
                      dth->text_muted, 11, 0, 0, DALIGN_RIGHT, DVALIGN_MIDDLE);
    }
    /* Y axis line */
    diag_cmd_line(sc, pad_l, pad_t, pad_l, pad_t + plot_h, dth->edge_col, 2, DDASH_SOLID);
    diag_cmd_line(sc, pad_l, pad_t + plot_h, pad_l + plot_w, pad_t + plot_h, dth->edge_col, 2, DDASH_SOLID);

    if (ctx->y_label[0]) {
        diag_cmd_text(sc, 8, pad_t - 18, 160, 16, ctx->y_label, xp_wcslen(ctx->y_label),
                      dth->text_muted, 11, 1, 0, DALIGN_LEFT, DVALIGN_MIDDLE);
    }

    /* X axis category labels */
    {
        int slot_w = plot_w / max_n;
        for (i = 0; i < max_n; i++) {
            int cx = pad_l + i * slot_w + slot_w / 2;
            WCHAR num[16];
            const WCHAR* lbl;
            if (i < ctx->x_cat_count) lbl = ctx->x_cats[i];
            else { xp_int_to_wstr(i + 1, num, 16); lbl = num; }
            diag_cmd_text(sc, cx - slot_w / 2, pad_t + plot_h + 6, slot_w, 22,
                          lbl, xp_wcslen(lbl), dth->text_muted, 11, 0, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
        }

        /* 1. Draw bar series first */
        {
            int bar_idx = 0;
            for (i = 0; i < ctx->series_count; i++) {
                const XySeries* sr = &ctx->series[i];
                int group_w, bw;
                COLORREF col = dth->palette[i % 8];
                if (sr->is_line) continue;
                group_w = slot_w * 68 / 100;
                bw = bar_series_cnt > 0 ? (group_w / bar_series_cnt) : group_w;
                if (bw < 6) bw = 6;
                for (j = 0; j < sr->count; j++) {
                    int val = sr->vals100[j];
                    int bh = MulDiv(val - y_min, plot_h, y_max - y_min);
                    int bx = pad_l + j * slot_w + (slot_w - group_w) / 2 + bar_idx * bw;
                    int by;
                    if (bh < 2) bh = 2;
                    if (bh > plot_h) bh = plot_h;
                    by = pad_t + plot_h - bh;
                    diag_cmd_round_rect(sc, bx + 1, by, bw - 2 > 4 ? bw - 2 : 4, bh, 3,
                                        1, col, 0, 0, 0, DDASH_SOLID);
                }
                bar_idx++;
            }
        }

        /* 2. Draw line series on top */
        for (i = 0; i < ctx->series_count; i++) {
            const XySeries* sr = &ctx->series[i];
            DiagPoint pts[XY_MAX_PTS];
            COLORREF col = dth->palette[(i + 2) % 8];
            if (!sr->is_line) continue;
            for (j = 0; j < sr->count; j++) {
                int bh = MulDiv(sr->vals100[j] - y_min, plot_h, y_max - y_min);
                if (bh < 0) bh = 0;
                if (bh > plot_h) bh = plot_h;
                pts[j].x = pad_l + j * slot_w + slot_w / 2;
                pts[j].y = pad_t + plot_h - bh;
            }
            if (sr->count >= 2) {
                diag_cmd_polyline(sc, pts, (uint32_t)sr->count, col, 3, DDASH_SOLID);
            }
            for (j = 0; j < sr->count; j++) {
                diag_cmd_ellipse(sc, pts[j].x - 4, pts[j].y - 4, 8, 8, 1, dth->bg, 1, col, 2, DDASH_SOLID);
            }
        }
    }

    xp_free(ctx);
}
