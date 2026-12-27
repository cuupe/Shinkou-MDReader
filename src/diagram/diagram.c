#include "diagram.h"

/* =========================================================================
 * Diagram Core Dispatcher, Theme Palette, Unified Draw Command List,
 * CJK-aware Text Wrapping, Arrowhead/Marker Emitters, and 32-Slot LRU Cache
 * Pure C, Zero-CRT, Windows XP (5.01) ~ Windows 11 compatible.
 * ========================================================================= */

static int diag_grow(void** ptr, uint32_t* cap, uint32_t need, size_t elem_sz) {
    uint32_t ncap;
    void* np;
    if (need <= *cap) return 1;
    ncap = *cap ? (*cap * 2) : 64;
    while (ncap < need) ncap *= 2;
    np = xp_realloc(*ptr, (size_t)ncap * elem_sz);
    if (!np) return 0;
    *ptr = np;
    *cap = ncap;
    return 1;
}

static uint32_t fnv1a_wstr(const WCHAR* s, size_t len) {
    uint32_t h = 2166136261u;
    size_t i;
    for (i = 0; i < len; i++) {
        h ^= (uint32_t)(s[i] & 0xFFu);
        h *= 16777619u;
        h ^= (uint32_t)((s[i] >> 8) & 0xFFu);
        h *= 16777619u;
    }
    return h;
}

static uint32_t fnv1a_bytes(const void* data, size_t len) {
    const unsigned char* p = (const unsigned char*)data;
    uint32_t h = 2166136261u;
    size_t i;
    for (i = 0; i < len; i++) {
        h ^= (uint32_t)p[i];
        h *= 16777619u;
    }
    return h;
}

/* =========================================================================
 * Language & Diagram Type Detection
 * ========================================================================= */

int diagram_is_lang_tag(const WCHAR* lang, size_t len) {
    if (!lang || len == 0) return 0;
    if (len == 7 && xp_wcsnicmp(lang, L"mermaid", 7) == 0) return 1;
    if (len == 4 && xp_wcsnicmp(lang, L"flow", 4) == 0) return 1;
    if (len == 9 && xp_wcsnicmp(lang, L"flowchart", 9) == 0) return 1;
    if (len == 8 && xp_wcsnicmp(lang, L"sequence", 8) == 0) return 1;
    return 0;
}

static const WCHAR* skip_header_trivia(const WCHAR* p, const WCHAR* end) {
    while (p < end) {
        while (p < end && (*p == L' ' || *p == L'\t' || *p == L'\r' || *p == L'\n')) p++;
        if (p + 1 < end && p[0] == L'%' && p[1] == L'%') {
            while (p < end && *p != L'\n') p++;
            continue;
        }
        /* Skip optional YAML frontmatter inside mermaid block (--- ... ---) */
        if (p + 2 < end && p[0] == L'-' && p[1] == L'-' && p[2] == L'-') {
            const WCHAR* q = p + 3;
            while (q < end && (*q == L' ' || *q == L'\t')) q++;
            if (q < end && (*q == L'\r' || *q == L'\n')) {
                while (q < end && *q != L'\n') q++;
                if (q < end) q++;
                while (q < end) {
                    const WCHAR* ls = q;
                    while (q < end && *q != L'\n') q++;
                    if (q - ls >= 3 && ls[0] == L'-' && ls[1] == L'-' && ls[2] == L'-') {
                        if (q < end) q++;
                        p = q;
                        break;
                    }
                    if (q < end) q++;
                }
                continue;
            }
        }
        break;
    }
    return p;
}

static int kw_match(const WCHAR* p, const WCHAR* end, const WCHAR* kw) {
    size_t klen = xp_wcslen(kw);
    if ((size_t)(end - p) < klen) return 0;
    if (xp_wcsnicmp(p, kw, klen) != 0) return 0;
    if ((size_t)(end - p) > klen) {
        WCHAR nx = p[klen];
        if ((nx >= L'a' && nx <= L'z') || (nx >= L'A' && nx <= L'Z') ||
            (nx >= L'0' && nx <= L'9') || nx == L'_' || nx == L'-') {
            return 0;
        }
    }
    return 1;
}

DiagramType diagram_detect_type(const WCHAR* lang, size_t lang_len,
                                const WCHAR* src, size_t src_len) {
    const WCHAR* p;
    const WCHAR* end;

    if (lang && lang_len > 0) {
        if ((lang_len == 4 && xp_wcsnicmp(lang, L"flow", 4) == 0) ||
            (lang_len == 9 && xp_wcsnicmp(lang, L"flowchart", 9) == 0)) {
            return DIAGRAM_FLOWCHART;
        }
        if (lang_len == 8 && xp_wcsnicmp(lang, L"sequence", 8) == 0) {
            return DIAGRAM_SEQUENCE;
        }
    }

    if (!src || src_len == 0) return DIAGRAM_UNKNOWN;
    end = src + src_len;
    p = skip_header_trivia(src, end);
    if (p >= end) return DIAGRAM_UNKNOWN;

    if (kw_match(p, end, L"flowchart") || kw_match(p, end, L"graph")) return DIAGRAM_FLOWCHART;
    if (kw_match(p, end, L"sequenceDiagram")) return DIAGRAM_SEQUENCE;
    if (kw_match(p, end, L"classDiagram") || kw_match(p, end, L"classDiagram-v2")) return DIAGRAM_CLASS;
    if (kw_match(p, end, L"stateDiagram-v2") || kw_match(p, end, L"stateDiagram")) return DIAGRAM_STATE;
    if (kw_match(p, end, L"erDiagram")) return DIAGRAM_ER;
    if (kw_match(p, end, L"pie")) return DIAGRAM_PIE;
    if (kw_match(p, end, L"gantt")) return DIAGRAM_GANTT;
    if (kw_match(p, end, L"timeline")) return DIAGRAM_TIMELINE;
    if (kw_match(p, end, L"mindmap")) return DIAGRAM_MINDMAP;
    if (kw_match(p, end, L"xychart-beta") || kw_match(p, end, L"xychart")) return DIAGRAM_XY;

    return DIAGRAM_UNKNOWN;
}

