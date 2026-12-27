#include "../diagram.h"
#include "../algorithms/layered.h"

/* =========================================================================
 * Mermaid Flowchart / Graph Compiler (Pure C, Zero-CRT)
 * Supports:
 *  - Directions: TD, TB, BT, LR, RL
 *  - Shapes: [rect], (round), ([stadium]), [[subroutine]], [(cylinder)],
 *    ((circle)), (((double circle))), {diamond}, {{hexagon}},
 *    [/parallelogram/], [\parallelogram\], [/trapezoid\], >asymmetric]
 *  - Edges: -->, ---, -.->, -.-, ==>, ===, <-->, o--o, x--x, chaining, &
 *  - Labels: -->|text|, -- text -->, -. text .->, == text ==>
 *  - Subgraphs (nested), style, classDef, class, :::className
 *  - Cycles, self-loops, multi-edges, CJK wrapping, syntax error line/col
 * ========================================================================= */

#define FC_MAX_NODES    220
#define FC_MAX_EDGES    420
#define FC_MAX_SUBS     36
#define FC_MAX_CLASSES  32
#define FC_ID_MAX       64
#define FC_LABEL_MAX    256

typedef struct FcStyle {
    int      has_fill;
    COLORREF fill;
    int      has_stroke;
    COLORREF stroke;
    int      has_color;
    COLORREF color;
    int      stroke_w;
    int      dashed;
} FcStyle;

typedef struct FcClassDef {
    WCHAR   name[FC_ID_MAX];
    FcStyle st;
} FcClassDef;

typedef struct FcNode {
    WCHAR   id[FC_ID_MAX];
    WCHAR   label[FC_LABEL_MAX];
    LgShape shape;
    int     sub_id;
    int     has_explicit_shape;
    FcStyle style;
    WCHAR   cls_name[FC_ID_MAX];
} FcNode;

typedef enum FcEndMark {
    FC_END_NONE = 0,
    FC_END_ARROW,
    FC_END_CIRCLE,
    FC_END_CROSS
} FcEndMark;

typedef struct FcEdge {
    int           from;
    int           to;
    WCHAR         label[128];
    DiagDashStyle dash;
    int           stroke_w;
    FcEndMark     start_mark;
    FcEndMark     end_mark;
} FcEdge;

typedef struct FcSubgraph {
    WCHAR id[FC_ID_MAX];
    WCHAR title[128];
    int   parent_id;
} FcSubgraph;

typedef struct FcCtx {
    LgDir       dir;
    FcNode      nodes[FC_MAX_NODES];
    int         node_count;
    FcEdge      edges[FC_MAX_EDGES];
    int         edge_count;
    FcSubgraph  subs[FC_MAX_SUBS];
    int         sub_count;
    int         sub_stack[16];
    int         sub_sp;
    FcClassDef  classes[FC_MAX_CLASSES];
    int         class_count;
} FcCtx;

static int is_id_ch(WCHAR c) {
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
           (c >= L'0' && c <= L'9') || c == L'_' || c == L'-' || c >= 0x80;
}

static void skip_ws(const WCHAR** pp, const WCHAR* end) {
    while (*pp < end && (**pp == L' ' || **pp == L'\t')) (*pp)++;
}

static void trim_wstr(const WCHAR* s, size_t len, const WCHAR** out_s, size_t* out_len) {
    while (len > 0 && (*s == L' ' || *s == L'\t')) { s++; len--; }
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t')) len--;
    if (len >= 2 && ((s[0] == L'"' && s[len - 1] == L'"') || (s[0] == L'\'' && s[len - 1] == L'\''))) {
        s++; len -= 2;
    }
    *out_s = s;
    *out_len = len;
}

static int fc_find_or_add_node(FcCtx* fc, const WCHAR* id, size_t id_len) {
    int i;
    WCHAR buf[FC_ID_MAX];
    size_t n = id_len < FC_ID_MAX - 1 ? id_len : FC_ID_MAX - 1;
    if (n == 0) return -1;
    memcpy(buf, id, n * sizeof(WCHAR));
    buf[n] = 0;

    for (i = 0; i < fc->node_count; i++) {
        if (xp_wcscmp(fc->nodes[i].id, buf) == 0) {
            if (fc->sub_sp > 0 && fc->nodes[i].sub_id < 0) {
                fc->nodes[i].sub_id = fc->sub_stack[fc->sub_sp - 1];
            }
            return i;
        }
    }
    if (fc->node_count >= FC_MAX_NODES) return -1;
    i = fc->node_count++;
    memset(&fc->nodes[i], 0, sizeof(FcNode));
    xp_wcscpy_s(fc->nodes[i].id, FC_ID_MAX, buf);
    xp_wcscpy_s(fc->nodes[i].label, FC_LABEL_MAX, buf);
    fc->nodes[i].shape  = LG_SHAPE_RECT;
    fc->nodes[i].sub_id = (fc->sub_sp > 0) ? fc->sub_stack[fc->sub_sp - 1] : -1;
    return i;
}

