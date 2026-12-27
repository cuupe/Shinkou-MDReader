#include "../diagram.h"
#include "../algorithms/layered.h"

/* =========================================================================
 * Mermaid ER Database Diagram Compiler (erDiagram)
 * Supports:
 *  - Entities & typed attribute tables: `type name PK/FK/UK "comment"`
 *  - Auto column widths (type | name | key | comment) + zebra row shading
 *  - Crow's Foot cardinality: |o/o|, ||, }o/o{, }|/|{
 *  - Identifying (--) and non-identifying (..) lines + relationship labels
 *  - Sugiyama layered layout
 * ========================================================================= */

#define ER_MAX_ENTITIES 48
#define ER_MAX_ATTRS    28
#define ER_MAX_RELS     128

typedef struct ErAttr {
    WCHAR type[32];
    WCHAR name[48];
    WCHAR key[16];     /* PK / FK / UK */
    WCHAR comment[64];
} ErAttr;

typedef struct ErEntity {
    WCHAR  name[64];
    ErAttr attrs[ER_MAX_ATTRS];
    int    attr_count;
    int    col_type_w;
    int    col_name_w;
    int    col_key_w;
} ErEntity;

typedef struct ErRel {
    int           from;
    int           to;
    int           left_card;   /* 1=||, 2=|o, 3=}|, 4=}o */
    int           right_card;
    DiagDashStyle dash;
    WCHAR         label[96];
} ErRel;

typedef struct ErCtx {
    ErEntity ents[ER_MAX_ENTITIES];
    int      ent_count;
    ErRel    rels[ER_MAX_RELS];
    int      rel_count;
} ErCtx;

static void er_trim(const WCHAR* s, size_t len, const WCHAR** os, size_t* ol) {
    while (len > 0 && (*s == L' ' || *s == L'\t')) { s++; len--; }
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t')) len--;
    if (len >= 2 && s[0] == L'"' && s[len - 1] == L'"') { s++; len -= 2; }
    *os = s; *ol = len;
}

static int er_find_or_add(ErCtx* ctx, const WCHAR* name, size_t len) {
    const WCHAR* ts; size_t tl;
    WCHAR buf[64];
    int i;
    er_trim(name, len, &ts, &tl);
    if (tl == 0) return -1;
    if (tl > 63) tl = 63;
    memcpy(buf, ts, tl * sizeof(WCHAR));
    buf[tl] = 0;

    for (i = 0; i < ctx->ent_count; i++) {
        if (xp_wcscmp(ctx->ents[i].name, buf) == 0) return i;
    }
    if (ctx->ent_count >= ER_MAX_ENTITIES) return -1;
    i = ctx->ent_count++;
    memset(&ctx->ents[i], 0, sizeof(ErEntity));
    xp_wcscpy_s(ctx->ents[i].name, 64, buf);
    return i;
}

static int parse_left_card(const WCHAR* p, size_t rem) {
    if (rem < 2) return 0;
    if (p[0] == L'|' && p[1] == L'|') return 1;
    if ((p[0] == L'|' && p[1] == L'o') || (p[0] == L'o' && p[1] == L'|')) return 2;
    if ((p[0] == L'}' && p[1] == L'|') || (p[0] == L'|' && p[1] == L'{')) return 3;
    if ((p[0] == L'}' && p[1] == L'o') || (p[0] == L'o' && p[1] == L'{')) return 4;
    return 0;
}

static int parse_right_card(const WCHAR* p, size_t rem) {
    if (rem < 2) return 0;
    if (p[0] == L'|' && p[1] == L'|') return 1;
    if ((p[0] == L'o' && p[1] == L'|') || (p[0] == L'|' && p[1] == L'o')) return 2;
    if ((p[0] == L'|' && p[1] == L'{') || (p[0] == L'}' && p[1] == L'|')) return 3;
    if ((p[0] == L'o' && p[1] == L'{') || (p[0] == L'}' && p[1] == L'o')) return 4;
    return 0;
}