const WCHAR* diagram_type_name(DiagramType t) {
    switch (t) {
        case DIAGRAM_FLOWCHART: return L"Mermaid Flowchart";
        case DIAGRAM_SEQUENCE:  return L"Mermaid Sequence";
        case DIAGRAM_CLASS:     return L"Mermaid Class";
        case DIAGRAM_STATE:     return L"Mermaid State";
        case DIAGRAM_ER:        return L"Mermaid ER";
        case DIAGRAM_PIE:       return L"Mermaid Pie";
        case DIAGRAM_GANTT:     return L"Mermaid Gantt";
        case DIAGRAM_TIMELINE:  return L"Mermaid Timeline";
        case DIAGRAM_MINDMAP:   return L"Mermaid Mindmap";
        case DIAGRAM_XY:        return L"Mermaid XY Chart";
        default:                return L"Mermaid Diagram";
    }
}

/* =========================================================================
 * Theme Palette Derivation
 * ========================================================================= */

static COLORREF blend_col(COLORREF a, COLORREF b, int num, int den) {
    int r = (GetRValue(a) * (den - num) + GetRValue(b) * num) / den;
    int g = (GetGValue(a) * (den - num) + GetGValue(b) * num) / den;
    int bl = (GetBValue(a) * (den - num) + GetBValue(b) * num) / den;
    return RGB(r, g, bl);
}

void diagram_theme_from_app(DiagTheme* out, const Theme* th) {
    memset(out, 0, sizeof(*out));
    if (!th) th = theme_get(THEME_LIGHT);
    out->is_dark    = th->is_dark;
    out->bg         = th->code_bg;
    out->border     = th->code_border;
    out->text       = th->fg;
    out->text_muted = th->fg_muted;
    out->accent     = th->link;

    if (th->is_dark) {
        out->node_fill       = RGB(33, 45, 64);
        out->node_stroke     = RGB(88, 166, 255);
        out->node_text       = RGB(230, 237, 243);
        out->node_alt_fill   = RGB(30, 56, 46);
        out->node_alt_stroke = RGB(63, 185, 80);
        out->decision_fill   = RGB(58, 42, 24);
        out->decision_stroke = RGB(210, 153, 34);
        out->cluster_fill    = RGB(24, 30, 40);
        out->cluster_stroke  = RGB(74, 88, 108);
        out->edge_col        = RGB(158, 172, 188);
        out->edge_label_bg   = RGB(28, 34, 44);
        out->note_fill       = RGB(54, 48, 26);
        out->note_stroke     = RGB(196, 158, 48);

        out->palette[0] = RGB(88, 166, 255);
        out->palette[1] = RGB(63, 185, 80);
        out->palette[2] = RGB(240, 168, 56);
        out->palette[3] = RGB(247, 120, 186);
        out->palette[4] = RGB(163, 113, 247);
        out->palette[5] = RGB(57, 197, 207);
        out->palette[6] = RGB(255, 123, 114);
        out->palette[7] = RGB(139, 148, 158);
    } else {
        out->node_fill       = blend_col(th->bg, RGB(234, 243, 255), 85, 100);
        out->node_stroke     = RGB(37, 99, 235);
        out->node_text       = th->fg;
        out->node_alt_fill   = blend_col(th->bg, RGB(232, 248, 238), 85, 100);
        out->node_alt_stroke = RGB(22, 163, 74);
        out->decision_fill   = blend_col(th->bg, RGB(255, 247, 224), 90, 100);
        out->decision_stroke = RGB(217, 119, 6);
        out->cluster_fill    = blend_col(th->bg, th->code_hdr_bg, 65, 100);
        out->cluster_stroke  = RGB(148, 163, 184);
        out->edge_col        = RGB(71, 85, 105);
        out->edge_label_bg   = th->bg;
        out->note_fill       = RGB(255, 251, 220);
        out->note_stroke     = RGB(217, 160, 32);

        out->palette[0] = RGB(37, 99, 235);
        out->palette[1] = RGB(16, 185, 129);
        out->palette[2] = RGB(245, 158, 11);
        out->palette[3] = RGB(236, 72, 153);
        out->palette[4] = RGB(139, 92, 246);
        out->palette[5] = RGB(6, 182, 212);
        out->palette[6] = RGB(239, 68, 68);
        out->palette[7] = RGB(100, 116, 139);
    }
}

/* =========================================================================
 * Scene Lifecycle & Draw Command List Construction
 * ========================================================================= */

void diagram_scene_init(DiagScene* sc) {
    memset(sc, 0, sizeof(*sc));
    xp_wbuf_init(&sc->text_pool);
}

void diagram_scene_free(DiagScene* sc) {
    if (!sc) return;
    xp_free(sc->cmds);
    xp_free(sc->pts);
    xp_wbuf_free(&sc->text_pool);
    memset(sc, 0, sizeof(*sc));
}

void diag_set_error(DiagScene* sc, int line, int col, const WCHAR* msg) {
    if (!sc) return;
    sc->has_error  = 1;
    sc->error_line = (line > 0) ? line : 1;
    sc->error_col  = (col > 0) ? col : 1;
    xp_wcscpy_s(sc->error_msg, 160, msg ? msg : L"Syntax error");
}