static void parse_style_props(const WCHAR* s, size_t len, FcStyle* st) {
    size_t pos = 0;
    while (pos < len) {
        size_t semi = pos;
        size_t colon = pos;
        int found_colon = 0;
        while (semi < len && s[semi] != L',' && s[semi] != L';') {
            if (!found_colon && s[semi] == L':') { colon = semi; found_colon = 1; }
            semi++;
        }
        if (found_colon) {
            const WCHAR* ks = s + pos;
            size_t kl = colon - pos;
            const WCHAR* vs = s + colon + 1;
            size_t vl = semi - (colon + 1);
            COLORREF col = 0;
            while (kl > 0 && (*ks == L' ' || *ks == L'\t')) { ks++; kl--; }
            while (kl > 0 && (ks[kl - 1] == L' ' || ks[kl - 1] == L'\t')) kl--;
            while (vl > 0 && (*vs == L' ' || *vs == L'\t')) { vs++; vl--; }
            while (vl > 0 && (vs[vl - 1] == L' ' || vs[vl - 1] == L'\t')) vl--;

            if (kl == 4 && xp_wcsnicmp(ks, L"fill", 4) == 0 && diag_parse_color(vs, vl, &col)) {
                st->has_fill = 1; st->fill = col;
            } else if (kl == 6 && xp_wcsnicmp(ks, L"stroke", 6) == 0 && diag_parse_color(vs, vl, &col)) {
                st->has_stroke = 1; st->stroke = col;
            } else if (kl == 5 && xp_wcsnicmp(ks, L"color", 5) == 0 && diag_parse_color(vs, vl, &col)) {
                st->has_color = 1; st->color = col;
            } else if (kl == 12 && xp_wcsnicmp(ks, L"stroke-width", 12) == 0) {
                int w = 0;
                size_t k = 0;
                while (k < vl && vs[k] >= L'0' && vs[k] <= L'9') { w = w * 10 + (vs[k] - L'0'); k++; }
                if (w >= 1 && w <= 8) st->stroke_w = w;
            } else if (kl == 16 && xp_wcsnicmp(ks, L"stroke-dasharray", 16) == 0) {
                st->dashed = 1;
            }
        }
        pos = (semi < len) ? (semi + 1) : len;
    }
}

/* Parse a single node reference: id + optional shape[label] + optional :::class */
static int fc_parse_node_ref(FcCtx* fc, DiagScene* sc, int line_no, const WCHAR* line_start,
                             const WCHAR** pp, const WCHAR* end) {
    const WCHAR* p = *pp;
    const WCHAR* id_s;
    size_t id_len;
    int idx;
    skip_ws(&p, end);
    if (p >= end) return -1;

    id_s = p;
    while (p < end && is_id_ch(*p)) {
        /* Stop before arrow operators starting with '-' */
        if (*p == L'-' && p + 1 < end &&
            (p[1] == L'-' || p[1] == L'.' || p[1] == L'>')) {
            break;
        }
        p++;
    }
    id_len = (size_t)(p - id_s);
    if (id_len == 0) return -1;

    idx = fc_find_or_add_node(fc, id_s, id_len);
    if (idx < 0) return -1;

    /* Check optional shape delimiters immediately following id */
    if (p < end) {
        const WCHAR* close_tok = NULL;
        size_t close_len = 0;
        LgShape shape = LG_SHAPE_RECT;
        size_t open_len = 0;

        if (p + 2 < end && p[0] == L'(' && p[1] == L'(' && p[2] == L'(') {
            open_len = 3; close_tok = L")))"; close_len = 3; shape = LG_SHAPE_DOUBLE_CIRCLE;
        } else if (p + 1 < end && p[0] == L'(' && p[1] == L'(') {
            open_len = 2; close_tok = L"))"; close_len = 2; shape = LG_SHAPE_CIRCLE;
        } else if (p + 1 < end && p[0] == L'(' && p[1] == L'[') {
            open_len = 2; close_tok = L"])"; close_len = 2; shape = LG_SHAPE_STADIUM;
        } else if (p + 1 < end && p[0] == L'[' && p[1] == L'(') {
            open_len = 2; close_tok = L")]"; close_len = 2; shape = LG_SHAPE_CYLINDER;
        } else if (p + 1 < end && p[0] == L'[' && p[1] == L'[') {
            open_len = 2; close_tok = L"]]"; close_len = 2; shape = LG_SHAPE_SUBROUTINE;
        } else if (p + 1 < end && p[0] == L'{' && p[1] == L'{') {
            open_len = 2; close_tok = L"}}"; close_len = 2; shape = LG_SHAPE_HEXAGON;
        } else if (p + 1 < end && p[0] == L'[' && p[1] == L'/') {
            open_len = 2; close_tok = L"/]"; close_len = 2; shape = LG_SHAPE_PARALLELOGRAM;
        } else if (p + 1 < end && p[0] == L'[' && p[1] == L'\\') {
            open_len = 2; close_tok = L"\\]"; close_len = 2; shape = LG_SHAPE_PARALLELOGRAM;
        } else if (p[0] == L'[') {
            open_len = 1; close_tok = L"]"; close_len = 1; shape = LG_SHAPE_RECT;
        } else if (p[0] == L'(') {
            open_len = 1; close_tok = L")"; close_len = 1; shape = LG_SHAPE_ROUND;
        } else if (p[0] == L'{') {
            open_len = 1; close_tok = L"}"; close_len = 1; shape = LG_SHAPE_DIAMOND;
        } else if (p[0] == L'>') {
            open_len = 1; close_tok = L"]"; close_len = 1; shape = LG_SHAPE_ASYM;
        }

        if (open_len > 0) {
            const WCHAR* ls = p + open_len;
            const WCHAR* q = ls;
            int in_quote = 0;
            int found = 0;

            while (q + close_len <= end) {
                if (*q == L'"') in_quote = !in_quote;
                if (!in_quote) {
                    /* Support [/text\] trapezoid! */
                    if (shape == LG_SHAPE_PARALLELOGRAM && open_len == 2 && p[1] == L'/' &&
                        q + 2 <= end && q[0] == L'\\' && q[1] == L']') {
                        shape = LG_SHAPE_TRAPEZOID;
                        found = 1;
                        break;
                    }
                    if (xp_wcsnicmp(q, close_tok, close_len) == 0) {
                        found = 1;
                        break;
                    }
                    /* Unquoted arrow operator before closing delimiter indicates missing close bracket */
                    if ((q + 3 <= end && (
                            (q[0] == L'-' && q[1] == L'-' && (q[2] == L'>' || q[2] == L'-')) ||
                            (q[0] == L'=' && q[1] == L'=' && (q[2] == L'>' || q[2] == L'=')) ||
                            (q[0] == L'-' && q[1] == L'.' && q[2] == L'-') ||
                            (q[0] == L'<' && q[1] == L'-' && q[2] == L'-')))) {
                        break;
                    }
                }
                q++;
            }
            if (!found) {
                WCHAR emsg[96];
                xp_wcscpy_s(emsg, 96, L"Missing closing delimiter ");
                xp_wcscat_s(emsg, 96, close_tok);
                diag_set_error(sc, line_no, (int)(p - line_start) + 1, emsg);
                return -2;
            }
            {
                const WCHAR* ts;
                size_t tl;
                XpWBuf norm;
                trim_wstr(ls, (size_t)(q - ls), &ts, &tl);
                xp_wbuf_init(&norm);
                diag_normalize_label(ts, tl, &norm);
                if (norm.len > 0) {
                    size_t copy = norm.len < FC_LABEL_MAX - 1 ? norm.len : FC_LABEL_MAX - 1;
                    memcpy(fc->nodes[idx].label, norm.data, copy * sizeof(WCHAR));
                    fc->nodes[idx].label[copy] = 0;
                }
                xp_wbuf_free(&norm);
                fc->nodes[idx].shape = shape;
                fc->nodes[idx].has_explicit_shape = 1;
            }
            p = q + close_len;
        }
    }

    /* Optional :::className inline class attachment */
    if (p + 3 < end && p[0] == L':' && p[1] == L':' && p[2] == L':') {
        const WCHAR* cs;
        size_t cl;
        p += 3;
        cs = p;
        while (p < end && is_id_ch(*p)) p++;
        cl = (size_t)(p - cs);
        if (cl > 0) {
            size_t copy = cl < FC_ID_MAX - 1 ? cl : FC_ID_MAX - 1;
            memcpy(fc->nodes[idx].cls_name, cs, copy * sizeof(WCHAR));
            fc->nodes[idx].cls_name[copy] = 0;
        }
    }

    *pp = p;
    return idx;
}

