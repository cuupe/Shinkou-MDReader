#include "../diagram.h"

/* =========================================================================
 * Mermaid Pie Chart Compiler (pie [showData]) — Pure C, Zero-CRT
 * Uses Q12 integer trigonometry & fixed-point 1/100 value parsing.
 * ========================================================================= */

#define PIE_MAX_SLICES 24

typedef struct PieSlice {
    WCHAR label[96];
    int   val100;   /* value * 100 */
    WCHAR raw_val[24];
} PieSlice;

static void pie_trim(const WCHAR* s, size_t len, const WCHAR** os, size_t* ol) {
    while (len > 0 && (*s == L' ' || *s == L'\t')) { s++; len--; }
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t')) len--;
    *os = s; *ol = len;
}

void diagram_build_pie(DiagScene* sc, const WCHAR* src, size_t len,
                       const DiagTheme* dth, const DiagMeasurer* meas) {
    PieSlice* slices = (PieSlice*)xp_calloc(PIE_MAX_SLICES, sizeof(PieSlice));
    int count = 0;
    int show_data = 0;
    WCHAR title[128];
    const WCHAR* p = src;
    const WCHAR* end = src + len;
    int total100 = 0;
    int i;
    int title_h = 0, radius = 110, cx, cy, leg_x, leg_w = 180;
    int cur_deg10 = -900; /* Start at 12 o'clock (-90 deg) */

    if (!slices) return;
    title[0] = 0;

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

        if (le - ls >= 3 && xp_wcsnicmp(ls, L"pie", 3) == 0 && (le - ls == 3 || ls[3] == L' ' || ls[3] == L'\t')) {
            const WCHAR* q = ls + 3;
            while (q < le) {
                while (q < le && (*q == L' ' || *q == L'\t')) q++;
                if (le - q >= 8 && xp_wcsnicmp(q, L"showData", 8) == 0) {
                    show_data = 1;
                    q += 8;
                } else if (le - q >= 5 && xp_wcsnicmp(q, L"title", 5) == 0) {
                    const WCHAR* ts; size_t tl;
                    pie_trim(q + 5, (size_t)(le - (q + 5)), &ts, &tl);
                    if (tl > 0) {
                        size_t c = tl < 127 ? tl : 127;
                        memcpy(title, ts, c * sizeof(WCHAR));
                        title[c] = 0;
                    }
                    break;
                } else {
                    break;
                }
            }
            continue;
        }

        if (le - ls > 6 && xp_wcsnicmp(ls, L"title ", 6) == 0) {
            const WCHAR* ts; size_t tl;
            pie_trim(ls + 6, (size_t)(le - (ls + 6)), &ts, &tl);
            if (tl > 0) {
                size_t c = tl < 127 ? tl : 127;
                memcpy(title, ts, c * sizeof(WCHAR));
                title[c] = 0;
            }
            continue;
        }

        /* "Label" : 42.5 */
        {
            const WCHAR* col = ls;
            int in_q = 0;
            while (col < le) {
                if (*col == L'"') in_q = !in_q;
                else if (*col == L':' && !in_q) break;
                col++;
            }
            if (col > ls && col < le && count < PIE_MAX_SLICES) {
                const WCHAR* ks, *vs;
                size_t kl, vl;
                char num_a[32];
                size_t k, na = 0;
                int val100 = 0;
                pie_trim(ls, (size_t)(col - ls), &ks, &kl);
                if (kl >= 2 && ks[0] == L'"' && ks[kl - 1] == L'"') { ks++; kl -= 2; }
                pie_trim(col + 1, (size_t)(le - (col + 1)), &vs, &vl);
                for (k = 0; k < vl && na < 31; k++) {
                    if (vs[k] < 128) num_a[na++] = (char)vs[k];
                }
                num_a[na] = 0;
                if (kl > 0 && xp_parse_fixed100(num_a, na, &val100, NULL) && val100 > 0) {
                    size_t c = kl < 95 ? kl : 95;
                    memcpy(slices[count].label, ks, c * sizeof(WCHAR));
                    slices[count].label[c] = 0;
                    slices[count].val100 = val100;
                    c = vl < 23 ? vl : 23;
                    memcpy(slices[count].raw_val, vs, c * sizeof(WCHAR));
                    slices[count].raw_val[c] = 0;
                    total100 += val100;
                    count++;
                }
            }
        }
    }

    if (count == 0 || total100 <= 0) {
        diag_set_error(sc, 1, 1, L"No valid data slices found in pie chart.");
        xp_free(slices);
        return;
    }

    /* Measure legend width */
    for (i = 0; i < count; i++) {
        int tw = 0, th = 0;
        WCHAR item[140];
        xp_wcscpy_s(item, 140, slices[i].label);
        if (show_data) {
            xp_wcscat_s(item, 140, L" [");
            xp_wcscat_s(item, 140, slices[i].raw_val);
            xp_wcscat_s(item, 140, L"]");
        }
        xp_wcscat_s(item, 140, L" (100%)");
        diag_measure_text(meas, item, xp_wcslen(item), 12, 0, 0, &tw, &th);
        if (tw + 36 > leg_w) leg_w = tw + 36;
    }

    title_h = title[0] ? 34 : 10;
    cx = 28 + radius;
    cy = title_h + 18 + radius;
    leg_x = cx + radius + 36;

    {
        int leg_h = count * 26 + 20;
        int body_h = radius * 2 + 36;
        if (leg_h > body_h) body_h = leg_h;
        sc->width  = leg_x + leg_w + 20;
        sc->height = title_h + body_h + 16;
    }

    if (title[0]) {
        diag_cmd_text(sc, 16, 10, sc->width - 32, 26, title, xp_wcslen(title),
                      dth->text, 15, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
    }

    /* Draw pie slices + percentage labels */
    for (i = 0; i < count; i++) {
        int sweep10 = (i + 1 == count)
                      ? (2700 - cur_deg10) /* close exact full circle (-900 + 3600 = 2700) */
                      : MulDiv(slices[i].val100, 3600, total100);
        COLORREF col = dth->palette[i % 8];
        if (sweep10 < 1) sweep10 = 1;
        diag_cmd_pie_slice(sc, cx, cy, radius, cur_deg10, sweep10, col, dth->bg, 2);

        if (sweep10 >= 180) {
            int mid = cur_deg10 + sweep10 / 2;
            int lx = cx + MulDiv(radius * 62 / 100, xp_cos_q12(mid), 4096);
            int ly = cy + MulDiv(radius * 62 / 100, xp_sin_q12(mid), 4096);
            int pct = MulDiv(slices[i].val100, 100, total100);
            WCHAR pb[16];
            xp_int_to_wstr(pct, pb, 16);
            xp_wcscat_s(pb, 16, L"%");
            diag_cmd_text(sc, lx - 24, ly - 10, 48, 20, pb, xp_wcslen(pb),
                          RGB(255, 255, 255), 11, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
        }
        cur_deg10 += sweep10;
    }

    /* Draw right-hand color legend */
    {
        int ly0 = title_h + 24;
        for (i = 0; i < count; i++) {
            int ry = ly0 + i * 26;
            int pct = MulDiv(slices[i].val100, 100, total100);
            WCHAR item[160], pb[16];
            xp_int_to_wstr(pct, pb, 16);
            xp_wcscpy_s(item, 160, slices[i].label);
            if (show_data) {
                xp_wcscat_s(item, 160, L" [");
                xp_wcscat_s(item, 160, slices[i].raw_val);
                xp_wcscat_s(item, 160, L"]");
            }
            xp_wcscat_s(item, 160, L" (");
            xp_wcscat_s(item, 160, pb);
            xp_wcscat_s(item, 160, L"%)");

            diag_cmd_round_rect(sc, leg_x, ry + 3, 14, 14, 3, 1, dth->palette[i % 8], 0, 0, 0, DDASH_SOLID);
            diag_cmd_text(sc, leg_x + 22, ry, leg_w - 22, 20, item, xp_wcslen(item),
                          dth->text, 12, 0, 0, DALIGN_LEFT, DVALIGN_MIDDLE);
        }
    }
    xp_free(slices);
}
