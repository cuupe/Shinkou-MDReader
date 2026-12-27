#include "../diagram.h"
#include "../algorithms/layered.h"

/* =========================================================================
 * Mermaid State Diagram Compiler (stateDiagram / stateDiagram-v2)
 * Supports:
 *  - [*] initial (filled circle) and terminal (bullseye double circle) states
 *  - state "Description" as id, id : description
 *  - Transitions: s1 --> s2 : condition
 *  - Composite states: state Outer { ... }, concurrent -- separator
 *  - <<fork>>, <<join>>, <<choice>> pseudostates
 *  - Self-loops, direction LR/TB, Sugiyama layered layout
 * ========================================================================= */

#define ST_MAX_STATES 160
#define ST_MAX_TRANS  320
#define ST_MAX_COMPS  32

typedef enum StKind {
    ST_NORMAL = 0,
    ST_START,
    ST_END,
    ST_FORK_JOIN,
    ST_CHOICE
} StKind;

typedef struct StNode {
    WCHAR  id[64];
    WCHAR  label[128];
    WCHAR  desc[160];
    StKind kind;
    int    comp_id;
} StNode;

typedef struct StEdge {
    int   from;
    int   to;
    WCHAR label[128];
} StEdge;

typedef struct StComp {
    WCHAR id[64];
    WCHAR title[128];
    int   parent_id;
} StComp;

typedef struct StCtx {
    LgDir  dir;
    StNode states[ST_MAX_STATES];
    int    state_count;
    StEdge trans[ST_MAX_TRANS];
    int    trans_count;
    StComp comps[ST_MAX_COMPS];
    int    comp_count;
    int    comp_stack[12];
    int    comp_sp;
} StCtx;

static void st_trim(const WCHAR* s, size_t len, const WCHAR** os, size_t* ol) {
    while (len > 0 && (*s == L' ' || *s == L'\t')) { s++; len--; }
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t')) len--;
    *os = s; *ol = len;
}

static int st_find_or_add(StCtx* ctx, const WCHAR* id, size_t len, int is_target_star) {
    const WCHAR* ts; size_t tl;
    WCHAR buf[64];
    int i;
    int cur_comp = (ctx->comp_sp > 0) ? ctx->comp_stack[ctx->comp_sp - 1] : -1;
    st_trim(id, len, &ts, &tl);
    if (tl == 0) return -1;

    /* Separate [*] into distinct start/end nodes per composite scope! */
    if (tl == 3 && ts[0] == L'[' && ts[1] == L'*' && ts[2] == L']') {
        WCHAR num[16];
        xp_wcscpy_s(buf, 64, is_target_star ? L"__end_" : L"__start_");
        xp_int_to_wstr(cur_comp + 1, num, 16);
        xp_wcscat_s(buf, 64, num);
        for (i = 0; i < ctx->state_count; i++) {
            if (xp_wcscmp(ctx->states[i].id, buf) == 0) return i;
        }
        if (ctx->state_count >= ST_MAX_STATES) return -1;
        i = ctx->state_count++;
        memset(&ctx->states[i], 0, sizeof(StNode));
        xp_wcscpy_s(ctx->states[i].id, 64, buf);
        ctx->states[i].kind    = is_target_star ? ST_END : ST_START;
        ctx->states[i].comp_id = cur_comp;
        return i;
    }

    if (tl > 63) tl = 63;
    memcpy(buf, ts, tl * sizeof(WCHAR));
    buf[tl] = 0;

    for (i = 0; i < ctx->state_count; i++) {
        if (xp_wcscmp(ctx->states[i].id, buf) == 0) {
            if (cur_comp >= 0 && ctx->states[i].comp_id < 0) ctx->states[i].comp_id = cur_comp;
            return i;
        }
    }
    if (ctx->state_count >= ST_MAX_STATES) return -1;
    i = ctx->state_count++;
    memset(&ctx->states[i], 0, sizeof(StNode));
    xp_wcscpy_s(ctx->states[i].id, 64, buf);
    xp_wcscpy_s(ctx->states[i].label, 128, buf);
    ctx->states[i].kind    = ST_NORMAL;
    ctx->states[i].comp_id = cur_comp;
    return i;
}