static DiagDrawCmd* alloc_cmd(DiagScene* sc, DiagCmdType type) {
    DiagDrawCmd* c;
    if (!diag_grow((void**)&sc->cmds, &sc->cmd_cap, sc->cmd_count + 1, sizeof(DiagDrawCmd))) {
        return NULL;
    }
    c = &sc->cmds[sc->cmd_count++];
    memset(c, 0, sizeof(*c));
    c->type = (uint8_t)type;
    return c;
}

static uint32_t append_pts(DiagScene* sc, const DiagPoint* pts, uint32_t count) {
    uint32_t start = sc->pt_count;
    if (count == 0) return start;
    if (!diag_grow((void**)&sc->pts, &sc->pt_cap, sc->pt_count + count, sizeof(DiagPoint))) {
        return 0xFFFFFFFFu;
    }
    memcpy(sc->pts + start, pts, (size_t)count * sizeof(DiagPoint));
    sc->pt_count += count;
    return start;
}

int diag_cmd_line(DiagScene* sc, int x1, int y1, int x2, int y2,
                  COLORREF col, int stroke_w, DiagDashStyle dash) {
    DiagDrawCmd* c = alloc_cmd(sc, DCMD_LINE);
    if (!c) return 0;
    c->x = x1; c->y = y1;
    c->p1 = x2; c->p2 = y2;
    c->has_stroke = 1;
    c->stroke_col = col;
    c->stroke_w   = stroke_w > 0 ? stroke_w : 1;
    c->dash       = (uint8_t)dash;
    return 1;
}

int diag_cmd_polyline(DiagScene* sc, const DiagPoint* pts, uint32_t count,
                      COLORREF stroke, int stroke_w, DiagDashStyle dash) {
    DiagDrawCmd* c;
    uint32_t ps;
    if (!pts || count < 2) return 0;
    ps = append_pts(sc, pts, count);
    if (ps == 0xFFFFFFFFu) return 0;
    c = alloc_cmd(sc, DCMD_POLYLINE);
    if (!c) return 0;
    c->pts_start  = ps;
    c->pts_count  = count;
    c->has_stroke = 1;
    c->stroke_col = stroke;
    c->stroke_w   = stroke_w > 0 ? stroke_w : 1;
    c->dash       = (uint8_t)dash;
    return 1;
}

int diag_cmd_bezier(DiagScene* sc, int x0, int y0, int cx1, int cy1,
                    int cx2, int cy2, int x3, int y3,
                    COLORREF stroke, int stroke_w, DiagDashStyle dash) {
    DiagDrawCmd* c = alloc_cmd(sc, DCMD_BEZIER);
    if (!c) return 0;
    c->x = x0; c->y = y0;
    c->p1 = x3; c->p2 = y3;
    c->p3 = cx1; c->p4 = cy1;
    c->p5 = cx2; c->p6 = cy2;
    c->has_stroke = 1;
    c->stroke_col = stroke;
    c->stroke_w   = stroke_w > 0 ? stroke_w : 1;
    c->dash       = (uint8_t)dash;
    return 1;
}

int diag_cmd_rect(DiagScene* sc, int x, int y, int w, int h,
                  int has_fill, COLORREF fill,
                  int has_stroke, COLORREF stroke, int stroke_w, DiagDashStyle dash) {
    DiagDrawCmd* c = alloc_cmd(sc, DCMD_RECT);
    if (!c) return 0;
    c->x = x; c->y = y; c->w = w; c->h = h;
    c->has_fill   = (uint8_t)(has_fill ? 1 : 0);
    c->fill_col   = fill;
    c->has_stroke = (uint8_t)(has_stroke ? 1 : 0);
    c->stroke_col = stroke;
    c->stroke_w   = stroke_w > 0 ? stroke_w : 1;
    c->dash       = (uint8_t)dash;
    return 1;
}

int diag_cmd_round_rect(DiagScene* sc, int x, int y, int w, int h, int rx,
                        int has_fill, COLORREF fill,
                        int has_stroke, COLORREF stroke, int stroke_w, DiagDashStyle dash) {
    DiagDrawCmd* c = alloc_cmd(sc, DCMD_ROUND_RECT);
    if (!c) return 0;
    c->x = x; c->y = y; c->w = w; c->h = h;
    c->p1         = rx;
    c->has_fill   = (uint8_t)(has_fill ? 1 : 0);
    c->fill_col   = fill;
    c->has_stroke = (uint8_t)(has_stroke ? 1 : 0);
    c->stroke_col = stroke;
    c->stroke_w   = stroke_w > 0 ? stroke_w : 1;
    c->dash       = (uint8_t)dash;
    return 1;
}

int diag_cmd_ellipse(DiagScene* sc, int x, int y, int w, int h,
                     int has_fill, COLORREF fill,
                     int has_stroke, COLORREF stroke, int stroke_w, DiagDashStyle dash) {
    DiagDrawCmd* c = alloc_cmd(sc, DCMD_ELLIPSE);
    if (!c) return 0;
    c->x = x; c->y = y; c->w = w; c->h = h;
    c->has_fill   = (uint8_t)(has_fill ? 1 : 0);
    c->fill_col   = fill;
    c->has_stroke = (uint8_t)(has_stroke ? 1 : 0);
    c->stroke_col = stroke;
    c->stroke_w   = stroke_w > 0 ? stroke_w : 1;
    c->dash       = (uint8_t)dash;
    return 1;
}