static void er_parse_attr(ErEntity* ent, const WCHAR* ls, const WCHAR* le) {
    ErAttr* a;
    const WCHAR* q = ls;
    const WCHAR* tok;
    size_t tl;
    if (ent->attr_count >= ER_MAX_ATTRS) return;
    a = &ent->attrs[ent->attr_count];
    memset(a, 0, sizeof(*a));

    /* Token 1: type */
    while (q < le && (*q == L' ' || *q == L'\t')) q++;
    tok = q;
    while (q < le && *q != L' ' && *q != L'\t') q++;
    tl = (size_t)(q - tok);
    if (tl == 0) return;
    if (tl > 31) tl = 31;
    memcpy(a->type, tok, tl * sizeof(WCHAR)); a->type[tl] = 0;

    /* Token 2: name */
    while (q < le && (*q == L' ' || *q == L'\t')) q++;
    tok = q;
    while (q < le && *q != L' ' && *q != L'\t') q++;
    tl = (size_t)(q - tok);
    if (tl == 0) return;
    if (tl > 47) tl = 47;
    memcpy(a->name, tok, tl * sizeof(WCHAR)); a->name[tl] = 0;

    /* Optional Token 3+: PK/FK/UK and/or "comment" */
    while (q < le) {
        while (q < le && (*q == L' ' || *q == L'\t' || *q == L',')) q++;
        if (q >= le) break;
        if (*q == L'"') {
            const WCHAR* cs = q + 1;
            const WCHAR* ce = cs;
            while (ce < le && *ce != L'"') ce++;
            tl = (size_t)(ce - cs);
            if (tl > 63) tl = 63;
            memcpy(a->comment, cs, tl * sizeof(WCHAR)); a->comment[tl] = 0;
            q = (ce < le) ? (ce + 1) : le;
        } else {
            tok = q;
            while (q < le && *q != L' ' && *q != L'\t' && *q != L'"') q++;
            tl = (size_t)(q - tok);
            if (tl > 0) {
                if (a->key[0]) xp_wcscat_s(a->key, 16, L",");
                {
                    size_t cur = xp_wcslen(a->key);
                    size_t rem = cur < 15 ? 15 - cur : 0;
                    size_t c = tl < rem ? tl : rem;
                    if (c > 0) { memcpy(a->key + cur, tok, c * sizeof(WCHAR)); a->key[cur + c] = 0; }
                }
            }
        }
    }
    ent->attr_count++;
}

