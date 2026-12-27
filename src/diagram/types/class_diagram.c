#include "../diagram.h"
#include "../algorithms/layered.h"

/* =========================================================================
 * Mermaid UML Class Diagram Compiler (Pure C, Zero-CRT)
 * Supports:
 *  - class Name { ... } blocks & `Name : member` syntax
 *  - Visibility markers (+, -, #, ~), attributes vs methods compartments
 *  - Stereotypes <<interface>>, <<abstract>>, <<enumeration>>, <<service>>
 *  - Generics (~T~ -> <T>)
 *  - Relations: <|--, <|.., *--, o--, -->, ..>, --, .. (and reversed!)
 *  - Multiplicity labels ("1", "*"), relationship labels (: label)
 *  - Namespaces (`namespace Foo { ... }`), Sugiyama layered layout
 * ========================================================================= */

#define CD_MAX_CLASSES 64
#define CD_MAX_MEMBERS 32
#define CD_MAX_RELS    160
#define CD_MAX_NS      16

typedef struct CdClass {
    WCHAR name[64];
    WCHAR stereo[48];
    WCHAR attrs[CD_MAX_MEMBERS][96];
    int   attr_count;
    WCHAR methods[CD_MAX_MEMBERS][96];
    int   method_count;
    int   ns_id;
    int   hdr_h;
    int   attr_h;
    int   meth_h;
} CdClass;

typedef enum CdMark {
    CD_MARK_NONE = 0,
    CD_MARK_INHERIT,     /* hollow triangle */
    CD_MARK_COMP,        /* filled diamond */
    CD_MARK_AGG,         /* hollow diamond */
    CD_MARK_ARROW        /* open arrow */
} CdMark;

typedef struct CdRel {
    int           from;
    int           to;
    CdMark        left_mark;
    CdMark        right_mark;
    DiagDashStyle dash;
    WCHAR         mult_l[24];
    WCHAR         mult_r[24];
    WCHAR         label[96];
} CdRel;

typedef struct CdNs {
    WCHAR name[64];
} CdNs;

typedef struct CdCtx {
    LgDir   dir;
    CdClass classes[CD_MAX_CLASSES];
    int     class_count;
    CdRel   rels[CD_MAX_RELS];
    int     rel_count;
    CdNs    ns[CD_MAX_NS];
    int     ns_count;
} CdCtx;

static void cd_trim(const WCHAR* s, size_t len, const WCHAR** os, size_t* ol) {
    while (len > 0 && (*s == L' ' || *s == L'\t')) { s++; len--; }
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t')) len--;
    *os = s; *ol = len;
}

static void cd_format_generics(const WCHAR* src, size_t len, WCHAR* dst, size_t cap) {
    size_t i, o = 0;
    int open = 0;
    for (i = 0; i < len && o + 1 < cap; i++) {
        if (src[i] == L'~') {
            dst[o++] = open ? L'>' : L'<';
            open = !open;
        } else {
            dst[o++] = src[i];
        }
    }
    dst[o] = 0;
}

static size_t cd_base_name_len(const WCHAR* s) {
    size_t i = 0;
    while (s[i] && s[i] != L'<') i++;
    return i;
}

static int cd_find_or_add(CdCtx* ctx, const WCHAR* name, size_t len, int cur_ns) {
    int i;
    WCHAR buf[64];
    const WCHAR* ts; size_t tl, blen;
    cd_trim(name, len, &ts, &tl);
    if (tl == 0) return -1;
    cd_format_generics(ts, tl, buf, 64);
    blen = cd_base_name_len(buf);

    for (i = 0; i < ctx->class_count; i++) {
        size_t elen = cd_base_name_len(ctx->classes[i].name);
        if (xp_wcscmp(ctx->classes[i].name, buf) == 0 ||
            (blen > 0 && blen == elen && xp_wcsnicmp(ctx->classes[i].name, buf, blen) == 0)) {
            /* Keep the richer generic display name (e.g. Repository<T>) if one has <...> */
            if (buf[blen] == L'<' && ctx->classes[i].name[elen] != L'<') {
                xp_wcscpy_s(ctx->classes[i].name, 64, buf);
            }
            if (cur_ns >= 0 && ctx->classes[i].ns_id < 0) ctx->classes[i].ns_id = cur_ns;
            return i;
        }
    }
    if (ctx->class_count >= CD_MAX_CLASSES) return -1;
    i = ctx->class_count++;
    memset(&ctx->classes[i], 0, sizeof(CdClass));
    xp_wcscpy_s(ctx->classes[i].name, 64, buf);
    ctx->classes[i].ns_id = cur_ns;
    return i;
}

