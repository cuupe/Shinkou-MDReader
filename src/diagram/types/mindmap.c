#include "../diagram.h"

/* =========================================================================
 * Mermaid Mindmap Compiler (mindmap) — Pure C, Zero-CRT
 * Supports:
 *  - Indentation-based tree hierarchy
 *  - Node shapes: ((circle)), (rounded), [rect], {{hexagon}}, ))cloud((
 *  - Left-to-right tree layout with smooth cubic Bezier colored branches
 * ========================================================================= */

#define MM_MAX_NODES 128

typedef struct MmNode {
    WCHAR label[128];
    int   indent;
    int   parent;
    int   first_child;
    int   next_sib;
    int   branch_idx;
    int   shape; /* 0=round, 1=circle, 2=rect, 3=hex */
    int   w, h;
    int   sub_h;
    int   x, y;
} MmNode;

typedef struct MmCtx {
    MmNode nodes[MM_MAX_NODES];
    int    count;
} MmCtx;

static void mm_strip_shape(const WCHAR* s, size_t len, WCHAR out[128], int* out_shape) {
    *out_shape = 0;
    while (len > 0 && (*s == L' ' || *s == L'\t')) { s++; len--; }
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t')) len--;

    /* Optional leading root id before shape: root((Title)) */
    {
        size_t i = 0;
        while (i < len && ((s[i] >= L'a' && s[i] <= L'z') || (s[i] >= L'A' && s[i] <= L'Z') ||
               (s[i] >= L'0' && s[i] <= L'9') || s[i] == L'_')) {
            i++;
        }
        if (i > 0 && i < len && (s[i] == L'(' || s[i] == L'[' || s[i] == L'{' || s[i] == L')')) {
            s += i;
            len -= i;
        }
    }

    if (len >= 4 && s[0] == L'(' && s[1] == L'(' && s[len - 2] == L')' && s[len - 1] == L')') {
        s += 2; len -= 4; *out_shape = 1;
    } else if (len >= 4 && s[0] == L'{' && s[1] == L'{' && s[len - 2] == L'}' && s[len - 1] == L'}') {
        s += 2; len -= 4; *out_shape = 3;
    } else if (len >= 4 && s[0] == L')' && s[1] == L')' && s[len - 2] == L'(' && s[len - 1] == L'(') {
        s += 2; len -= 4; *out_shape = 0;
    } else if (len >= 2 && s[0] == L'(' && s[len - 1] == L')') {
        s++; len -= 2; *out_shape = 0;
    } else if (len >= 2 && s[0] == L'[' && s[len - 1] == L']') {
        s++; len -= 2; *out_shape = 2;
    }
    if (len >= 2 && s[0] == L'"' && s[len - 1] == L'"') { s++; len -= 2; }
    {
        size_t c = len < 127 ? len : 127;
        memcpy(out, s, c * sizeof(WCHAR));
        out[c] = 0;
    }
}

static int mm_compute_sub_h(MmCtx* ctx, int idx, int vgap) {
    int c = ctx->nodes[idx].first_child;
    int sum = 0, cnt = 0;
    if (c < 0) {
        ctx->nodes[idx].sub_h = ctx->nodes[idx].h;
        return ctx->nodes[idx].sub_h;
    }
    while (c >= 0) {
        sum += mm_compute_sub_h(ctx, c, vgap);
        cnt++;
        c = ctx->nodes[c].next_sib;
    }
    if (cnt > 1) sum += (cnt - 1) * vgap;
    ctx->nodes[idx].sub_h = (sum > ctx->nodes[idx].h) ? sum : ctx->nodes[idx].h;
    return ctx->nodes[idx].sub_h;
}

static void mm_place(MmCtx* ctx, int idx, int x, int y_top, int hgap, int vgap, int* max_x) {
    MmNode* n = &ctx->nodes[idx];
    int c = n->first_child;
    int cy;
    n->x = x;
    n->y = y_top + (n->sub_h - n->h) / 2;
    if (x + n->w > *max_x) *max_x = x + n->w;

    if (c < 0) return;
    {
        int ch_sum = 0, cnt = 0, k = c;
        while (k >= 0) { ch_sum += ctx->nodes[k].sub_h; cnt++; k = ctx->nodes[k].next_sib; }
        if (cnt > 1) ch_sum += (cnt - 1) * vgap;
        cy = y_top + (n->sub_h - ch_sum) / 2;
        while (c >= 0) {
            mm_place(ctx, c, x + n->w + hgap, cy, hgap, vgap, max_x);
            cy += ctx->nodes[c].sub_h + vgap;
            c = ctx->nodes[c].next_sib;
        }
    }
}

