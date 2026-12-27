#include "../diagram.h"

/* =========================================================================
 * Mermaid Timeline Diagram Compiler (timeline) — Pure C, Zero-CRT
 * ========================================================================= */

#define TL_MAX_PERIODS 24
#define TL_MAX_EVENTS  8

typedef struct TlPeriod {
    WCHAR period[64];
    WCHAR events[TL_MAX_EVENTS][96];
    int   ev_count;
    int   sec_idx;
} TlPeriod;

typedef struct TlCtx {
    WCHAR    title[128];
    TlPeriod periods[TL_MAX_PERIODS];
    int      period_count;
} TlCtx;

static void tl_trim(const WCHAR* s, size_t len, const WCHAR** os, size_t* ol) {
    while (len > 0 && (*s == L' ' || *s == L'\t')) { s++; len--; }
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t')) len--;
    *os = s; *ol = len;
}

void diagram_build_timeline(DiagScene* sc, const WCHAR* src, size_t len,
                            const DiagTheme* dth, const DiagMeasurer* meas) {
    TlCtx* ctx = (TlCtx*)xp_calloc(1, sizeof(TlCtx));
    const WCHAR* p = src;
    const WCHAR* end = src + len;
    int cur_sec = 0;
    int i, j;
    int col_w = 136, gap_x = 18, title_h, spine_y, max_ev = 1;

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

        if (le - ls >= 8 && xp_wcsnicmp(ls, L"timeline", 8) == 0 && (le - ls == 8 || ls[8] == L' ')) continue;

        if (le - ls > 6 && xp_wcsnicmp(ls, L"title ", 6) == 0) {
            const WCHAR* ts; size_t tl;
            tl_trim(ls + 6, (size_t)(le - (ls + 6)), &ts, &tl);
            if (tl > 0) {
                size_t c = tl < 127 ? tl : 127;
                memcpy(ctx->title, ts, c * sizeof(WCHAR));
                ctx->title[c] = 0;
            }
            continue;
        }

        if (le - ls > 8 && xp_wcsnicmp(ls, L"section ", 8) == 0) {
            cur_sec++;
            continue;
        }

        /* Continuation event: `: Event text` */
        if (ls[0] == L':') {
            if (ctx->period_count > 0) {
                TlPeriod* tp = &ctx->periods[ctx->period_count - 1];
                const WCHAR* q = ls + 1;
                while (q < le && tp->ev_count < TL_MAX_EVENTS) {
                    const WCHAR* nx = q;
                    const WCHAR* ts; size_t tl;
                    while (nx < le && *nx != L':') nx++;
                    tl_trim(q, (size_t)(nx - q), &ts, &tl);
                    if (tl > 0) {
                        size_t c = tl < 95 ? tl : 95;
                        memcpy(tp->events[tp->ev_count], ts, c * sizeof(WCHAR));
                        tp->events[tp->ev_count][c] = 0;
                        tp->ev_count++;
                    }
                    q = (nx < le) ? (nx + 1) : le;
                }
            }
            continue;
        }

        /* Period : Event1 : Event2 */
        if (ctx->period_count < TL_MAX_PERIODS) {
            TlPeriod* tp = &ctx->periods[ctx->period_count++];
            const WCHAR* col = ls;
            const WCHAR* ts; size_t tl;
            memset(tp, 0, sizeof(*tp));
            tp->sec_idx = cur_sec;
            while (col < le && *col != L':') col++;
            tl_trim(ls, (size_t)(col - ls), &ts, &tl);
            if (tl > 0) {
                size_t c = tl < 63 ? tl : 63;
                memcpy(tp->period, ts, c * sizeof(WCHAR));
                tp->period[c] = 0;
            }
            if (col < le) {
                const WCHAR* q = col + 1;
                while (q < le && tp->ev_count < TL_MAX_EVENTS) {
                    const WCHAR* nx = q;
                    while (nx < le && *nx != L':') nx++;
                    tl_trim(q, (size_t)(nx - q), &ts, &tl);
                    if (tl > 0) {
                        size_t c = tl < 95 ? tl : 95;
                        memcpy(tp->events[tp->ev_count], ts, c * sizeof(WCHAR));
                        tp->events[tp->ev_count][c] = 0;
                        tp->ev_count++;
                    }
                    q = (nx < le) ? (nx + 1) : le;
                }
            }
        }
    }

    if (ctx->period_count == 0) {
        diag_set_error(sc, 1, 1, L"No periods found in timeline.");
        xp_free(ctx);
        return;
    }

    for (i = 0; i < ctx->period_count; i++) {
        if (ctx->periods[i].ev_count > max_ev) max_ev = ctx->periods[i].ev_count;
    }

    title_h = ctx->title[0] ? 38 : 16;
    spine_y = title_h + 26;
    sc->width  = 28 + ctx->period_count * col_w + (ctx->period_count - 1) * gap_x + 28;
    sc->height = spine_y + 42 + max_ev * 56 + 18;

    if (ctx->title[0]) {
        diag_cmd_text(sc, 16, 8, sc->width - 32, 26, ctx->title, xp_wcslen(ctx->title),
                      dth->text, 15, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
    }

    /* Horizontal timeline spine + end arrow */
    {
        int x_start = 20;
        int x_end   = sc->width - 20;
        diag_cmd_line(sc, x_start, spine_y, x_end, spine_y, dth->edge_col, 3, DDASH_SOLID);
        diag_emit_arrowhead(sc, x_start, spine_y, x_end, spine_y, dth->edge_col, 10, 1);
    }

    for (i = 0; i < ctx->period_count; i++) {
        const TlPeriod* tp = &ctx->periods[i];
        int x = 28 + i * (col_w + gap_x);
        int cx = x + col_w / 2;
        COLORREF accent = dth->palette[(tp->sec_idx + i) % 8];

        /* Period pill right on spine */
        diag_cmd_round_rect(sc, x + 12, spine_y - 16, col_w - 24, 32, 16,
                            1, accent, 1, dth->bg, 2, DDASH_SOLID);
        diag_cmd_text(sc, x + 16, spine_y - 14, col_w - 32, 28,
                      tp->period, xp_wcslen(tp->period), RGB(255, 255, 255), 12, 1, 0,
                      DALIGN_CENTER, DVALIGN_MIDDLE);

        if (tp->ev_count > 0) {
            int stem_bot = spine_y + 30 + (tp->ev_count - 1) * 56 + 22;
            diag_cmd_line(sc, cx, spine_y + 16, cx, stem_bot, dth->border, 2, DDASH_DASHED);
        }

        for (j = 0; j < tp->ev_count; j++) {
            int ey = spine_y + 30 + j * 56;
            diag_cmd_round_rect(sc, x, ey, col_w, 46, 6, 1, dth->node_fill, 1, accent, 1, DDASH_SOLID);
            diag_emit_wrapped_text(sc, meas, tp->events[j], xp_wcslen(tp->events[j]),
                                   x + 8, ey + 4, col_w - 16, 38,
                                   dth->node_text, 11, 0, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
        }
    }

    xp_free(ctx);
}