/* Parse edge operator (returns 1 if an edge operator was matched) */
static int fc_parse_edge_op(const WCHAR** pp, const WCHAR* end,
                            DiagDashStyle* out_dash, int* out_w,
                            FcEndMark* out_smark, FcEndMark* out_emark,
                            WCHAR out_lbl[128]) {
    const WCHAR* p = *pp;
    const WCHAR* save = p;
    DiagDashStyle dash = DDASH_SOLID;
    int sw = 2;
    FcEndMark sm = FC_END_NONE, em = FC_END_NONE;
    out_lbl[0] = 0;

    skip_ws(&p, end);
    if (p >= end) return 0;

    /* Optional start marker: <, o, x */
    if (*p == L'<') { sm = FC_END_ARROW; p++; }
    else if (*p == L'o' && p + 1 < end && (p[1] == L'-' || p[1] == L'=')) { sm = FC_END_CIRCLE; p++; }
    else if (*p == L'x' && p + 1 < end && (p[1] == L'-' || p[1] == L'=')) { sm = FC_END_CROSS; p++; }

    if (p + 1 >= end) { *pp = save; return 0; }

    /* Case 1: Dotted/dashed: -.->, -.-, -. label .-> */
    if (p[0] == L'-' && p[1] == L'.') {
        dash = DDASH_DASHED;
        p += 2;
        while (p < end && (*p == L'-' || *p == L'.')) p++;
        if (p < end && *p == L'>') { em = FC_END_ARROW; p++; }
        else if (p < end && *p == L'o') { em = FC_END_CIRCLE; p++; }
        else if (p < end && *p == L'x') { em = FC_END_CROSS; p++; }
        else if (p < end && *p == L' ') {
            /* Inline dotted label: -. text .-> */
            const WCHAR* ls = p + 1;
            const WCHAR* q = ls;
            while (q + 2 < end) {
                if (q[0] == L'.' && q[1] == L'-' && (q[2] == L'>' || q[2] == L'.')) {
                    const WCHAR* ts; size_t tl;
                    trim_wstr(ls, (size_t)(q - ls), &ts, &tl);
                    if (tl > 0) {
                        size_t c = tl < 127 ? tl : 127;
                        memcpy(out_lbl, ts, c * sizeof(WCHAR));
                        out_lbl[c] = 0;
                    }
                    p = q + 2;
                    if (p < end && *p == L'>') { em = FC_END_ARROW; p++; }
                    else if (p < end && *p == L'.') { p++; }
                    break;
                }
                q++;
            }
        }
    }
    /* Case 2: Thick: ==>, ===, == label ==> */
    else if (p[0] == L'=' && p[1] == L'=') {
        sw = 3;
        p += 2;
        while (p < end && *p == L'=') p++;
        if (p < end && *p == L'>') { em = FC_END_ARROW; p++; }
        else if (p < end && *p == L' ') {
            const WCHAR* ls = p + 1;
            const WCHAR* q = ls;
            while (q + 2 < end) {
                if (q[0] == L'=' && q[1] == L'=') {
                    const WCHAR* ts; size_t tl;
                    trim_wstr(ls, (size_t)(q - ls), &ts, &tl);
                    if (tl > 0) {
                        size_t c = tl < 127 ? tl : 127;
                        memcpy(out_lbl, ts, c * sizeof(WCHAR));
                        out_lbl[c] = 0;
                    }
                    p = q + 2;
                    while (p < end && *p == L'=') p++;
                    if (p < end && *p == L'>') { em = FC_END_ARROW; p++; }
                    break;
                }
                q++;
            }
        }
    }
    /* Case 3: Solid: -->, ---, --o, --x, -- label --> */
    else if (p[0] == L'-' && p[1] == L'-') {
        p += 2;
        while (p < end && *p == L'-') p++;
        if (p < end && *p == L'>') { em = FC_END_ARROW; p++; }
        else if (p < end && *p == L'o') { em = FC_END_CIRCLE; p++; }
        else if (p < end && *p == L'x') { em = FC_END_CROSS; p++; }
        else if (p < end && *p == L' ' && sm == FC_END_NONE) {
            /* Check for inline text: -- text --> or -- text --- */
            const WCHAR* ls = p + 1;
            const WCHAR* q = ls;
            int matched_inline = 0;
            while (q + 2 <= end) {
                if (q[0] == L'-' && q[1] == L'-') {
                    const WCHAR* ts; size_t tl;
                    trim_wstr(ls, (size_t)(q - ls), &ts, &tl);
                    if (tl > 0) {
                        size_t c = tl < 127 ? tl : 127;
                        memcpy(out_lbl, ts, c * sizeof(WCHAR));
                        out_lbl[c] = 0;
                    }
                    p = q + 2;
                    while (p < end && *p == L'-') p++;
                    if (p < end && *p == L'>') { em = FC_END_ARROW; p++; }
                    matched_inline = 1;
                    break;
                }
                q++;
            }
            if (!matched_inline) {
                /* Plain '---' link with no inline label; keep p right after dashes */
            }
        }
    } else {
        *pp = save;
        return 0;
    }

    /* Optional pipe label: |label| */
    skip_ws(&p, end);
    if (p < end && *p == L'|') {
        const WCHAR* ls = p + 1;
        const WCHAR* q = ls;
        while (q < end && *q != L'|') q++;
        if (q < end && *q == L'|') {
            const WCHAR* ts; size_t tl;
            XpWBuf norm;
            trim_wstr(ls, (size_t)(q - ls), &ts, &tl);
            xp_wbuf_init(&norm);
            diag_normalize_label(ts, tl, &norm);
            if (norm.len > 0) {
                size_t c = norm.len < 127 ? norm.len : 127;
                memcpy(out_lbl, norm.data, c * sizeof(WCHAR));
                out_lbl[c] = 0;
            }
            xp_wbuf_free(&norm);
            p = q + 1;
        }
    }

    *out_dash  = dash;
    *out_w     = sw;
    *out_smark = sm;
    *out_emark = em;
    *pp = p;
    return 1;
}