int diag_cmd_polygon(DiagScene* sc, const DiagPoint* pts, uint32_t count,
                     int has_fill, COLORREF fill,
                     int has_stroke, COLORREF stroke, int stroke_w, DiagDashStyle dash) {
    DiagDrawCmd* c;
    uint32_t ps;
    if (!pts || count < 3) return 0;
    ps = append_pts(sc, pts, count);
    if (ps == 0xFFFFFFFFu) return 0;
    c = alloc_cmd(sc, DCMD_POLYGON);
    if (!c) return 0;
    c->pts_start  = ps;
    c->pts_count  = count;
    c->has_fill   = (uint8_t)(has_fill ? 1 : 0);
    c->fill_col   = fill;
    c->has_stroke = (uint8_t)(has_stroke ? 1 : 0);
    c->stroke_col = stroke;
    c->stroke_w   = stroke_w > 0 ? stroke_w : 1;
    c->dash       = (uint8_t)dash;
    return 1;
}

int diag_cmd_pie_slice(DiagScene* sc, int cx, int cy, int r,
                       int start_deg10, int sweep_deg10,
                       COLORREF fill, COLORREF stroke, int stroke_w) {
    DiagDrawCmd* c = alloc_cmd(sc, DCMD_PIE_SLICE);
    if (!c) return 0;
    c->x = cx; c->y = cy; c->w = r; c->h = start_deg10;
    c->p1 = sweep_deg10;
    c->has_fill   = 1;
    c->fill_col   = fill;
    c->has_stroke = stroke_w > 0 ? 1 : 0;
    c->stroke_col = stroke;
    c->stroke_w   = stroke_w;
    return 1;
}

int diag_cmd_text(DiagScene* sc, int x, int y, int w, int h,
                  const WCHAR* text, size_t len, COLORREF col,
                  int font_px, int bold, int italic,
                  DiagAlignH ah, DiagAlignV av) {
    DiagDrawCmd* c;
    uint32_t off;
    if (!text || len == 0) return 1;
    off = (uint32_t)sc->text_pool.len;
    if (!xp_wbuf_append(&sc->text_pool, text, len)) return 0;
    xp_wbuf_append_ch(&sc->text_pool, 0);
    c = alloc_cmd(sc, DCMD_TEXT);
    if (!c) return 0;
    c->x = x; c->y = y; c->w = w; c->h = h;
    c->text_off   = off;
    c->text_len   = (uint32_t)len;
    c->stroke_col = col;
    c->p1         = font_px > 0 ? font_px : 13;
    c->bold       = (uint8_t)(bold ? 1 : 0);
    c->italic     = (uint8_t)(italic ? 1 : 0);
    c->align_h    = (uint8_t)ah;
    c->align_v    = (uint8_t)av;
    return 1;
}

int diag_cmd_clip_push(DiagScene* sc, int x, int y, int w, int h) {
    DiagDrawCmd* c = alloc_cmd(sc, DCMD_CLIP_PUSH);
    if (!c) return 0;
    c->x = x; c->y = y; c->w = w; c->h = h;
    return 1;
}

int diag_cmd_clip_pop(DiagScene* sc) {
    return alloc_cmd(sc, DCMD_CLIP_POP) != NULL;
}

/* =========================================================================
 * Vector Arrowheads, UML Markers & Crow's Foot Emitters (Integer-only!)
 * ========================================================================= */

static void unit_dir_q12(int fx, int fy, int tx, int ty, int* ux, int* uy) {
    int dx = tx - fx;
    int dy = ty - fy;
    int len = xp_isqrt(dx * dx + dy * dy);
    if (len < 1) { *ux = 4096; *uy = 0; return; }
    *ux = MulDiv(dx, 4096, len);
    *uy = MulDiv(dy, 4096, len);
}

void diag_emit_arrowhead(DiagScene* sc, int from_x, int from_y, int to_x, int to_y,
                         COLORREF col, int size, int filled) {
    int ux, uy, px, py;
    int bx, by;
    DiagPoint tri[3];
    if (size < 5) size = 8;
    unit_dir_q12(from_x, from_y, to_x, to_y, &ux, &uy);
    px = -uy; py = ux; /* perpendicular */
    bx = to_x - MulDiv(ux, size, 4096);
    by = to_y - MulDiv(uy, size, 4096);
    tri[0].x = to_x;
    tri[0].y = to_y;
    tri[1].x = bx + MulDiv(px, size * 55, 409600);
    tri[1].y = by + MulDiv(py, size * 55, 409600);
    tri[2].x = bx - MulDiv(px, size * 55, 409600);
    tri[2].y = by - MulDiv(py, size * 55, 409600);

    if (filled == 1) {
        diag_cmd_polygon(sc, tri, 3, 1, col, 1, col, 1, DDASH_SOLID);
    } else if (filled == 2) {
        /* Hollow triangle (UML inheritance / realization) - caller passes bg or white fill via filled=2 */
        diag_cmd_polygon(sc, tri, 3, 1, RGB(255, 255, 255), 1, col, 1, DDASH_SOLID);
    } else {
        /* Open V arrowhead (async / dependency) */
        DiagPoint v[3];
        v[0] = tri[1]; v[1] = tri[0]; v[2] = tri[2];
        diag_cmd_polyline(sc, v, 3, col, 2, DDASH_SOLID);
    }
}