static void cd_add_member(CdClass* cl, const WCHAR* s, size_t len) {
    const WCHAR* ts; size_t tl;
    WCHAR fmt[96];
    int is_method = 0;
    size_t i;
    cd_trim(s, len, &ts, &tl);
    if (tl == 0) return;

    /* Stereotype line inside class body: <<interface>> */
    if (tl >= 4 && ts[0] == L'<' && ts[1] == L'<' && ts[tl - 2] == L'>' && ts[tl - 1] == L'>') {
        size_t c = tl < 47 ? tl : 47;
        memcpy(cl->stereo, ts, c * sizeof(WCHAR));
        cl->stereo[c] = 0;
        return;
    }

    cd_format_generics(ts, tl, fmt, 96);
    for (i = 0; fmt[i]; i++) {
        if (fmt[i] == L'(') { is_method = 1; break; }
    }
    if (is_method) {
        if (cl->method_count < CD_MAX_MEMBERS) {
            xp_wcscpy_s(cl->methods[cl->method_count++], 96, fmt);
        }
    } else {
        if (cl->attr_count < CD_MAX_MEMBERS) {
            xp_wcscpy_s(cl->attrs[cl->attr_count++], 96, fmt);
        }
    }
}

static int parse_cd_rel_op(const WCHAR* p, size_t rem, CdMark* lm, CdMark* rm,
                           DiagDashStyle* dash, size_t* out_len) {
    size_t pos = 0;
    *lm = CD_MARK_NONE; *rm = CD_MARK_NONE; *dash = DDASH_SOLID;

    if (pos + 2 <= rem && p[pos] == L'<' && p[pos + 1] == L'|') { *lm = CD_MARK_INHERIT; pos += 2; }
    else if (pos < rem && p[pos] == L'<') { *lm = CD_MARK_ARROW; pos++; }
    else if (pos < rem && p[pos] == L'*') { *lm = CD_MARK_COMP; pos++; }
    else if (pos < rem && p[pos] == L'o') { *lm = CD_MARK_AGG; pos++; }

    if (pos + 2 <= rem && p[pos] == L'-' && p[pos + 1] == L'-') {
        *dash = DDASH_SOLID;
        while (pos < rem && p[pos] == L'-') pos++;
    } else if (pos + 2 <= rem && p[pos] == L'.' && p[pos + 1] == L'.') {
        *dash = DDASH_DASHED;
        while (pos < rem && p[pos] == L'.') pos++;
    } else {
        return 0;
    }

    if (pos + 2 <= rem && p[pos] == L'|' && p[pos + 1] == L'>') { *rm = CD_MARK_INHERIT; pos += 2; }
    else if (pos < rem && p[pos] == L'>') { *rm = CD_MARK_ARROW; pos++; }
    else if (pos < rem && p[pos] == L'*') { *rm = CD_MARK_COMP; pos++; }
    else if (pos < rem && p[pos] == L'o') { *rm = CD_MARK_AGG; pos++; }

    *out_len = pos;
    return 1;
}

