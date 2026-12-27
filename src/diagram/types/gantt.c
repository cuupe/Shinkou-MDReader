#include "../diagram.h"

/* =========================================================================
 * Mermaid Gantt Chart Compiler (gantt) — Pure C, Zero-CRT
 * Supports:
 *  - title, dateFormat, section
 *  - Tasks with status tags (done, active, crit, milestone)
 *  - Explicit YYYY-MM-DD start dates, `after taskId`, and durations (3d/2w/24h)
 *  - Clean calendar grid, section bands, status color bars, milestone diamonds
 * ========================================================================= */

#define GT_MAX_TASKS 80
#define GT_MAX_SECS  16

typedef struct GtTask {
    WCHAR name[96];
    WCHAR id[40];
    int   sec_idx;
    int   is_done;
    int   is_active;
    int   is_crit;
    int   is_milestone;
    int   start_day;
    int   dur_days;
} GtTask;

typedef struct GtCtx {
    WCHAR  title[128];
    WCHAR  sections[GT_MAX_SECS][80];
    int    sec_count;
    GtTask tasks[GT_MAX_TASKS];
    int    task_count;
} GtCtx;

static void gt_trim(const WCHAR* s, size_t len, const WCHAR** os, size_t* ol) {
    while (len > 0 && (*s == L' ' || *s == L'\t')) { s++; len--; }
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t')) len--;
    *os = s; *ol = len;
}