static void fc_emit_node_shape(DiagScene* sc, const LgNode* ln, COLORREF fill,
                               COLORREF stroke, int sw, DiagDashStyle dash) {
    int x = ln->x, y = ln->y, w = ln->w, h = ln->h;
    switch (ln->shape) {
        case LG_SHAPE_ROUND:
            diag_cmd_round_rect(sc, x, y, w, h, 8, 1, fill, 1, stroke, sw, dash);
            break;
        case LG_SHAPE_STADIUM:
            diag_cmd_round_rect(sc, x, y, w, h, h / 2, 1, fill, 1, stroke, sw, dash);
            break;
        case LG_SHAPE_DIAMOND: {
            DiagPoint pts[4];
            pts[0].x = x + w / 2; pts[0].y = y;
            pts[1].x = x + w;     pts[1].y = y + h / 2;
            pts[2].x = x + w / 2; pts[2].y = y + h;
            pts[3].x = x;         pts[3].y = y + h / 2;
            diag_cmd_polygon(sc, pts, 4, 1, fill, 1, stroke, sw, dash);
            break;
        }
        case LG_SHAPE_CIRCLE:
            diag_cmd_ellipse(sc, x, y, w, h, 1, fill, 1, stroke, sw, dash);
            break;
        case LG_SHAPE_DOUBLE_CIRCLE:
            diag_cmd_ellipse(sc, x, y, w, h, 1, fill, 1, stroke, sw, dash);
            diag_cmd_ellipse(sc, x + 5, y + 5, w - 10, h - 10, 0, 0, 1, stroke, sw, dash);
            break;
        case LG_SHAPE_CYLINDER: {
            int cap_h = 12;
            if (cap_h * 3 > h) cap_h = h / 3;
            diag_cmd_ellipse(sc, x, y + h - cap_h, w, cap_h, 1, fill, 1, stroke, sw, dash);
            diag_cmd_rect(sc, x, y + cap_h / 2, w, h - cap_h, 1, fill, 0, 0, 0, DDASH_SOLID);
            diag_cmd_line(sc, x, y + cap_h / 2, x, y + h - cap_h / 2, stroke, sw, dash);
            diag_cmd_line(sc, x + w, y + cap_h / 2, x + w, y + h - cap_h / 2, stroke, sw, dash);
            diag_cmd_ellipse(sc, x, y, w, cap_h, 1, fill, 1, stroke, sw, dash);
            break;
        }
        case LG_SHAPE_HEXAGON: {
            int cut = h / 3;
            DiagPoint pts[6];
            if (cut > w / 4) cut = w / 4;
            pts[0].x = x + cut;     pts[0].y = y;
            pts[1].x = x + w - cut; pts[1].y = y;
            pts[2].x = x + w;       pts[2].y = y + h / 2;
            pts[3].x = x + w - cut; pts[3].y = y + h;
            pts[4].x = x + cut;     pts[4].y = y + h;
            pts[5].x = x;           pts[5].y = y + h / 2;
            diag_cmd_polygon(sc, pts, 6, 1, fill, 1, stroke, sw, dash);
            break;
        }
        case LG_SHAPE_PARALLELOGRAM: {
            int sk = h / 3;
            DiagPoint pts[4];
            if (sk > w / 4) sk = w / 4;
            pts[0].x = x + sk;     pts[0].y = y;
            pts[1].x = x + w;      pts[1].y = y;
            pts[2].x = x + w - sk; pts[2].y = y + h;
            pts[3].x = x;          pts[3].y = y + h;
            diag_cmd_polygon(sc, pts, 4, 1, fill, 1, stroke, sw, dash);
            break;
        }
        case LG_SHAPE_TRAPEZOID: {
            int sk = h / 3;
            DiagPoint pts[4];
            if (sk > w / 4) sk = w / 4;
            pts[0].x = x + sk;     pts[0].y = y;
            pts[1].x = x + w - sk; pts[1].y = y;
            pts[2].x = x + w;      pts[2].y = y + h;
            pts[3].x = x;          pts[3].y = y + h;
            diag_cmd_polygon(sc, pts, 4, 1, fill, 1, stroke, sw, dash);
            break;
        }
        case LG_SHAPE_SUBROUTINE:
            diag_cmd_rect(sc, x, y, w, h, 1, fill, 1, stroke, sw, dash);
            diag_cmd_line(sc, x + 9, y, x + 9, y + h, stroke, sw, dash);
            diag_cmd_line(sc, x + w - 9, y, x + w - 9, y + h, stroke, sw, dash);
            break;
        case LG_SHAPE_ASYM: {
            int notch = h / 3;
            DiagPoint pts[5];
            pts[0].x = x;         pts[0].y = y;
            pts[1].x = x + w;     pts[1].y = y;
            pts[2].x = x + w;     pts[2].y = y + h;
            pts[3].x = x;         pts[3].y = y + h;
            pts[4].x = x + notch; pts[4].y = y + h / 2;
            diag_cmd_polygon(sc, pts, 5, 1, fill, 1, stroke, sw, dash);
            break;
        }
        default:
            diag_cmd_round_rect(sc, x, y, w, h, 5, 1, fill, 1, stroke, sw, dash);
            break;
    }
}