void diag_emit_diamond_head(DiagScene* sc, int from_x, int from_y, int to_x, int to_y,
                            COLORREF fill, COLORREF stroke, int size) {
    int ux, uy, px, py, mx, my, bx, by;
    DiagPoint d[4];
    if (size < 6) size = 12;
    unit_dir_q12(from_x, from_y, to_x, to_y, &ux, &uy);
    px = -uy; py = ux;
    mx = to_x - MulDiv(ux, size / 2, 4096);
    my = to_y - MulDiv(uy, size / 2, 4096);
    bx = to_x - MulDiv(ux, size, 4096);
    by = to_y - MulDiv(uy, size, 4096);
    d[0].x = to_x; d[0].y = to_y;
    d[1].x = mx + MulDiv(px, size * 4, 40960);
    d[1].y = my + MulDiv(py, size * 4, 40960);
    d[2].x = bx; d[2].y = by;
    d[3].x = mx - MulDiv(px, size * 4, 40960);
    d[3].y = my - MulDiv(py, size * 4, 40960);
    diag_cmd_polygon(sc, d, 4, 1, fill, 1, stroke, 1, DDASH_SOLID);
}

void diag_emit_circle_head(DiagScene* sc, int cx, int cy, int r, COLORREF fill, COLORREF stroke) {
    diag_cmd_ellipse(sc, cx - r, cy - r, r * 2, r * 2, 1, fill, 1, stroke, 1, DDASH_SOLID);
}

void diag_emit_cross_head(DiagScene* sc, int cx, int cy, int r, COLORREF stroke) {
    diag_cmd_line(sc, cx - r, cy - r, cx + r, cy + r, stroke, 2, DDASH_SOLID);
    diag_cmd_line(sc, cx - r, cy + r, cx + r, cy - r, stroke, 2, DDASH_SOLID);
}

/* card_kind: 0=none, 1=only_one(||), 2=zero_or_one(|o), 3=one_or_more(}|), 4=zero_or_more(}o) */
void diag_emit_crowsfoot(DiagScene* sc, int from_x, int from_y, int to_x, int to_y,
                         int card_kind, COLORREF col, COLORREF bg) {
    int ux, uy, px, py;
    int bx, by;
    if (card_kind <= 0) return;
    unit_dir_q12(from_x, from_y, to_x, to_y, &ux, &uy);
    px = -uy; py = ux;

    /* First symbol (closest to entity at to_x, to_y): crow's foot or vertical bar */
    if (card_kind == 3 || card_kind == 4) {
        /* Crow's foot 3-prong fan from (to - 10*u) to (to +/- 6*p) */
        int fx = to_x - MulDiv(ux, 11, 4096);
        int fy = to_y - MulDiv(uy, 11, 4096);
        diag_cmd_line(sc, fx, fy, to_x + MulDiv(px, 6, 4096), to_y + MulDiv(py, 6, 4096), col, 1, DDASH_SOLID);
        diag_cmd_line(sc, fx, fy, to_x - MulDiv(px, 6, 4096), to_y - MulDiv(py, 6, 4096), col, 1, DDASH_SOLID);
    } else {
        /* Bar at 6 px from tip */
        bx = to_x - MulDiv(ux, 6, 4096);
        by = to_y - MulDiv(uy, 6, 4096);
        diag_cmd_line(sc, bx + MulDiv(px, 6, 4096), by + MulDiv(py, 6, 4096),
                      bx - MulDiv(px, 6, 4096), by - MulDiv(py, 6, 4096), col, 1, DDASH_SOLID);
    }

    /* Second symbol (further back): circle (zero) or bar (one) */
    if (card_kind == 2 || card_kind == 4) {
        int ox = to_x - MulDiv(ux, 15, 4096);
        int oy = to_y - MulDiv(uy, 15, 4096);
        diag_cmd_ellipse(sc, ox - 4, oy - 4, 8, 8, 1, bg, 1, col, 1, DDASH_SOLID);
    } else {
        bx = to_x - MulDiv(ux, 12, 4096);
        by = to_y - MulDiv(uy, 12, 4096);
        diag_cmd_line(sc, bx + MulDiv(px, 6, 4096), by + MulDiv(py, 6, 4096),
                      bx - MulDiv(px, 6, 4096), by - MulDiv(py, 6, 4096), col, 1, DDASH_SOLID);
    }
}

/* =========================================================================
 * Text Measurement, CJK Wrapping, Label Unescaping & CSS Color Parsing
 * ========================================================================= */

static int is_wide_glyph(WCHAR c) {
    return (c >= 0x2E80 && c <= 0x9FFF) ||
           (c >= 0xAC00 && c <= 0xD7AF) ||
           (c >= 0xF900 && c <= 0xFAFF) ||
           (c >= 0xFF00 && c <= 0xFFEF) ||
           (c >= 0x3000 && c <= 0x30FF);
}

void diag_measure_text(const DiagMeasurer* meas, const WCHAR* text, size_t len,
                       int font_px, int bold, int italic, int* out_w, int* out_h) {
    if (font_px <= 0) font_px = 13;
    if (!text || len == 0) {
        if (out_w) *out_w = 0;
        if (out_h) *out_h = font_px + 4;
        return;
    }
    if (meas && meas->hdc && meas->fc) {
        const CachedFont* cf = font_cache_get(meas->fc, meas->hdc, 0, font_px, bold, italic, 0, 0);
        if (cf && cf->hfont) {
            int denom = MulDiv(meas->fc->dpi, meas->fc->zoom_pct, 96);
            int fw = cached_font_measure_fast(cf, text, (int)len);
            int dev_w;
            if (fw >= 0) {
                dev_w = fw;
            } else {
                HGDIOBJ old = SelectObject(meas->hdc, cf->hfont);
                SIZE sz = { 0, 0 };
                GetTextExtentPoint32W(meas->hdc, text, (int)len, &sz);
                SelectObject(meas->hdc, old);
                dev_w = sz.cx;
            }
            if (denom < 10) denom = 100;
            /* Convert device px back to logical 96-DPI 100%-zoom px */
            if (out_w) *out_w = MulDiv(dev_w, 100, denom) + 2;
            if (out_h) *out_h = MulDiv(cf->tm_height, 100, denom);
            return;
        }
    }
    /* Headless fallback (e.g., SVG/HTML export without HDC) */
    {
        size_t i;
        int w10 = 0;
        for (i = 0; i < len; i++) {
            WCHAR c = text[i];
            if (is_wide_glyph(c)) w10 += font_px * 10;
            else if (c == L' ' || c == L'i' || c == L'l' || c == L'!' || c == L'|' || c == L'.' || c == L',') w10 += font_px * 4;
            else if (c == L'W' || c == L'M' || c == L'm' || c == L'w') w10 += font_px * 8;
            else w10 += font_px * 6;
        }
        if (bold) w10 = w10 * 106 / 100;
        if (out_w) *out_w = (w10 + 9) / 10 + 2;
        if (out_h) *out_h = font_px + 5;
    }
}