/* Pure integer days-from-civil (Howard Hinnant algorithm, 0 = 1970-01-01) */
static int civil_to_days(int y, int m, int d) {
    int era, yoe, doy, doe;
    y -= (m <= 2) ? 1 : 0;
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = y - era * 400;
    doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static void days_to_civil(int z, int* out_y, int* out_m, int* out_d) {
    int era, doe, yoe, y, doy, mp, d, m;
    z += 719468;
    era = (z >= 0 ? z : z - 146096) / 146097;
    doe = z - era * 146097;
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y   = yoe + era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp  = (5 * doy + 2) / 153;
    d   = doy - (153 * mp + 2) / 5 + 1;
    m   = mp + (mp < 10 ? 3 : -9);
    y  += (m <= 2) ? 1 : 0;
    *out_y = y; *out_m = m; *out_d = d;
}

static int parse_ymd(const WCHAR* s, size_t len, int* out_day) {
    int y = 0, m = 0, d = 0, i;
    if (len < 10 || s[4] != L'-' || s[7] != L'-') return 0;
    for (i = 0; i < 4; i++) { if (s[i] < L'0' || s[i] > L'9') return 0; y = y * 10 + (s[i] - L'0'); }
    for (i = 5; i < 7; i++) { if (s[i] < L'0' || s[i] > L'9') return 0; m = m * 10 + (s[i] - L'0'); }
    for (i = 8; i < 10; i++) { if (s[i] < L'0' || s[i] > L'9') return 0; d = d * 10 + (s[i] - L'0'); }
    if (m < 1 || m > 12 || d < 1 || d > 31) return 0;
    *out_day = civil_to_days(y, m, d);
    return 1;
}

static int parse_duration_days(const WCHAR* s, size_t len, int* out_days) {
    size_t i = 0;
    int n = 0;
    if (len < 2) return 0;
    while (i < len && s[i] >= L'0' && s[i] <= L'9') { n = n * 10 + (s[i] - L'0'); i++; }
    if (i == 0 || i >= len) return 0;
    if (s[i] == L'd' || s[i] == L'D') { *out_days = n > 0 ? n : 1; return 1; }
    if (s[i] == L'w' || s[i] == L'W') { *out_days = n > 0 ? n * 7 : 7; return 1; }
    if (s[i] == L'h' || s[i] == L'H') { *out_days = (n + 23) / 24; if (*out_days < 1) *out_days = 1; return 1; }
    return 0;
}

void diagram_build_gantt(DiagScene* sc, const WCHAR* src, size_t len,
                         const DiagTheme* dth, const DiagMeasurer* meas) {
    GtCtx* ctx = (GtCtx*)xp_calloc(1, sizeof(GtCtx));
    const WCHAR* p = src;
    const WCHAR* end = src + len;
    int cur_sec = -1;
    int cursor_day = civil_to_days(2026, 1, 1);
    int min_day = 0x3FFFFFFF, max_day = -0x3FFFFFFF;
    int i, label_col_w = 160, chart_w = 500, title_h, hdr_h = 28, row_h = 28;
    int span_days;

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

        if (le - ls >= 5 && xp_wcsnicmp(ls, L"gantt", 5) == 0 && (le - ls == 5 || ls[5] == L' ')) continue;
        if (le - ls > 11 && xp_wcsnicmp(ls, L"dateFormat ", 11) == 0) continue;
        if (le - ls > 11 && xp_wcsnicmp(ls, L"axisFormat ", 11) == 0) continue;
        if (le - ls > 9 && xp_wcsnicmp(ls, L"excludes ", 9) == 0) continue;

        if (le - ls > 6 && xp_wcsnicmp(ls, L"title ", 6) == 0) {
            const WCHAR* ts; size_t tl;
            gt_trim(ls + 6, (size_t)(le - (ls + 6)), &ts, &tl);
            if (tl > 0) {
                size_t c = tl < 127 ? tl : 127;
                memcpy(ctx->title, ts, c * sizeof(WCHAR));
                ctx->title[c] = 0;
            }
            continue;
        }

        if (le - ls > 8 && xp_wcsnicmp(ls, L"section ", 8) == 0) {
            if (ctx->sec_count < GT_MAX_SECS) {
                const WCHAR* ts; size_t tl;
                gt_trim(ls + 8, (size_t)(le - (ls + 8)), &ts, &tl);
                cur_sec = ctx->sec_count++;
                if (tl > 0) {
                    size_t c = tl < 79 ? tl : 79;
                    memcpy(ctx->sections[cur_sec], ts, c * sizeof(WCHAR));
                    ctx->sections[cur_sec][c] = 0;
                }
            }
            continue;
        }

        /* Task line: Task Name : done, t1, 2026-01-01, 5d */
        {
            const WCHAR* col = ls;
            while (col < le && *col != L':') col++;
            if (col > ls && col < le && ctx->task_count < GT_MAX_TASKS) {
                GtTask* t = &ctx->tasks[ctx->task_count];
                const WCHAR* ns; size_t nl;
                const WCHAR* q = col + 1;
                int has_start = 0, has_dur = 0;
                memset(t, 0, sizeof(*t));
                gt_trim(ls, (size_t)(col - ls), &ns, &nl);
                if (nl == 0) continue;
                {
                    size_t c = nl < 95 ? nl : 95;
                    memcpy(t->name, ns, c * sizeof(WCHAR));
                    t->name[c] = 0;
                }
                t->sec_idx   = cur_sec;
                t->start_day = cursor_day;
                t->dur_days  = 3;

                while (q < le) {
                    const WCHAR* cm = q;
                    const WCHAR* ts; size_t tl;
                    int dv = 0;
                    while (cm < le && *cm != L',') cm++;
                    gt_trim(q, (size_t)(cm - q), &ts, &tl);
                    if (tl == 4 && xp_wcsnicmp(ts, L"done", 4) == 0) t->is_done = 1;
                    else if (tl == 6 && xp_wcsnicmp(ts, L"active", 6) == 0) t->is_active = 1;
                    else if (tl == 4 && xp_wcsnicmp(ts, L"crit", 4) == 0) t->is_crit = 1;
                    else if (tl == 9 && xp_wcsnicmp(ts, L"milestone", 9) == 0) { t->is_milestone = 1; t->dur_days = 1; }
                    else if (tl > 6 && xp_wcsnicmp(ts, L"after ", 6) == 0) {
                        const WCHAR* ref; size_t rl;
                        int k;
                        gt_trim(ts + 6, tl - 6, &ref, &rl);
                        for (k = 0; k < ctx->task_count; k++) {
                            if (xp_wcslen(ctx->tasks[k].id) == rl &&
                                xp_wcsnicmp(ctx->tasks[k].id, ref, rl) == 0) {
                                t->start_day = ctx->tasks[k].start_day + ctx->tasks[k].dur_days;
                                has_start = 1;
                                break;
                            }
                        }
                    } else if (parse_ymd(ts, tl, &dv)) {
                        if (!has_start) { t->start_day = dv; has_start = 1; }
                        else if (dv > t->start_day) { t->dur_days = dv - t->start_day; has_dur = 1; }
                    } else if (parse_duration_days(ts, tl, &dv)) {
                        t->dur_days = dv;
                        has_dur = 1;
                    } else if (tl > 0 && !t->id[0]) {
                        size_t c = tl < 39 ? tl : 39;
                        memcpy(t->id, ts, c * sizeof(WCHAR));
                        t->id[c] = 0;
                    }
                    q = (cm < le) ? (cm + 1) : le;
                }
                (void)has_dur;
                cursor_day = t->start_day + t->dur_days;
                if (t->start_day < min_day) min_day = t->start_day;
                if (t->start_day + t->dur_days > max_day) max_day = t->start_day + t->dur_days;
                ctx->task_count++;
            }
        }
    }

    if (ctx->task_count == 0) {
        diag_set_error(sc, 1, 1, L"No tasks found in gantt chart.");
        xp_free(ctx);
        return;
    }

    for (i = 0; i < ctx->task_count; i++) {
        int tw = 0, th = 0;
        diag_measure_text(meas, ctx->tasks[i].name, xp_wcslen(ctx->tasks[i].name), 12, 0, 0, &tw, &th);
        if (tw + 28 > label_col_w) label_col_w = tw + 28;
    }
    if (label_col_w > 240) label_col_w = 240;

    span_days = max_day - min_day;
    if (span_days < 1) span_days = 1;

    title_h = ctx->title[0] ? 36 : 14;
    sc->width  = 18 + label_col_w + chart_w + 36;
    sc->height = title_h + hdr_h + ctx->task_count * row_h + 24;

    if (ctx->title[0]) {
        diag_cmd_text(sc, 16, 8, sc->width - 32, 24, ctx->title, xp_wcslen(ctx->title),
                      dth->text, 15, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
    }

    /* Draw vertical date grid + axis header */
    {
        int gx0 = 18 + label_col_w;
        int gy0 = title_h + hdr_h;
        int gh  = ctx->task_count * row_h;
        int ticks = 5;
        int t;

        diag_cmd_rect(sc, 18, title_h, label_col_w + chart_w, hdr_h, 1, dth->cluster_fill, 1, dth->border, 1, DDASH_SOLID);
        diag_cmd_rect(sc, 18, gy0, label_col_w + chart_w, gh, 0, 0, 1, dth->border, 1, DDASH_SOLID);
        diag_cmd_line(sc, gx0, title_h, gx0, gy0 + gh, dth->border, 1, DDASH_SOLID);

        for (t = 0; t <= ticks; t++) {
            int day = min_day + MulDiv(span_days, t, ticks);
            int x   = gx0 + MulDiv(chart_w, t, ticks);
            int y, m, d;
            WCHAR dbuf[16], nb[8];
            days_to_civil(day, &y, &m, &d);
            xp_int_to_wstr(m, nb, 8);
            xp_wcscpy_s(dbuf, 16, m < 10 ? L"0" : L""); xp_wcscat_s(dbuf, 16, nb);
            xp_wcscat_s(dbuf, 16, L"-");
            xp_int_to_wstr(d, nb, 8);
            if (d < 10) xp_wcscat_s(dbuf, 16, L"0");
            xp_wcscat_s(dbuf, 16, nb);

            if (t > 0 && t < ticks) {
                diag_cmd_line(sc, x, gy0, x, gy0 + gh, dth->border, 1, DDASH_DOTTED);
            }
            {
                int lx = (t == 0) ? x + 2 : (t == ticks ? x - 52 : x - 26);
                diag_cmd_text(sc, lx, title_h + 4, 52, hdr_h - 8, dbuf, xp_wcslen(dbuf),
                              dth->text_muted, 11, 0, 0,
                              t == 0 ? DALIGN_LEFT : (t == ticks ? DALIGN_RIGHT : DALIGN_CENTER),
                              DVALIGN_MIDDLE);
            }
        }

        /* Draw task rows & bars */
        for (i = 0; i < ctx->task_count; i++) {
            const GtTask* tk = &ctx->tasks[i];
            int ry = gy0 + i * row_h;
            int bx = gx0 + MulDiv(tk->start_day - min_day, chart_w, span_days);
            int bw = MulDiv(tk->dur_days, chart_w, span_days);
            COLORREF bar_fill, bar_stroke;

            if (bw < 10) bw = 10;
            if (i % 2 == 1) {
                diag_cmd_rect(sc, 19, ry, label_col_w + chart_w - 2, row_h, 1, dth->cluster_fill, 0, 0, 0, DDASH_SOLID);
            }
            if (i > 0) {
                diag_cmd_line(sc, 18, ry, 18 + label_col_w + chart_w, ry, dth->border, 1, DDASH_SOLID);
            }

            diag_cmd_text(sc, 26, ry, label_col_w - 14, row_h, tk->name, xp_wcslen(tk->name),
                          dth->text, 12, tk->is_crit ? 1 : 0, 0, DALIGN_LEFT, DVALIGN_MIDDLE);

            if (tk->is_crit) {
                bar_fill = dth->palette[6]; bar_stroke = dth->palette[6];
            } else if (tk->is_done) {
                bar_fill = dth->palette[7]; bar_stroke = dth->border;
            } else if (tk->is_active) {
                bar_fill = dth->palette[1]; bar_stroke = dth->node_alt_stroke;
            } else {
                bar_fill = dth->palette[(tk->sec_idx >= 0 ? tk->sec_idx : 0) % 6];
                bar_stroke = bar_fill;
            }

            if (tk->is_milestone) {
                DiagPoint dm[4];
                int cy = ry + row_h / 2;
                dm[0].x = bx;     dm[0].y = cy - 8;
                dm[1].x = bx + 8; dm[1].y = cy;
                dm[2].x = bx;     dm[2].y = cy + 8;
                dm[3].x = bx - 8; dm[3].y = cy;
                diag_cmd_polygon(sc, dm, 4, 1, dth->decision_stroke, 1, dth->text, 1, DDASH_SOLID);
            } else {
                diag_cmd_round_rect(sc, bx, ry + 5, bw, row_h - 10, 4, 1, bar_fill, 1, bar_stroke, 1, DDASH_SOLID);
            }
        }
    }

    xp_free(ctx);
}