void diagram_build_flowchart(DiagScene* sc, const WCHAR* src, size_t len,
                             const DiagTheme* dth, const DiagMeasurer* meas) {
    FcCtx* fc = (FcCtx*)xp_calloc(1, sizeof(FcCtx));
    LgGraph lg;
    const WCHAR* p = src;
    const WCHAR* end = src + len;
    int line_no = 0;
    int header_seen = 0;
    int i;

    if (!fc) return;
    fc->dir = LG_DIR_TD;

    while (p < end && !sc->has_error) {
        const WCHAR* ls = p;
        const WCHAR* le;
        line_no++;
        while (p < end && *p != L'\n') p++;
        le = p;
        if (p < end && *p == L'\n') p++;
        while (le > ls && (le[-1] == L'\r' || le[-1] == L' ' || le[-1] == L'\t' || le[-1] == L';')) le--;
        while (ls < le && (*ls == L' ' || *ls == L'\t')) ls++;
        if (ls >= le) continue;
        if (ls + 1 < le && ls[0] == L'%' && ls[1] == L'%') continue;

        /* Header line: flowchart TD / graph LR */
        if (!header_seen &&
            ((le - ls >= 9 && xp_wcsnicmp(ls, L"flowchart", 9) == 0) ||
             (le - ls >= 5 && xp_wcsnicmp(ls, L"graph", 5) == 0))) {
            const WCHAR* q = ls + ((ls[0] == L'f' || ls[0] == L'F') ? 9 : 5);
            skip_ws(&q, le);
            if (q + 2 <= le) {
                if (xp_wcsnicmp(q, L"LR", 2) == 0) fc->dir = LG_DIR_LR;
                else if (xp_wcsnicmp(q, L"RL", 2) == 0) fc->dir = LG_DIR_RL;
                else if (xp_wcsnicmp(q, L"BT", 2) == 0) fc->dir = LG_DIR_BT;
                else fc->dir = LG_DIR_TD;
            }
            header_seen = 1;
            continue;
        }
        header_seen = 1;

        /* direction LR / TD inside subgraph or top-level */
        if (le - ls >= 9 && xp_wcsnicmp(ls, L"direction", 9) == 0 && (ls[9] == L' ' || ls[9] == L'\t')) {
            const WCHAR* q = ls + 9;
            skip_ws(&q, le);
            if (fc->sub_sp == 0 && q + 2 <= le) {
                if (xp_wcsnicmp(q, L"LR", 2) == 0) fc->dir = LG_DIR_LR;
                else if (xp_wcsnicmp(q, L"RL", 2) == 0) fc->dir = LG_DIR_RL;
                else if (xp_wcsnicmp(q, L"BT", 2) == 0) fc->dir = LG_DIR_BT;
                else fc->dir = LG_DIR_TD;
            }
            continue;
        }

        /* subgraph id [Title] */
        if (le - ls >= 8 && xp_wcsnicmp(ls, L"subgraph", 8) == 0 && (le - ls == 8 || ls[8] == L' ' || ls[8] == L'\t')) {
            if (fc->sub_count < FC_MAX_SUBS && fc->sub_sp < 16) {
                int sid = fc->sub_count++;
                const WCHAR* q = ls + 8;
                const WCHAR* ts; size_t tl;
                memset(&fc->subs[sid], 0, sizeof(FcSubgraph));
                fc->subs[sid].parent_id = (fc->sub_sp > 0) ? fc->sub_stack[fc->sub_sp - 1] : -1;
                skip_ws(&q, le);
                /* Check for `id [Title]` pattern */
                {
                    const WCHAR* brk = q;
                    while (brk < le && *brk != L'[') brk++;
                    if (brk < le && *brk == L'[' && le[-1] == L']') {
                        trim_wstr(brk + 1, (size_t)((le - 1) - (brk + 1)), &ts, &tl);
                        if (tl > 0) {
                            size_t c = tl < 127 ? tl : 127;
                            memcpy(fc->subs[sid].title, ts, c * sizeof(WCHAR));
                            fc->subs[sid].title[c] = 0;
                        }
                    } else {
                        trim_wstr(q, (size_t)(le - q), &ts, &tl);
                        if (tl > 0) {
                            size_t c = tl < 127 ? tl : 127;
                            memcpy(fc->subs[sid].title, ts, c * sizeof(WCHAR));
                            fc->subs[sid].title[c] = 0;
                        }
                    }
                }
                fc->sub_stack[fc->sub_sp++] = sid;
            }
            continue;
        }

        /* end */
        if (le - ls == 3 && xp_wcsnicmp(ls, L"end", 3) == 0) {
            if (fc->sub_sp > 0) fc->sub_sp--;
            continue;
        }

        /* style nodeId fill:#...,stroke:... */
        if (le - ls > 6 && xp_wcsnicmp(ls, L"style ", 6) == 0) {
            const WCHAR* q = ls + 6;
            const WCHAR* ns; size_t nl;
            skip_ws(&q, le);
            ns = q;
            while (q < le && *q != L' ' && *q != L'\t') q++;
            nl = (size_t)(q - ns);
            if (nl > 0) {
                int idx = fc_find_or_add_node(fc, ns, nl);
                if (idx >= 0) parse_style_props(q, (size_t)(le - q), &fc->nodes[idx].style);
            }
            continue;
        }

        /* classDef clsName fill:#...,stroke:... */
        if (le - ls > 9 && xp_wcsnicmp(ls, L"classDef ", 9) == 0) {
            if (fc->class_count < FC_MAX_CLASSES) {
                const WCHAR* q = ls + 9;
                const WCHAR* ns; size_t nl;
                skip_ws(&q, le);
                ns = q;
                while (q < le && *q != L' ' && *q != L'\t') q++;
                nl = (size_t)(q - ns);
                if (nl > 0) {
                    FcClassDef* cd = &fc->classes[fc->class_count++];
                    size_t c = nl < FC_ID_MAX - 1 ? nl : FC_ID_MAX - 1;
                    memset(cd, 0, sizeof(*cd));
                    memcpy(cd->name, ns, c * sizeof(WCHAR));
                    cd->name[c] = 0;
                    parse_style_props(q, (size_t)(le - q), &cd->st);
                }
            }
            continue;
        }

        /* class node1,node2 clsName */
        if (le - ls > 6 && xp_wcsnicmp(ls, L"class ", 6) == 0) {
            const WCHAR* q = ls + 6;
            const WCHAR* ns; const WCHAR* ne; const WCHAR* cs; size_t cl;
            skip_ws(&q, le);
            ns = q;
            while (q < le && *q != L' ' && *q != L'\t') q++;
            ne = q;
            skip_ws(&q, le);
            cs = q;
            while (q < le && *q != L' ' && *q != L'\t' && *q != L';') q++;
            cl = (size_t)(q - cs);
            if (cl > 0) {
                const WCHAR* a = ns;
                while (a < ne) {
                    const WCHAR* cm = a;
                    while (cm < ne && *cm != L',') cm++;
                    if (cm > a) {
                        int idx = fc_find_or_add_node(fc, a, (size_t)(cm - a));
                        if (idx >= 0) {
                            size_t c = cl < FC_ID_MAX - 1 ? cl : FC_ID_MAX - 1;
                            memcpy(fc->nodes[idx].cls_name, cs, c * sizeof(WCHAR));
                            fc->nodes[idx].cls_name[c] = 0;
                        }
                    }
                    a = (cm < ne) ? (cm + 1) : ne;
                }
            }
            continue;
        }

        /* Skip click / linkStyle directives cleanly */
        if ((le - ls > 6 && xp_wcsnicmp(ls, L"click ", 6) == 0) ||
            (le - ls > 10 && xp_wcsnicmp(ls, L"linkStyle ", 10) == 0)) {
            continue;
        }

        /* Node / Edge statement (supports A & B --> C --> D chaining!) */
        {
            const WCHAR* q = ls;
            int lhs[16];
            int lhs_cnt = 0;

            while (q < le && lhs_cnt < 16) {
                int nidx = fc_parse_node_ref(fc, sc, line_no, ls, &q, le);
                if (nidx == -2) break;
                if (nidx < 0) break;
                lhs[lhs_cnt++] = nidx;
                skip_ws(&q, le);
                if (q < le && *q == L'&') { q++; continue; }
                break;
            }
            if (sc->has_error || lhs_cnt == 0) continue;

            while (q < le && !sc->has_error) {
                DiagDashStyle dash;
                int sw;
                FcEndMark sm, em;
                WCHAR elbl[128];
                int rhs[16];
                int rhs_cnt = 0;
                int a, b;

                if (!fc_parse_edge_op(&q, le, &dash, &sw, &sm, &em, elbl)) break;
                while (q < le && rhs_cnt < 16) {
                    int nidx = fc_parse_node_ref(fc, sc, line_no, ls, &q, le);
                    if (nidx == -2) break;
                    if (nidx < 0) break;
                    rhs[rhs_cnt++] = nidx;
                    skip_ws(&q, le);
                    if (q < le && *q == L'&') { q++; continue; }
                    break;
                }
                if (sc->has_error || rhs_cnt == 0) break;

                for (a = 0; a < lhs_cnt; a++) {
                    for (b = 0; b < rhs_cnt; b++) {
                        if (fc->edge_count < FC_MAX_EDGES) {
                            FcEdge* e = &fc->edges[fc->edge_count++];
                            e->from       = lhs[a];
                            e->to         = rhs[b];
                            e->dash       = dash;
                            e->stroke_w   = sw;
                            e->start_mark = sm;
                            e->end_mark   = em;
                            xp_wcscpy_s(e->label, 128, elbl);
                        }
                    }
                }
                /* Chain: RHS becomes next LHS */
                lhs_cnt = rhs_cnt;
                for (a = 0; a < rhs_cnt; a++) lhs[a] = rhs[a];
            }
        }
    }

    if (sc->has_error) { xp_free(fc); return; }
    if (fc->node_count == 0) {
        diag_set_error(sc, 1, 1, L"No flowchart nodes found.");
        xp_free(fc);
        return;
    }

    /* Resolve classDef styles into nodes (explicit style overrides classDef) */
    for (i = 0; i < fc->node_count; i++) {
        if (fc->nodes[i].cls_name[0]) {
            int c;
            for (c = 0; c < fc->class_count; c++) {
                if (xp_wcscmp(fc->classes[c].name, fc->nodes[i].cls_name) == 0) {
                    const FcStyle* cs = &fc->classes[c].st;
                    FcStyle* ns = &fc->nodes[i].style;
                    if (!ns->has_fill && cs->has_fill) { ns->has_fill = 1; ns->fill = cs->fill; }
                    if (!ns->has_stroke && cs->has_stroke) { ns->has_stroke = 1; ns->stroke = cs->stroke; }
                    if (!ns->has_color && cs->has_color) { ns->has_color = 1; ns->color = cs->color; }
                    if (!ns->stroke_w && cs->stroke_w) ns->stroke_w = cs->stroke_w;
                    if (!ns->dashed && cs->dashed) ns->dashed = cs->dashed;
                    break;
                }
            }
        }
    }

    /* Build Sugiyama graph with exact wrapped text node dimensions */
    lg_init(&lg, fc->dir);
    for (i = 0; i < fc->sub_count; i++) {
        int th = fc->subs[i].title[0] ? 28 : 10;
        lg_add_cluster(&lg, fc->subs[i].parent_id, th, 18);
    }

    for (i = 0; i < fc->node_count; i++) {
        DiagWrapLine wl[16];
        int tw = 0, th = 0;
        int nw, nh;
        diag_wrap_text(meas, fc->nodes[i].label, xp_wcslen(fc->nodes[i].label),
                       13, 0, 190, wl, 16, &tw, &th);
        nw = tw + 30;
        nh = th + 18;
        if (nw < 76) nw = 76;
        if (nh < 38) nh = 38;

        if (fc->nodes[i].shape == LG_SHAPE_DIAMOND) {
            nw = tw + 56;
            nh = th + 38;
            if (nw < 96) nw = 96;
            if (nh < 64) nh = 64;
        } else if (fc->nodes[i].shape == LG_SHAPE_CIRCLE || fc->nodes[i].shape == LG_SHAPE_DOUBLE_CIRCLE) {
            int d = (nw > nh ? nw : nh) + 14;
            if (d < 56) d = 56;
            nw = d; nh = d;
        } else if (fc->nodes[i].shape == LG_SHAPE_CYLINDER) {
            nh += 18;
        } else if (fc->nodes[i].shape == LG_SHAPE_HEXAGON || fc->nodes[i].shape == LG_SHAPE_PARALLELOGRAM ||
                   fc->nodes[i].shape == LG_SHAPE_TRAPEZOID || fc->nodes[i].shape == LG_SHAPE_SUBROUTINE) {
            nw += 22;
        }
        lg_add_node(&lg, nw, nh, fc->nodes[i].sub_id, fc->nodes[i].shape);
    }

    for (i = 0; i < fc->edge_count; i++) {
        int lw = 0, lh = 0;
        if (fc->edges[i].label[0]) {
            diag_measure_text(meas, fc->edges[i].label, xp_wcslen(fc->edges[i].label), 12, 0, 0, &lw, &lh);
            lw += 12; lh += 6;
        }
        lg_add_edge(&lg, fc->edges[i].from, fc->edges[i].to, lw, lh);
    }

    lg_layout(&lg);
    sc->width  = lg.total_w;
    sc->height = lg.total_h;

    /* 1. Emit subgraph cluster boxes (outer to inner) */
    for (i = 0; i < lg.cluster_count; i++) {
        const LgCluster* cl = &lg.clusters[i];
        if (!cl->has_bounds) continue;
        diag_cmd_round_rect(sc, cl->x, cl->y, cl->w, cl->h, 8,
                            1, dth->cluster_fill, 1, dth->cluster_stroke, 1, DDASH_DASHED);
        if (fc->subs[i].title[0]) {
            diag_cmd_text(sc, cl->x + 10, cl->y + 5, cl->w - 20, 20,
                          fc->subs[i].title, xp_wcslen(fc->subs[i].title),
                          dth->text_muted, 12, 1, 0, DALIGN_LEFT, DVALIGN_MIDDLE);
        }
    }

    /* 2. Emit edges + arrowheads + edge labels */
    for (i = 0; i < lg.edge_count; i++) {
        const LgEdge* le = &lg.edges[i];
        const FcEdge* fe = &fc->edges[i];
        int rc = le->route_count;
        if (rc < 2) continue;

        if (rc == 3) {
            /* Smooth quadratic->cubic Bezier curve through routing control point */
            int x0 = le->route[0].x, y0 = le->route[0].y;
            int mx = le->route[1].x, my = le->route[1].y;
            int x3 = le->route[2].x, y3 = le->route[2].y;
            int cx1 = x0 + (mx - x0) * 2 / 3;
            int cy1 = y0 + (my - y0) * 2 / 3;
            int cx2 = x3 + (mx - x3) * 2 / 3;
            int cy2 = y3 + (my - y3) * 2 / 3;
            diag_cmd_bezier(sc, x0, y0, cx1, cy1, cx2, cy2, x3, y3,
                            dth->edge_col, fe->stroke_w, fe->dash);
        } else {
            diag_cmd_polyline(sc, le->route, (uint32_t)rc, dth->edge_col, fe->stroke_w, fe->dash);
        }

        if (fe->end_mark == FC_END_ARROW) {
            diag_emit_arrowhead(sc, le->route[rc - 2].x, le->route[rc - 2].y,
                                le->route[rc - 1].x, le->route[rc - 1].y,
                                dth->edge_col, 9 + fe->stroke_w, 1);
        } else if (fe->end_mark == FC_END_CIRCLE) {
            diag_emit_circle_head(sc, le->route[rc - 1].x, le->route[rc - 1].y, 4, dth->edge_col, dth->edge_col);
        } else if (fe->end_mark == FC_END_CROSS) {
            diag_emit_cross_head(sc, le->route[rc - 1].x, le->route[rc - 1].y, 5, dth->edge_col);
        }

        if (fe->start_mark == FC_END_ARROW) {
            diag_emit_arrowhead(sc, le->route[1].x, le->route[1].y,
                                le->route[0].x, le->route[0].y,
                                dth->edge_col, 9 + fe->stroke_w, 1);
        } else if (fe->start_mark == FC_END_CIRCLE) {
            diag_emit_circle_head(sc, le->route[0].x, le->route[0].y, 4, dth->edge_col, dth->edge_col);
        } else if (fe->start_mark == FC_END_CROSS) {
            diag_emit_cross_head(sc, le->route[0].x, le->route[0].y, 5, dth->edge_col);
        }

        if (fe->label[0]) {
            int lw = le->label_w > 24 ? le->label_w : 32;
            int lh = le->label_h > 16 ? le->label_h : 20;
            int lx = le->label_x - lw / 2;
            int ly = le->label_y - lh / 2;
            diag_cmd_round_rect(sc, lx, ly, lw, lh, 6, 1, dth->edge_label_bg, 1, dth->border, 1, DDASH_SOLID);
            diag_cmd_text(sc, lx + 2, ly, lw - 4, lh,
                          fe->label, xp_wcslen(fe->label),
                          dth->text, 12, 0, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
        }
    }

    /* 3. Emit nodes + wrapped labels */
    for (i = 0; i < lg.node_count; i++) {
        const LgNode* ln = &lg.nodes[i];
        const FcNode* fn = &fc->nodes[i];
        COLORREF fill   = (ln->shape == LG_SHAPE_DIAMOND) ? dth->decision_fill : dth->node_fill;
        COLORREF stroke = (ln->shape == LG_SHAPE_DIAMOND) ? dth->decision_stroke : dth->node_stroke;
        COLORREF tcol   = dth->node_text;
        int sw = fn->style.stroke_w > 0 ? fn->style.stroke_w : 2;
        DiagDashStyle dash = fn->style.dashed ? DDASH_DASHED : DDASH_SOLID;
        int pad_x = (ln->shape == LG_SHAPE_DIAMOND) ? 20 : 10;
        int pad_y = (ln->shape == LG_SHAPE_CYLINDER) ? 14 : 6;

        if (fn->style.has_fill)   fill = fn->style.fill;
        if (fn->style.has_stroke) stroke = fn->style.stroke;
        if (fn->style.has_color)  tcol = fn->style.color;

        fc_emit_node_shape(sc, ln, fill, stroke, sw, dash);
        diag_emit_wrapped_text(sc, meas, fn->label, xp_wcslen(fn->label),
                               ln->x + pad_x, ln->y + pad_y,
                               ln->w - pad_x * 2, ln->h - pad_y * 2,
                               tcol, 13, 0, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
    }

    lg_free(&lg);
    xp_free(fc);
}