void diag_normalize_label(const WCHAR* src, size_t len, XpWBuf* out) {
    size_t i = 0;
    out->len = 0;
    while (i < len) {
        if (src[i] == L'<' && i + 3 < len && xp_wcsnicmp(src + i, L"<br", 3) == 0) {
            size_t j = i + 3;
            while (j < len && (src[j] == L' ' || src[j] == L'/')) j++;
            if (j < len && src[j] == L'>') {
                xp_wbuf_append_ch(out, L'\n');
                i = j + 1;
                continue;
            }
        }
        if (src[i] == L'\\' && i + 1 < len && src[i + 1] == L'n') {
            xp_wbuf_append_ch(out, L'\n');
            i += 2;
            continue;
        }
        if (src[i] != L'\r') {
            xp_wbuf_append_ch(out, src[i]);
        }
        i++;
    }
}

int diag_wrap_text(const DiagMeasurer* meas, const WCHAR* text, size_t len,
                   int font_px, int bold, int max_w,
                   DiagWrapLine* out_lines, int max_lines,
                   int* out_w, int* out_h) {
    int count = 0;
    int max_lw = 0;
    int line_h = font_px + 5;
    size_t pos = 0;
    int dummy_w = 0;

    diag_measure_text(meas, L"Ag", 2, font_px, bold, 0, &dummy_w, &line_h);
    if (line_h < font_px + 3) line_h = font_px + 3;

    if (!text || len == 0 || max_lines <= 0) {
        if (out_w) *out_w = 0;
        if (out_h) *out_h = line_h;
        return 0;
    }

    while (pos < len && count < max_lines) {
        size_t nl = pos;
        while (nl < len && text[nl] != L'\n') nl++;
        {
            size_t seg_pos = pos;
            if (seg_pos == nl) {
                /* Explicit blank line */
                out_lines[count].off = (uint32_t)seg_pos;
                out_lines[count].len = 0;
                out_lines[count].w   = 0;
                count++;
            }
            while (seg_pos < nl && count < max_lines) {
                int full_w = 0, dummy_h = 0;
                size_t rem = nl - seg_pos;
                diag_measure_text(meas, text + seg_pos, rem, font_px, bold, 0, &full_w, &dummy_h);
                if (max_w <= 0 || full_w <= max_w || rem <= 1) {
                    out_lines[count].off = (uint32_t)seg_pos;
                    out_lines[count].len = (uint32_t)rem;
                    out_lines[count].w   = full_w;
                    if (full_w > max_lw) max_lw = full_w;
                    count++;
                    seg_pos = nl;
                } else {
                    /* Binary search largest fit <= max_w */
                    size_t lo = 1, hi = rem, best = 1;
                    int best_w = 0;
                    while (lo <= hi) {
                        size_t mid = lo + (hi - lo) / 2;
                        int mw = 0;
                        diag_measure_text(meas, text + seg_pos, mid, font_px, bold, 0, &mw, &dummy_h);
                        if (mw <= max_w) {
                            best = mid;
                            best_w = mw;
                            lo = mid + 1;
                        } else {
                            hi = mid - 1;
                        }
                    }
                    /* Prefer breaking at whitespace or after CJK char */
                    if (best < rem && !is_wide_glyph(text[seg_pos + best - 1]) && text[seg_pos + best] != L' ') {
                        size_t k = best;
                        while (k > 1 && text[seg_pos + k - 1] != L' ' && !is_wide_glyph(text[seg_pos + k - 1])) {
                            k--;
                        }
                        if (k > 1 && (text[seg_pos + k - 1] == L' ' || is_wide_glyph(text[seg_pos + k - 1]))) {
                            best = k;
                            diag_measure_text(meas, text + seg_pos, best, font_px, bold, 0, &best_w, &dummy_h);
                        }
                    }
                    {
                        size_t trim = best;
                        while (trim > 0 && text[seg_pos + trim - 1] == L' ') trim--;
                        if (trim != best) {
                            diag_measure_text(meas, text + seg_pos, trim, font_px, bold, 0, &best_w, &dummy_h);
                        }
                        out_lines[count].off = (uint32_t)seg_pos;
                        out_lines[count].len = (uint32_t)trim;
                        out_lines[count].w   = best_w;
                        if (best_w > max_lw) max_lw = best_w;
                        count++;
                    }
                    seg_pos += best;
                    while (seg_pos < nl && text[seg_pos] == L' ') seg_pos++;
                }
            }
        }
        pos = (nl < len) ? (nl + 1) : len;
    }

    if (out_w) *out_w = max_lw;
    if (out_h) *out_h = (count > 0 ? count : 1) * line_h;
    return count;
}