static void extract_quoted(const WCHAR* s, size_t len, const WCHAR** out_id, size_t* out_id_len,
                           WCHAR out_q[24], int from_end) {
    const WCHAR* ts; size_t tl;
    out_q[0] = 0;
    cd_trim(s, len, &ts, &tl);
    if (from_end && tl >= 2 && ts[tl - 1] == L'"') {
        size_t q = tl - 1;
        while (q > 0 && ts[q - 1] != L'"') q--;
        if (q > 0 && ts[q - 1] == L'"') {
            size_t ql = (tl - 1) - q;
            size_t c = ql < 23 ? ql : 23;
            memcpy(out_q, ts + q, c * sizeof(WCHAR));
            out_q[c] = 0;
            cd_trim(ts, q - 1, out_id, out_id_len);
            return;
        }
    } else if (!from_end && tl >= 2 && ts[0] == L'"') {
        size_t q = 1;
        while (q < tl && ts[q] != L'"') q++;
        if (q < tl && ts[q] == L'"') {
            size_t ql = q - 1;
            size_t c = ql < 23 ? ql : 23;
            memcpy(out_q, ts + 1, c * sizeof(WCHAR));
            out_q[c] = 0;
            cd_trim(ts + q + 1, tl - (q + 1), out_id, out_id_len);
            return;
        }
    }
    *out_id = ts;
    *out_id_len = tl;
}

static void emit_cd_marker(DiagScene* sc, int fx, int fy, int tx, int ty,
                           CdMark mk, const DiagTheme* dth) {
    switch (mk) {
        case CD_MARK_INHERIT:
            diag_emit_arrowhead(sc, fx, fy, tx, ty, dth->edge_col, 11, 2);
            break;
        case CD_MARK_COMP:
            diag_emit_diamond_head(sc, fx, fy, tx, ty, dth->edge_col, dth->edge_col, 13);
            break;
        case CD_MARK_AGG:
            diag_emit_diamond_head(sc, fx, fy, tx, ty, dth->bg, dth->edge_col, 13);
            break;
        case CD_MARK_ARROW:
            diag_emit_arrowhead(sc, fx, fy, tx, ty, dth->edge_col, 9, 0);
            break;
        default: break;
    }
}