void diagram_build_state(DiagScene* sc, const WCHAR* src, size_t len,
                         const DiagTheme* dth, const DiagMeasurer* meas) {
    StCtx* ctx = (StCtx*)xp_calloc(1, sizeof(StCtx));
    LgGraph lg;
    const WCHAR* p = src;
    const WCHAR* end = src + len;
    int i;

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

        if (le - ls >= 12 && xp_wcsnicmp(ls, L"stateDiagram", 12) == 0) continue;
        if (le - ls == 2 && ls[0] == L'-' && ls[1] == L'-') continue; /* concurrent divider */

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
            if (ctx->comp_sp > 0) ctx->comp_sp--;
            continue;
        }

        if (le - ls > 5 && xp_wcsnicmp(ls, L"note ", 5) == 0) continue;

        /* state "Label" as id / state id <<fork>> / state Comp { */
        if (le - ls > 6 && xp_wcsnicmp(ls, L"state ", 6) == 0) {
            const WCHAR* q = ls + 6;
            while (q < le && (*q == L' ' || *q == L'\t')) q++;
            if (le[-1] == L'{') {
                if (ctx->comp_count < ST_MAX_COMPS && ctx->comp_sp < 12) {
                    int cid = ctx->comp_count++;
                    const WCHAR* ts; size_t tl;
                    st_trim(q, (size_t)((le - 1) - q), &ts, &tl);
                    memset(&ctx->comps[cid], 0, sizeof(StComp));
                    ctx->comps[cid].parent_id = (ctx->comp_sp > 0) ? ctx->comp_stack[ctx->comp_sp - 1] : -1;
                    if (tl >= 2 && ts[0] == L'"') {
                        const WCHAR* eq = ts + 1;
                        while (eq < ts + tl && *eq != L'"') eq++;
                        {
                            size_t c = (size_t)(eq - (ts + 1));
                            if (c > 127) c = 127;
                            memcpy(ctx->comps[cid].title, ts + 1, c * sizeof(WCHAR));
                            ctx->comps[cid].title[c] = 0;
                        }
                    } else {
                        size_t c = tl < 127 ? tl : 127;
                        memcpy(ctx->comps[cid].title, ts, c * sizeof(WCHAR));
                        ctx->comps[cid].title[c] = 0;
                    }
                    ctx->comp_stack[ctx->comp_sp++] = cid;
                }
                continue;
            }
            /* Check <<fork>>, <<join>>, <<choice>> */
            {
                const WCHAR* st_pos = q;
                while (st_pos + 1 < le && !(st_pos[0] == L'<' && st_pos[1] == L'<')) st_pos++;
                if (st_pos + 2 < le) {
                    int si = st_find_or_add(ctx, q, (size_t)(st_pos - q), 0);
                    if (si >= 0) {
                        if (xp_wcsnicmp(st_pos, L"<<choice>>", 10) == 0) ctx->states[si].kind = ST_CHOICE;
                        else ctx->states[si].kind = ST_FORK_JOIN;
                    }
                    continue;
                }
            }
            /* state "Label" as id */
            if (q < le && *q == L'"') {
                const WCHAR* eq = q + 1;
                while (eq < le && *eq != L'"') eq++;
                if (eq < le) {
                    const WCHAR* as_p = eq + 1;
                    while (as_p < le && (*as_p == L' ' || *as_p == L'\t')) as_p++;
                    if (as_p + 3 <= le && xp_wcsnicmp(as_p, L"as ", 3) == 0) {
                        int si = st_find_or_add(ctx, as_p + 3, (size_t)(le - (as_p + 3)), 0);
                        if (si >= 0) {
                            size_t c = (size_t)(eq - (q + 1));
                            if (c > 127) c = 127;
                            memcpy(ctx->states[si].label, q + 1, c * sizeof(WCHAR));
                            ctx->states[si].label[c] = 0;
                        }
                    }
                }
            }
            continue;
        }

        /* Transition: s1 --> s2 : condition */
        {
            const WCHAR* arr = ls;
            while (arr + 2 < le) {
                if (arr[0] == L'-' && arr[1] == L'-' && arr[2] == L'>') break;
                arr++;
            }
            if (arr + 2 < le && arr[0] == L'-' && arr[1] == L'-' && arr[2] == L'>') {
                const WCHAR* rhs = arr + 3;
                const WCHAR* col = rhs;
                int f, t;
                while (col < le && *col != L':') col++;
                f = st_find_or_add(ctx, ls, (size_t)(arr - ls), 0);
                t = st_find_or_add(ctx, rhs, (size_t)(col - rhs), 1);
                if (f >= 0 && t >= 0 && ctx->trans_count < ST_MAX_TRANS) {
                    StEdge* tr = &ctx->trans[ctx->trans_count++];
                    tr->from = f;
                    tr->to   = t;
                    tr->label[0] = 0;
                    if (col < le && *col == L':') {
                        const WCHAR* ts; size_t tl;
                        st_trim(col + 1, (size_t)(le - (col + 1)), &ts, &tl);
                        if (tl > 0) {
                            size_t c = tl < 127 ? tl : 127;
                            memcpy(tr->label, ts, c * sizeof(WCHAR));
                            tr->label[c] = 0;
                        }
                    }
                }
                continue;
            }
        }

        /* State description: id : desc */
        {
            const WCHAR* col = ls;
            while (col < le && *col != L':') col++;
            if (col > ls && col < le) {
                int si = st_find_or_add(ctx, ls, (size_t)(col - ls), 0);
                if (si >= 0) {
                    const WCHAR* ts; size_t tl;
                    st_trim(col + 1, (size_t)(le - (col + 1)), &ts, &tl);
                    if (tl > 0) {
                        if (ctx->states[si].desc[0]) xp_wcscat_s(ctx->states[si].desc, 160, L"\n");
                        {
                            size_t cur = xp_wcslen(ctx->states[si].desc);
                            size_t rem = (cur < 159) ? (159 - cur) : 0;
                            size_t c = tl < rem ? tl : rem;
                            if (c > 0) {
                                memcpy(ctx->states[si].desc + cur, ts, c * sizeof(WCHAR));
                                ctx->states[si].desc[cur + c] = 0;
                            }
                        }
                    }
                }
            }
        }
    }

    if (ctx->state_count == 0) {
        diag_set_error(sc, 1, 1, L"No states found in stateDiagram.");
        xp_free(ctx);
        return;
    }

    lg_init(&lg, ctx->dir);
    for (i = 0; i < ctx->comp_count; i++) {
        lg_add_cluster(&lg, ctx->comps[i].parent_id, 28, 18);
    }

    for (i = 0; i < ctx->state_count; i++) {
        const StNode* sn = &ctx->states[i];
        if (sn->kind == ST_START) {
            lg_add_node(&lg, 24, 24, sn->comp_id, LG_SHAPE_CIRCLE);
        } else if (sn->kind == ST_END) {
            lg_add_node(&lg, 28, 28, sn->comp_id, LG_SHAPE_DOUBLE_CIRCLE);
        } else if (sn->kind == ST_FORK_JOIN) {
            lg_add_node(&lg, 92, 10, sn->comp_id, LG_SHAPE_RECT);
        } else if (sn->kind == ST_CHOICE) {
            lg_add_node(&lg, 34, 34, sn->comp_id, LG_SHAPE_DIAMOND);
        } else {
            DiagWrapLine wl[8];
            int tw = 0, th = 0, nw, nh;
            diag_wrap_text(meas, sn->label, xp_wcslen(sn->label), 13, 1, 170, wl, 8, &tw, &th);
            nw = tw + 30;
            nh = th + 18;
            if (sn->desc[0]) {
                int dw = 0, dh = 0;
                diag_wrap_text(meas, sn->desc, xp_wcslen(sn->desc), 11, 0, 170, wl, 8, &dw, &dh);
                if (dw + 24 > nw) nw = dw + 24;
                nh += dh + 14;
            }
            if (nw < 84) nw = 84;
            if (nh < 38) nh = 38;
            lg_add_node(&lg, nw, nh, sn->comp_id, LG_SHAPE_ROUND);
        }
    }

    for (i = 0; i < ctx->trans_count; i++) {
        int lw = 0, lh = 0;
        if (ctx->trans[i].label[0]) {
            diag_measure_text(meas, ctx->trans[i].label, xp_wcslen(ctx->trans[i].label), 12, 0, 0, &lw, &lh);
            lw += 12; lh += 6;
        }
        lg_add_edge(&lg, ctx->trans[i].from, ctx->trans[i].to, lw, lh);
    }

    lg_layout(&lg);
    sc->width  = lg.total_w;
    sc->height = lg.total_h;

    /* 1. Composite states */
    for (i = 0; i < lg.cluster_count; i++) {
        const LgCluster* cl = &lg.clusters[i];
        if (!cl->has_bounds) continue;
        diag_cmd_round_rect(sc, cl->x, cl->y, cl->w, cl->h, 10, 1, dth->cluster_fill, 1, dth->node_stroke, 2, DDASH_SOLID);
        diag_cmd_line(sc, cl->x, cl->y + 26, cl->x + cl->w, cl->y + 26, dth->border, 1, DDASH_SOLID);
        diag_cmd_text(sc, cl->x + 10, cl->y + 3, cl->w - 20, 20,
                      ctx->comps[i].title, xp_wcslen(ctx->comps[i].title), dth->node_text, 12, 1, 0, DALIGN_LEFT, DVALIGN_MIDDLE);
    }

    /* 2. Transitions */
    for (i = 0; i < lg.edge_count; i++) {
        const LgEdge* le = &lg.edges[i];
        const StEdge* tr = &ctx->trans[i];
        int rc = le->route_count;
        if (rc < 2) continue;
        if (rc == 3) {
            int x0 = le->route[0].x, y0 = le->route[0].y;
            int mx = le->route[1].x, my = le->route[1].y;
            int x3 = le->route[2].x, y3 = le->route[2].y;
            diag_cmd_bezier(sc, x0, y0, x0 + (mx - x0) * 2 / 3, y0 + (my - y0) * 2 / 3,
                            x3 + (mx - x3) * 2 / 3, y3 + (my - y3) * 2 / 3, x3, y3,
                            dth->edge_col, 2, DDASH_SOLID);
        } else {
            diag_cmd_polyline(sc, le->route, (uint32_t)rc, dth->edge_col, 2, DDASH_SOLID);
        }
        diag_emit_arrowhead(sc, le->route[rc - 2].x, le->route[rc - 2].y,
                            le->route[rc - 1].x, le->route[rc - 1].y, dth->edge_col, 9, 1);
        if (tr->label[0]) {
            int lw = le->label_w > 24 ? le->label_w : 32;
            int lh = le->label_h > 16 ? le->label_h : 20;
            diag_cmd_round_rect(sc, le->label_x - lw / 2, le->label_y - lh / 2, lw, lh, 5,
                                1, dth->edge_label_bg, 1, dth->border, 1, DDASH_SOLID);
            diag_cmd_text(sc, le->label_x - lw / 2 + 2, le->label_y - lh / 2, lw - 4, lh,
                          tr->label, xp_wcslen(tr->label), dth->text, 12, 0, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
        }
    }

    /* 3. States */
    for (i = 0; i < lg.node_count; i++) {
        const LgNode* ln = &lg.nodes[i];
        const StNode* sn = &ctx->states[i];
        if (sn->kind == ST_START) {
            diag_cmd_ellipse(sc, ln->x + 3, ln->y + 3, ln->w - 6, ln->h - 6, 1, dth->edge_col, 0, 0, 0, DDASH_SOLID);
        } else if (sn->kind == ST_END) {
            diag_cmd_ellipse(sc, ln->x + 2, ln->y + 2, ln->w - 4, ln->h - 4, 1, dth->bg, 1, dth->edge_col, 2, DDASH_SOLID);
            diag_cmd_ellipse(sc, ln->x + 7, ln->y + 7, ln->w - 14, ln->h - 14, 1, dth->edge_col, 0, 0, 0, DDASH_SOLID);
        } else if (sn->kind == ST_FORK_JOIN) {
            diag_cmd_round_rect(sc, ln->x, ln->y, ln->w, ln->h, 3, 1, dth->edge_col, 0, 0, 0, DDASH_SOLID);
        } else if (sn->kind == ST_CHOICE) {
            DiagPoint dp[4];
            dp[0].x = ln->x + ln->w / 2; dp[0].y = ln->y;
            dp[1].x = ln->x + ln->w;     dp[1].y = ln->y + ln->h / 2;
            dp[2].x = ln->x + ln->w / 2; dp[2].y = ln->y + ln->h;
            dp[3].x = ln->x;             dp[3].y = ln->y + ln->h / 2;
            diag_cmd_polygon(sc, dp, 4, 1, dth->decision_fill, 1, dth->decision_stroke, 2, DDASH_SOLID);
        } else {
            diag_cmd_round_rect(sc, ln->x, ln->y, ln->w, ln->h, 10, 1, dth->node_fill, 1, dth->node_stroke, 2, DDASH_SOLID);
            if (sn->desc[0]) {
                diag_cmd_text(sc, ln->x + 8, ln->y + 4, ln->w - 16, 22,
                              sn->label, xp_wcslen(sn->label), dth->node_text, 13, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
                diag_cmd_line(sc, ln->x, ln->y + 28, ln->x + ln->w, ln->y + 28, dth->border, 1, DDASH_SOLID);
                diag_emit_wrapped_text(sc, meas, sn->desc, xp_wcslen(sn->desc),
                                       ln->x + 10, ln->y + 32, ln->w - 20, ln->h - 36,
                                       dth->text_muted, 11, 0, 0, DALIGN_LEFT, DVALIGN_TOP);
            } else {
                diag_emit_wrapped_text(sc, meas, sn->label, xp_wcslen(sn->label),
                                       ln->x + 10, ln->y + 6, ln->w - 20, ln->h - 12,
                                       dth->node_text, 13, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
            }
        }
    }

    lg_free(&lg);
    xp_free(ctx);
}