void diag_emit_wrapped_text(DiagScene* sc, const DiagMeasurer* meas,
                            const WCHAR* text, size_t len,
                            int x, int y, int w, int h,
                            COLORREF col, int font_px, int bold, int italic,
                            DiagAlignH ah, DiagAlignV av) {
    DiagWrapLine lines[24];
    int tw = 0, th = 0;
    int n = diag_wrap_text(meas, text, len, font_px, bold, w > 8 ? w : 0, lines, 24, &tw, &th);
    int line_h, start_y, i;
    if (n <= 0) return;
    line_h = th / n;
    if (av == DVALIGN_MIDDLE) start_y = y + (h - th) / 2;
    else if (av == DVALIGN_BOTTOM) start_y = y + h - th;
    else start_y = y;

    for (i = 0; i < n; i++) {
        if (lines[i].len > 0) {
            diag_cmd_text(sc, x, start_y + i * line_h, w, line_h,
                          text + lines[i].off, lines[i].len,
                          col, font_px, bold, italic, ah, DVALIGN_MIDDLE);
        }
    }
}

static int hex_val(WCHAR c) {
    if (c >= L'0' && c <= L'9') return c - L'0';
    if (c >= L'a' && c <= L'f') return c - L'a' + 10;
    if (c >= L'A' && c <= L'F') return c - L'A' + 10;
    return -1;
}

int diag_parse_color(const WCHAR* s, size_t len, COLORREF* out) {
    static const struct { const WCHAR* name; COLORREF col; } NAMED[] = {
        { L"white",       RGB(255, 255, 255) },
        { L"black",       RGB(0, 0, 0) },
        { L"red",         RGB(220, 38, 38) },
        { L"green",       RGB(22, 163, 74) },
        { L"blue",        RGB(37, 99, 235) },
        { L"yellow",      RGB(234, 179, 8) },
        { L"orange",      RGB(234, 88, 12) },
        { L"purple",      RGB(147, 51, 234) },
        { L"pink",        RGB(236, 72, 153) },
        { L"cyan",        RGB(6, 182, 212) },
        { L"gray",        RGB(107, 114, 128) },
        { L"grey",        RGB(107, 114, 128) },
        { L"lightgray",   RGB(229, 231, 235) },
        { L"lightgrey",   RGB(229, 231, 235) },
        { L"lightblue",   RGB(191, 219, 254) },
        { L"lightgreen",  RGB(187, 247, 208) },
        { L"lightyellow", RGB(254, 249, 195) },
        { L"lightpink",   RGB(252, 231, 243) },
        { L"navy",        RGB(30, 58, 138) },
        { L"teal",        RGB(13, 148, 136) },
        { L"gold",        RGB(245, 158, 11) },
        { L"coral",       RGB(249, 115, 22) },
        { L"indigo",      RGB(79, 70, 229) },
        { L"violet",      RGB(124, 58, 237) }
    };
    size_t i;
    while (len > 0 && (*s == L' ' || *s == L'\t')) { s++; len--; }
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t' || s[len - 1] == L';')) len--;
    if (len == 0) return 0;

    if (s[0] == L'#') {
        if (len == 7) {
            int h[6];
            for (i = 0; i < 6; i++) {
                h[i] = hex_val(s[1 + i]);
                if (h[i] < 0) return 0;
            }
            *out = RGB((h[0] << 4) | h[1], (h[2] << 4) | h[3], (h[4] << 4) | h[5]);
            return 1;
        } else if (len == 4) {
            int r = hex_val(s[1]), g = hex_val(s[2]), b = hex_val(s[3]);
            if (r < 0 || g < 0 || b < 0) return 0;
            *out = RGB((r << 4) | r, (g << 4) | g, (b << 4) | b);
            return 1;
        }
        return 0;
    }

    if (len > 5 && xp_wcsnicmp(s, L"rgb(", 4) == 0) {
        int rgb[3] = { 0, 0, 0 }, idx = 0;
        size_t p = 4;
        while (p < len && idx < 3) {
            int v = 0, any = 0;
            while (p < len && (s[p] == L' ' || s[p] == L',')) p++;
            while (p < len && s[p] >= L'0' && s[p] <= L'9') {
                v = v * 10 + (s[p] - L'0');
                any = 1;
                p++;
            }
            if (!any) break;
            if (v > 255) v = 255;
            rgb[idx++] = v;
        }
        if (idx == 3) {
            *out = RGB(rgb[0], rgb[1], rgb[2]);
            return 1;
        }
    }

    for (i = 0; i < sizeof(NAMED) / sizeof(NAMED[0]); i++) {
        size_t nl = xp_wcslen(NAMED[i].name);
        if (len == nl && xp_wcsnicmp(s, NAMED[i].name, len) == 0) {
            *out = NAMED[i].col;
            return 1;
        }
    }
    return 0;
}

/* =========================================================================
 * Main Diagram Compiler Dispatcher
 * ========================================================================= */