void diagram_build_class(DiagScene* sc, const WCHAR* src, size_t len,
                         const DiagTheme* dth, const DiagMeasurer* meas) {
    CdCtx* ctx = (CdCtx*)xp_calloc(1, sizeof(CdCtx));
    LgGraph lg;
    const WCHAR* p = src;
    const WCHAR* end = src + len;
    int cur_class = -1;
    int cur_ns = -1;
    int i, j;

    if (!ctx) return;
    ctx->dir = LG_DIR_TD;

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

        if (le - ls >= 12 && xp_wcsnicmp(ls, L"classDiagram", 12) == 0) continue;

        if (le - ls >= 9 && xp_wcsnicmp(ls, L"direction", 9) == 0 && (ls[9] == L' ' || ls[9] == L'\t')) {
            const WCHAR* q = ls + 9;
            while (q < le && (*q == L' ' || *q == L'\t')) q++;
            if (q + 2 <= le) {
                if (xp_wcsnicmp(q, L"LR", 2) == 0) ctx->dir = LG_DIR_LR;
                else if (xp_wcsnicmp(q, L"RL", 2) == 0) ctx->dir = LG_DIR_RL;
                else if (xp_wcsnicmp(q, L"BT", 2) == 0) ctx->dir = LG_DIR_BT;
                else ctx->dir = LG_DIR_TD;
            }
            continue;
        }

        if (le - ls == 1 && ls[0] == L'}') {
            if (cur_class >= 0) cur_class = -1;
            else if (cur_ns >= 0) cur_ns = -1;
            continue;
        }

        /* Inside class { ... } body */
        if (cur_class >= 0) {
            cd_add_member(&ctx->classes[cur_class], ls, (size_t)(le - ls));
            continue;
        }

        /* namespace Foo { */
        if (le - ls > 10 && xp_wcsnicmp(ls, L"namespace ", 10) == 0) {
            const WCHAR* q = ls + 10;
            const WCHAR* b = le;
            const WCHAR* ts; size_t tl;
            if (b > q && b[-1] == L'{') b--;
            cd_trim(q, (size_t)(b - q), &ts, &tl);
            if (ctx->ns_count < CD_MAX_NS) {
                cur_ns = ctx->ns_count++;
                size_t c = tl < 63 ? tl : 63;
                memcpy(ctx->ns[cur_ns].name, ts, c * sizeof(WCHAR));
                ctx->ns[cur_ns].name[c] = 0;
            }
            continue;
        }

        /* class Name { */
        if (le - ls > 6 && xp_wcsnicmp(ls, L"class ", 6) == 0) {
            const WCHAR* q = ls + 6;
            const WCHAR* b = le;
            int has_open = 0;
            if (b > q && b[-1] == L'{') { b--; has_open = 1; }
            {
                int ci = cd_find_or_add(ctx, q, (size_t)(b - q), cur_ns);
                if (has_open) cur_class = ci;
            }
            continue;
        }

        /* <<interface>> ClassName */
        if (le - ls > 5 && ls[0] == L'<' && ls[1] == L'<') {
            const WCHAR* close = ls + 2;
            while (close + 1 < le && !(close[0] == L'>' && close[1] == L'>')) close++;
            if (close + 2 <= le) {
                int ci = cd_find_or_add(ctx, close + 2, (size_t)(le - (close + 2)), cur_ns);
                if (ci >= 0) {
                    size_t sl = (size_t)((close + 2) - ls);
                    size_t c = sl < 47 ? sl : 47;
                    memcpy(ctx->classes[ci].stereo, ls, c * sizeof(WCHAR));
                    ctx->classes[ci].stereo[c] = 0;
                }
                continue;
            }
        }

        /* Skip notes gracefully */
        if (le - ls > 5 && xp_wcsnicmp(ls, L"note ", 5) == 0) continue;

        /* Relationship line: ClassA "1" *-- "*" ClassB : label */
        {
            const WCHAR* scan = ls;
            const WCHAR* col = ls;
            const WCHAR* rel_pos = NULL;
            CdMark lm = CD_MARK_NONE, rm = CD_MARK_NONE;
            DiagDashStyle dash = DDASH_SOLID;
            size_t rlen = 0;
            while (col < le && *col != L':') col++;
            while (scan < col) {
                if ((*scan == L'<' || *scan == L'*' || *scan == L'o' || *scan == L'-' || *scan == L'.') &&
                    (scan == ls || scan[-1] == L' ' || scan[-1] == L'"' || *scan == L'-' || *scan == L'.') &&
                    parse_cd_rel_op(scan, (size_t)(col - scan), &lm, &rm, &dash, &rlen)) {
                    rel_pos = scan;
                    break;
                }
                scan++;
            }
            if (rel_pos && rel_pos > ls && rel_pos + rlen < col) {
                const WCHAR* id1, *id2;
                size_t l1, l2;
                WCHAR ml[24], mr[24];
                int c1, c2;
                extract_quoted(ls, (size_t)(rel_pos - ls), &id1, &l1, ml, 1);
                extract_quoted(rel_pos + rlen, (size_t)(col - (rel_pos + rlen)), &id2, &l2, mr, 0);
                c1 = cd_find_or_add(ctx, id1, l1, cur_ns);
                c2 = cd_find_or_add(ctx, id2, l2, cur_ns);
                if (c1 >= 0 && c2 >= 0 && ctx->rel_count < CD_MAX_RELS) {
                    CdRel* rel = &ctx->rels[ctx->rel_count++];
                    rel->from       = c1;
                    rel->to         = c2;
                    rel->left_mark  = lm;
                    rel->right_mark = rm;
                    rel->dash       = dash;
                    xp_wcscpy_s(rel->mult_l, 24, ml);
                    xp_wcscpy_s(rel->mult_r, 24, mr);
                    if (col < le && *col == L':') {
                        const WCHAR* ts; size_t tl;
                        cd_trim(col + 1, (size_t)(le - (col + 1)), &ts, &tl);
                        if (tl > 0) {
                            size_t c = tl < 95 ? tl : 95;
                            memcpy(rel->label, ts, c * sizeof(WCHAR));
                            rel->label[c] = 0;
                        }
                    }
                }
                continue;
            }
        }

        /* Single-line member: ClassName : +int id */
        {
            const WCHAR* col = ls;
            while (col < le && *col != L':') col++;
            if (col > ls && col < le) {
                int ci = cd_find_or_add(ctx, ls, (size_t)(col - ls), cur_ns);
                if (ci >= 0) cd_add_member(&ctx->classes[ci], col + 1, (size_t)(le - (col + 1)));
            }
        }
    }

    if (ctx->class_count == 0) {
        diag_set_error(sc, 1, 1, L"No classes found in classDiagram.");
        xp_free(ctx);
        return;
    }

    /* Build Sugiyama graph */
    lg_init(&lg, ctx->dir);
    lg.rank_sep = 64;
    lg.node_sep = 40;
    for (i = 0; i < ctx->ns_count; i++) {
        lg_add_cluster(&lg, -1, 28, 20);
    }

    for (i = 0; i < ctx->class_count; i++) {
        CdClass* cl = &ctx->classes[i];
        int max_w = 110;
        int w = 0, h = 0;
        diag_measure_text(meas, cl->name, xp_wcslen(cl->name), 13, 1, 0, &w, &h);
        if (w + 28 > max_w) max_w = w + 28;
        if (cl->stereo[0]) {
            diag_measure_text(meas, cl->stereo, xp_wcslen(cl->stereo), 11, 0, 1, &w, &h);
            if (w + 24 > max_w) max_w = w + 24;
            cl->hdr_h = 42;
        } else {
            cl->hdr_h = 30;
        }
        for (j = 0; j < cl->attr_count; j++) {
            diag_measure_text(meas, cl->attrs[j], xp_wcslen(cl->attrs[j]), 12, 0, 0, &w, &h);
            if (w + 24 > max_w) max_w = w + 24;
        }
        for (j = 0; j < cl->method_count; j++) {
            diag_measure_text(meas, cl->methods[j], xp_wcslen(cl->methods[j]), 12, 0, 0, &w, &h);
            if (w + 24 > max_w) max_w = w + 24;
        }
        cl->attr_h = cl->attr_count > 0 ? (cl->attr_count * 19 + 10) : 12;
        cl->meth_h = cl->method_count > 0 ? (cl->method_count * 19 + 10) : 12;
        lg_add_node(&lg, max_w, cl->hdr_h + cl->attr_h + cl->meth_h, cl->ns_id, LG_SHAPE_RECT);
    }

    for (i = 0; i < ctx->rel_count; i++) {
        int lw = 0, lh = 0;
        if (ctx->rels[i].label[0]) {
            diag_measure_text(meas, ctx->rels[i].label, xp_wcslen(ctx->rels[i].label), 12, 0, 0, &lw, &lh);
            lw += 10; lh += 6;
        }
        lg_add_edge(&lg, ctx->rels[i].from, ctx->rels[i].to, lw, lh);
    }

    lg_layout(&lg);
    sc->width  = lg.total_w;
    sc->height = lg.total_h;

    /* 1. Draw namespace boxes */
    for (i = 0; i < lg.cluster_count; i++) {
        const LgCluster* cl = &lg.clusters[i];
        if (!cl->has_bounds) continue;
        diag_cmd_round_rect(sc, cl->x, cl->y, cl->w, cl->h, 6, 1, dth->cluster_fill, 1, dth->cluster_stroke, 1, DDASH_DASHED);
        diag_cmd_text(sc, cl->x + 10, cl->y + 4, cl->w - 20, 20,
                      ctx->ns[i].name, xp_wcslen(ctx->ns[i].name), dth->text_muted, 12, 1, 0, DALIGN_LEFT, DVALIGN_MIDDLE);
    }

    /* 2. Draw UML relationship edges, markers, multiplicities & labels */
    for (i = 0; i < lg.edge_count; i++) {
        const LgEdge* le = &lg.edges[i];
        const CdRel*  rl = &ctx->rels[i];
        int rc = le->route_count;
        if (rc < 2) continue;

        diag_cmd_polyline(sc, le->route, (uint32_t)rc, dth->edge_col, 2, rl->dash);
        emit_cd_marker(sc, le->route[1].x, le->route[1].y, le->route[0].x, le->route[0].y, rl->left_mark, dth);
        emit_cd_marker(sc, le->route[rc - 2].x, le->route[rc - 2].y, le->route[rc - 1].x, le->route[rc - 1].y, rl->right_mark, dth);

        if (rl->mult_l[0]) {
            int mx = le->route[0].x + (le->route[1].x - le->route[0].x) / 6;
            int my = le->route[0].y + (le->route[1].y - le->route[0].y) / 6;
            diag_cmd_text(sc, mx - 18, my - 10, 36, 18, rl->mult_l, xp_wcslen(rl->mult_l),
                          dth->text_muted, 11, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
        }
        if (rl->mult_r[0]) {
            int mx = le->route[rc - 1].x + (le->route[rc - 2].x - le->route[rc - 1].x) / 6;
            int my = le->route[rc - 1].y + (le->route[rc - 2].y - le->route[rc - 1].y) / 6;
            diag_cmd_text(sc, mx - 18, my - 10, 36, 18, rl->mult_r, xp_wcslen(rl->mult_r),
                          dth->text_muted, 11, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
        }
        if (rl->label[0]) {
            int lw = le->label_w > 24 ? le->label_w : 32;
            int lh = le->label_h > 16 ? le->label_h : 20;
            diag_cmd_round_rect(sc, le->label_x - lw / 2, le->label_y - lh / 2, lw, lh, 4,
                                1, dth->edge_label_bg, 1, dth->border, 1, DDASH_SOLID);
            diag_cmd_text(sc, le->label_x - lw / 2 + 2, le->label_y - lh / 2, lw - 4, lh,
                          rl->label, xp_wcslen(rl->label), dth->text, 11, 0, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
        }
    }

    /* 3. Draw 3-compartment UML class boxes */
    for (i = 0; i < lg.node_count; i++) {
        const LgNode* ln = &lg.nodes[i];
        const CdClass* cl = &ctx->classes[i];
        int y = ln->y;
        diag_cmd_round_rect(sc, ln->x, ln->y, ln->w, ln->h, 5, 1, dth->bg, 1, dth->node_stroke, 2, DDASH_SOLID);
        diag_cmd_rect(sc, ln->x + 1, ln->y + 1, ln->w - 2, cl->hdr_h - 1, 1, dth->node_fill, 0, 0, 0, DDASH_SOLID);

        if (cl->stereo[0]) {
            diag_cmd_text(sc, ln->x + 6, y + 3, ln->w - 12, 16,
                          cl->stereo, xp_wcslen(cl->stereo), dth->text_muted, 11, 0, 1, DALIGN_CENTER, DVALIGN_MIDDLE);
            diag_cmd_text(sc, ln->x + 6, y + 19, ln->w - 12, 20,
                          cl->name, xp_wcslen(cl->name), dth->node_text, 13, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
        } else {
            diag_cmd_text(sc, ln->x + 6, y + 4, ln->w - 12, cl->hdr_h - 8,
                          cl->name, xp_wcslen(cl->name), dth->node_text, 13, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
        }

        y += cl->hdr_h;
        diag_cmd_line(sc, ln->x, y, ln->x + ln->w, y, dth->node_stroke, 1, DDASH_SOLID);
        for (j = 0; j < cl->attr_count; j++) {
            diag_cmd_text(sc, ln->x + 10, y + 5 + j * 19, ln->w - 20, 19,
                          cl->attrs[j], xp_wcslen(cl->attrs[j]), dth->text, 12, 0, 0, DALIGN_LEFT, DVALIGN_MIDDLE);
        }

        y += cl->attr_h;
        diag_cmd_line(sc, ln->x, y, ln->x + ln->w, y, dth->border, 1, DDASH_SOLID);
        for (j = 0; j < cl->method_count; j++) {
            diag_cmd_text(sc, ln->x + 10, y + 5 + j * 19, ln->w - 20, 19,
                          cl->methods[j], xp_wcslen(cl->methods[j]), dth->text, 12, 0, 0, DALIGN_LEFT, DVALIGN_MIDDLE);
        }
    }

    lg_free(&lg);
    xp_free(ctx);
}