void diagram_build_mindmap(DiagScene* sc, const WCHAR* src, size_t len,
                           const DiagTheme* dth, const DiagMeasurer* meas) {
    MmCtx* ctx = (MmCtx*)xp_calloc(1, sizeof(MmCtx));
    const WCHAR* p = src;
    const WCHAR* end = src + len;
    int stack[32];
    int sp = 0;
    int i, max_x = 0, top_branch = 0;

    if (!ctx) return;

    while (p < end) {
        const WCHAR* ls = p;
        const WCHAR* le;
        int indent = 0;
        while (p < end && *p != L'\n') p++;
        le = p;
        if (p < end && *p == L'\n') p++;
        while (le > ls && (le[-1] == L'\r' || le[-1] == L' ' || le[-1] == L'\t')) le--;
        while (ls < le && (*ls == L' ' || *ls == L'\t')) {
            indent += (*ls == L'\t') ? 4 : 1;
            ls++;
        }
        if (ls >= le) continue;
        if (ls + 1 < le && ls[0] == L'%' && ls[1] == L'%') continue;
        if (le - ls >= 7 && xp_wcsnicmp(ls, L"mindmap", 7) == 0 && (le - ls == 7 || ls[7] == L' ')) continue;
        if (le - ls > 2 && ls[0] == L':' && ls[1] == L':') continue; /* ::icon(...) */

        if (ctx->count < MM_MAX_NODES) {
            int idx = ctx->count++;
            MmNode* n = &ctx->nodes[idx];
            memset(n, 0, sizeof(*n));
            n->indent = indent;
            n->parent = -1;
            n->first_child = -1;
            n->next_sib = -1;
            mm_strip_shape(ls, (size_t)(le - ls), n->label, &n->shape);

            while (sp > 0 && ctx->nodes[stack[sp - 1]].indent >= indent) sp--;
            if (sp > 0) {
                int par = stack[sp - 1];
                n->parent = par;
                if (par == 0) n->branch_idx = top_branch++;
                else n->branch_idx = ctx->nodes[par].branch_idx;

                if (ctx->nodes[par].first_child < 0) {
                    ctx->nodes[par].first_child = idx;
                } else {
                    int sib = ctx->nodes[par].first_child;
                    while (ctx->nodes[sib].next_sib >= 0) sib = ctx->nodes[sib].next_sib;
                    ctx->nodes[sib].next_sib = idx;
                }
            }
            if (sp < 32) stack[sp++] = idx;
        }
    }

    if (ctx->count == 0) {
        diag_set_error(sc, 1, 1, L"No nodes found in mindmap.");
        xp_free(ctx);
        return;
    }

    for (i = 0; i < ctx->count; i++) {
        DiagWrapLine wl[8];
        int tw = 0, th = 0;
        int fpx = (i == 0) ? 14 : 12;
        diag_wrap_text(meas, ctx->nodes[i].label, xp_wcslen(ctx->nodes[i].label), fpx, i == 0, 170, wl, 8, &tw, &th);
        ctx->nodes[i].w = tw + (i == 0 ? 36 : 26);
        ctx->nodes[i].h = th + (i == 0 ? 22 : 14);
        if (ctx->nodes[i].w < 68) ctx->nodes[i].w = 68;
        if (ctx->nodes[i].h < 32) ctx->nodes[i].h = 32;
    }

    mm_compute_sub_h(ctx, 0, 14);
    mm_place(ctx, 0, 26, 24, 48, 14, &max_x);
    sc->width  = max_x + 28;
    sc->height = ctx->nodes[0].sub_h + 48;

    /* 1. Smooth Bezier branches */
    for (i = 1; i < ctx->count; i++) {
        const MmNode* n = &ctx->nodes[i];
        if (n->parent >= 0) {
            const MmNode* par = &ctx->nodes[n->parent];
            int x0 = par->x + par->w;
            int y0 = par->y + par->h / 2;
            int x3 = n->x;
            int y3 = n->y + n->h / 2;
            int mx = (x0 + x3) / 2;
            COLORREF bcol = dth->palette[n->branch_idx % 8];
            diag_cmd_bezier(sc, x0, y0, mx, y0, mx, y3, x3, y3, bcol, (n->parent == 0) ? 3 : 2, DDASH_SOLID);
        }
    }

    /* 2. Nodes */
    for (i = 0; i < ctx->count; i++) {
        const MmNode* n = &ctx->nodes[i];
        COLORREF accent = (i == 0) ? dth->node_stroke : dth->palette[n->branch_idx % 8];
        COLORREF fill   = (i == 0) ? accent : dth->node_fill;
        COLORREF tcol   = (i == 0) ? RGB(255, 255, 255) : dth->node_text;

        if (n->shape == 1) {
            diag_cmd_round_rect(sc, n->x, n->y, n->w, n->h, n->h / 2, 1, fill, 1, accent, 2, DDASH_SOLID);
        } else if (n->shape == 2) {
            diag_cmd_rect(sc, n->x, n->y, n->w, n->h, 1, fill, 1, accent, 2, DDASH_SOLID);
        } else {
            diag_cmd_round_rect(sc, n->x, n->y, n->w, n->h, 8, 1, fill, 1, accent, 2, DDASH_SOLID);
        }
        diag_emit_wrapped_text(sc, meas, n->label, xp_wcslen(n->label),
                               n->x + 8, n->y + 4, n->w - 16, n->h - 8,
                               tcol, i == 0 ? 14 : 12, i == 0 ? 1 : 0, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
    }

    xp_free(ctx);
}