void diagram_compile(DiagScene* sc, const WCHAR* lang, size_t lang_len,
                     const WCHAR* src, size_t src_len,
                     const DiagTheme* dth, const DiagMeasurer* meas) {
    DiagramType t;
    diagram_scene_free(sc);
    diagram_scene_init(sc);

    t = diagram_detect_type(lang, lang_len, src, src_len);
    sc->type = t;

    if (!src || src_len == 0) {
        diag_set_error(sc, 1, 1, L"Empty diagram source.");
        return;
    }

    switch (t) {
        case DIAGRAM_FLOWCHART: diagram_build_flowchart(sc, src, src_len, dth, meas); break;
        case DIAGRAM_SEQUENCE:  diagram_build_sequence(sc, src, src_len, dth, meas);  break;
        case DIAGRAM_CLASS:     diagram_build_class(sc, src, src_len, dth, meas);     break;
        case DIAGRAM_STATE:     diagram_build_state(sc, src, src_len, dth, meas);     break;
        case DIAGRAM_ER:        diagram_build_er(sc, src, src_len, dth, meas);        break;
        case DIAGRAM_PIE:       diagram_build_pie(sc, src, src_len, dth, meas);       break;
        case DIAGRAM_GANTT:     diagram_build_gantt(sc, src, src_len, dth, meas);     break;
        case DIAGRAM_TIMELINE:  diagram_build_timeline(sc, src, src_len, dth, meas);  break;
        case DIAGRAM_MINDMAP:   diagram_build_mindmap(sc, src, src_len, dth, meas);   break;
        case DIAGRAM_XY:        diagram_build_xy(sc, src, src_len, dth, meas);        break;
        default:
            sc->unsupported = 1;
            sc->width  = 0;
            sc->height = 0;
            break;
    }

    if (!sc->has_error && !sc->unsupported) {
        if (sc->width < 80)  sc->width  = 80;
        if (sc->height < 60) sc->height = 60;
    }
}

/* =========================================================================
 * 32-Slot LRU Scene Cache (Zero-allocation hot-path during scrolling!)
 * ========================================================================= */

#define DIAG_CACHE_SLOTS 32

typedef struct DiagCacheEntry {
    int       used;
    uint32_t  stamp;
    uint32_t  lang_hash;
    uint32_t  src_hash;
    uint32_t  src_len;
    uint32_t  theme_hash;
    DiagScene scene;
} DiagCacheEntry;

static DiagCacheEntry g_diag_cache[DIAG_CACHE_SLOTS];
static uint32_t       g_diag_stamp = 1;
static const Theme*   g_diag_default_theme = NULL;

void diagram_set_default_theme(const Theme* th) {
    g_diag_default_theme = th;
}

void diagram_cache_clear(void) {
    int i;
    for (i = 0; i < DIAG_CACHE_SLOTS; i++) {
        if (g_diag_cache[i].used) {
            diagram_scene_free(&g_diag_cache[i].scene);
            g_diag_cache[i].used = 0;
        }
    }
    g_diag_stamp = 1;
}

const DiagScene* diagram_cache_get_metrics(const WCHAR* lang, size_t lang_len,
                                           const WCHAR* src, size_t src_len,
                                           HDC hdc, FontCache* fc) {
    uint32_t lh = fnv1a_wstr(lang ? lang : L"", lang_len);
    uint32_t sh = fnv1a_wstr(src ? src : L"", src_len);
    int i;
    /* Geometry (width, height, error) is theme-invariant: reuse ANY cached theme entry in O(1)! */
    for (i = 0; i < DIAG_CACHE_SLOTS; i++) {
        if (g_diag_cache[i].used &&
            g_diag_cache[i].lang_hash == lh &&
            g_diag_cache[i].src_hash  == sh &&
            g_diag_cache[i].src_len   == (uint32_t)src_len) {
            g_diag_cache[i].stamp = ++g_diag_stamp;
            return &g_diag_cache[i].scene;
        }
    }
    return diagram_cache_get(lang, lang_len, src, src_len,
                             g_diag_default_theme ? g_diag_default_theme : theme_get(THEME_LIGHT),
                             hdc, fc);
}

const DiagScene* diagram_cache_get(const WCHAR* lang, size_t lang_len,
                                   const WCHAR* src, size_t src_len,
                                   const Theme* th, HDC hdc, FontCache* fc) {
    DiagTheme dth;
    uint32_t lh, sh, thh;
    int i, victim = 0;
    uint32_t best_stamp = 0xFFFFFFFFu;
    DiagMeasurer meas;

    if (th) g_diag_default_theme = th;
    diagram_theme_from_app(&dth, th);
    lh  = fnv1a_wstr(lang ? lang : L"", lang_len);
    sh  = fnv1a_wstr(src ? src : L"", src_len);
    thh = fnv1a_bytes(&dth, sizeof(dth));

    for (i = 0; i < DIAG_CACHE_SLOTS; i++) {
        if (g_diag_cache[i].used &&
            g_diag_cache[i].lang_hash  == lh &&
            g_diag_cache[i].src_hash   == sh &&
            g_diag_cache[i].src_len    == (uint32_t)src_len &&
            g_diag_cache[i].theme_hash == thh) {
            g_diag_cache[i].stamp = ++g_diag_stamp;
            return &g_diag_cache[i].scene;
        }
        if (!g_diag_cache[i].used) {
            victim = i;
            best_stamp = 0;
        } else if (g_diag_cache[i].stamp < best_stamp) {
            best_stamp = g_diag_cache[i].stamp;
            victim = i;
        }
    }

    meas.hdc = hdc;
    meas.fc  = fc;

    if (g_diag_cache[victim].used) {
        diagram_scene_free(&g_diag_cache[victim].scene);
    }
    diagram_scene_init(&g_diag_cache[victim].scene);
    diagram_compile(&g_diag_cache[victim].scene, lang, lang_len, src, src_len, &dth, &meas);
    g_diag_cache[victim].used       = 1;
    g_diag_cache[victim].stamp      = ++g_diag_stamp;
    g_diag_cache[victim].lang_hash  = lh;
    g_diag_cache[victim].src_hash   = sh;
    g_diag_cache[victim].src_len    = (uint32_t)src_len;
    g_diag_cache[victim].theme_hash = thh;
    return &g_diag_cache[victim].scene;
}