void diagram_build_er(DiagScene* sc, const WCHAR* src, size_t len,
                      const DiagTheme* dth, const DiagMeasurer* meas) {
    ErCtx* ctx = (ErCtx*)xp_calloc(1, sizeof(ErCtx));
    LgGraph lg;
    const WCHAR* p = src;
    const WCHAR* end = src + len;
    int cur_ent = -1;
    int i, j;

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
        if (le - ls >= 9 && xp_wcsnicmp(ls, L"erDiagram", 9) == 0) continue;

        if (le - ls == 1 && ls[0] == L'}') {
            cur_ent = -1;
            continue;
        }
        if (cur_ent >= 0) {
            er_parse_attr(&ctx->ents[cur_ent], ls, le);
            continue;
        }

        /* Entity block: USER { */
        if (le[-1] == L'{') {
            cur_ent = er_find_or_add(ctx, ls, (size_t)((le - 1) - ls));
            continue;
        }

        /* Relationship: ENTITY1 ||--o{ ENTITY2 : "places" */
        {
            const WCHAR* scan = ls;
            const WCHAR* col = ls;
            const WCHAR* rpos = NULL;
            int lc = 0, rc = 0;
            DiagDashStyle dash = DDASH_SOLID;
            while (col < le && *col != L':') col++;

            while (scan + 6 <= col) {
                lc = parse_left_card(scan, (size_t)(col - scan));
                if (lc > 0) {
                    if ((scan[2] == L'-' && scan[3] == L'-') || (scan[2] == L'.' && scan[3] == L'.')) {
                        rc = parse_right_card(scan + 4, (size_t)(col - (scan + 4)));
                        if (rc > 0) {
                            dash = (scan[2] == L'.') ? DDASH_DASHED : DDASH_SOLID;
                            rpos = scan;
                            break;
                        }
                    }
                }
                scan++;
            }

            if (rpos && rpos > ls && rpos + 6 < col) {
                int e1 = er_find_or_add(ctx, ls, (size_t)(rpos - ls));
                int e2 = er_find_or_add(ctx, rpos + 6, (size_t)(col - (rpos + 6)));
                if (e1 >= 0 && e2 >= 0 && ctx->rel_count < ER_MAX_RELS) {
                    ErRel* r = &ctx->rels[ctx->rel_count++];
                    r->from = e1; r->to = e2;
                    r->left_card = lc; r->right_card = rc;
                    r->dash = dash;
                    if (col < le && *col == L':') {
                        const WCHAR* ts; size_t tl;
                        er_trim(col + 1, (size_t)(le - (col + 1)), &ts, &tl);
                        if (tl > 0) {
                            size_t c = tl < 95 ? tl : 95;
                            memcpy(r->label, ts, c * sizeof(WCHAR));
                            r->label[c] = 0;
                        }
                    }
                }
            }
        }
    }

    if (ctx->ent_count == 0) {
        diag_set_error(sc, 1, 1, L"No entities found in erDiagram.");
        xp_free(ctx);
        return;
    }

    lg_init(&lg, LG_DIR_TD);
    lg.rank_sep = 68;
    lg.node_sep = 42;

    for (i = 0; i < ctx->ent_count; i++) {
        ErEntity* ent = &ctx->ents[i];
        int hw = 0, hh = 0;
        int ctw = 42, cnw = 60, ckw = 0;
        int total_w, total_h;
        diag_measure_text(meas, ent->name, xp_wcslen(ent->name), 13, 1, 0, &hw, &hh);
        for (j = 0; j < ent->attr_count; j++) {
            int w = 0, h = 0;
            diag_measure_text(meas, ent->attrs[j].type, xp_wcslen(ent->attrs[j].type), 11, 0, 0, &w, &h);
            if (w + 14 > ctw) ctw = w + 14;
            diag_measure_text(meas, ent->attrs[j].name, xp_wcslen(ent->attrs[j].name), 11, 0, 0, &w, &h);
            if (w + 16 > cnw) cnw = w + 16;
            if (ent->attrs[j].key[0]) {
                diag_measure_text(meas, ent->attrs[j].key, xp_wcslen(ent->attrs[j].key), 10, 1, 0, &w, &h);
                if (w + 14 > ckw) ckw = w + 14;
            }
        }
        ent->col_type_w = ctw;
        ent->col_name_w = cnw;
        ent->col_key_w  = ckw;
        total_w = (ent->attr_count > 0) ? (ctw + cnw + ckw + 16) : (hw + 32);
        if (hw + 32 > total_w) total_w = hw + 32;
        if (total_w < 110) total_w = 110;
        total_h = 30 + (ent->attr_count > 0 ? ent->attr_count * 22 + 4 : 10);
        lg_add_node(&lg, total_w, total_h, -1, LG_SHAPE_RECT);
    }

    for (i = 0; i < ctx->rel_count; i++) {
        int lw = 0, lh = 0;
        if (ctx->rels[i].label[0]) {
            diag_measure_text(meas, ctx->rels[i].label, xp_wcslen(ctx->rels[i].label), 12, 0, 0, &lw, &lh);
            lw += 12; lh += 6;
        }
        lg_add_edge(&lg, ctx->rels[i].from, ctx->rels[i].to, lw, lh);
    }

    lg_layout(&lg);
    sc->width  = lg.total_w;
    sc->height = lg.total_h;

    /* 1. Draw relationship lines + Crow's Foot markers + labels */
    for (i = 0; i < lg.edge_count; i++) {
        const LgEdge* le = &lg.edges[i];
        const ErRel*  rl = &ctx->rels[i];
        int rc = le->route_count;
        if (rc < 2) continue;

        diag_cmd_polyline(sc, le->route, (uint32_t)rc, dth->edge_col, 2, rl->dash);
        diag_emit_crowsfoot(sc, le->route[1].x, le->route[1].y, le->route[0].x, le->route[0].y,
                            rl->left_card, dth->edge_col, dth->bg);
        diag_emit_crowsfoot(sc, le->route[rc - 2].x, le->route[rc - 2].y, le->route[rc - 1].x, le->route[rc - 1].y,
                            rl->right_card, dth->edge_col, dth->bg);

        if (rl->label[0]) {
            int lw = le->label_w > 24 ? le->label_w : 32;
            int lh = le->label_h > 16 ? le->label_h : 20;
            diag_cmd_round_rect(sc, le->label_x - lw / 2, le->label_y - lh / 2, lw, lh, 4,
                                1, dth->edge_label_bg, 1, dth->border, 1, DDASH_SOLID);
            diag_cmd_text(sc, le->label_x - lw / 2 + 2, le->label_y - lh / 2, lw - 4, lh,
                          rl->label, xp_wcslen(rl->label), dth->text, 11, 0, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
        }
    }

    /* 2. Draw entity table cards */
    for (i = 0; i < lg.node_count; i++) {
        const LgNode* ln = &lg.nodes[i];
        const ErEntity* ent = &ctx->ents[i];
        int y = ln->y;
        diag_cmd_round_rect(sc, ln->x, ln->y, ln->w, ln->h, 5, 1, dth->bg, 1, dth->node_stroke, 2, DDASH_SOLID);
        diag_cmd_rect(sc, ln->x + 1, ln->y + 1, ln->w - 2, 29, 1, dth->node_fill, 0, 0, 0, DDASH_SOLID);
        diag_cmd_text(sc, ln->x + 8, ln->y + 3, ln->w - 16, 24,
                      ent->name, xp_wcslen(ent->name), dth->node_text, 13, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
        y += 30;
        diag_cmd_line(sc, ln->x, y, ln->x + ln->w, y, dth->node_stroke, 1, DDASH_SOLID);

        for (j = 0; j < ent->attr_count; j++) {
            int ry = y + j * 22;
            int cx = ln->x + 6;
            if (j % 2 == 1) {
                diag_cmd_rect(sc, ln->x + 1, ry, ln->w - 2, 22, 1, dth->cluster_fill, 0, 0, 0, DDASH_SOLID);
            }
            if (j > 0) {
                diag_cmd_line(sc, ln->x + 1, ry, ln->x + ln->w - 1, ry, dth->border, 1, DDASH_SOLID);
            }
            diag_cmd_text(sc, cx, ry, ent->col_type_w, 22,
                          ent->attrs[j].type, xp_wcslen(ent->attrs[j].type),
                          dth->text_muted, 11, 0, 0, DALIGN_LEFT, DVALIGN_MIDDLE);
            cx += ent->col_type_w;
            diag_cmd_text(sc, cx, ry, ent->col_name_w, 22,
                          ent->attrs[j].name, xp_wcslen(ent->attrs[j].name),
                          dth->text, 11, ent->attrs[j].key[0] ? 1 : 0, 0, DALIGN_LEFT, DVALIGN_MIDDLE);
            if (ent->attrs[j].key[0]) {
                COLORREF kcol = (xp_wcsnicmp(ent->attrs[j].key, L"PK", 2) == 0) ? dth->decision_stroke : dth->node_stroke;
                diag_cmd_text(sc, ln->x + ln->w - ent->col_key_w - 4, ry, ent->col_key_w, 22,
                              ent->attrs[j].key, xp_wcslen(ent->attrs[j].key),
                              kcol, 10, 1, 0, DALIGN_RIGHT, DVALIGN_MIDDLE);
            }
        }
    }

    lg_free(&lg);
    xp_free(ctx);
}
