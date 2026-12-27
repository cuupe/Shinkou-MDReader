#include "../diagram.h"

/* =========================================================================
 * Mermaid Sequence Diagram Compiler (Pure C, Zero-CRT)
 * Supports:
 *  - participant / actor (draws stick figure for actor!) + `as` aliases
 *  - Implicit participant discovery in appearance order
 *  - Messages: ->, -->, ->>, -->>, -x, --x, -), --)
 *  - Self-calls, nested activate/deactivate + +/- shorthands
 *  - Combined fragments: alt/else, loop, opt, par/and, critical/option, break, rect, end
 *  - Note left of / right of / over A,B
 *  - autonumber, dynamic column widths, CJK long message wrapping
 * ========================================================================= */

#define SEQ_MAX_PARTS   32
#define SEQ_MAX_ITEMS   256
#define SEQ_MAX_BLOCKS  48
#define SEQ_MAX_ACTS    128

typedef struct SeqPart {
    WCHAR id[64];
    WCHAR alias[128];
    int   is_actor;
    int   box_w;
    int   cx;      /* computed center X of lifeline */
} SeqPart;

typedef enum SeqItemKind {
    SEQ_MSG = 1,
    SEQ_NOTE,
    SEQ_ACTIVATE,
    SEQ_DEACTIVATE,
    SEQ_BLOCK_START,
    SEQ_BLOCK_DIV,   /* else / and / option */
    SEQ_BLOCK_END
} SeqItemKind;

typedef enum SeqArrowKind {
    SEQ_ARR_SOLID = 0,
    SEQ_ARR_DASHED,
    SEQ_ARR_SOLID_OPEN,
    SEQ_ARR_DASHED_OPEN,
    SEQ_ARR_SOLID_CROSS,
    SEQ_ARR_DASHED_CROSS,
    SEQ_ARR_SOLID_ASYNC,
    SEQ_ARR_DASHED_ASYNC
} SeqArrowKind;

typedef enum SeqNotePos {
    SEQ_NOTE_RIGHT = 0,
    SEQ_NOTE_LEFT,
    SEQ_NOTE_OVER
} SeqNotePos;

typedef struct SeqItem {
    SeqItemKind  kind;
    int          from;
    int          to;
    SeqArrowKind arrow;
    SeqNotePos   note_pos;
    int          activate_delta; /* +1 for ->>+, -1 for -->>- */
    WCHAR        tag[32];        /* alt / loop / opt / par / else / and / rect */
    WCHAR        text[256];
    int          num;            /* autonumber index (1-based, 0=none) */
    int          y;              /* computed y */
    int          h;              /* computed height */
    int          block_id;
} SeqItem;

typedef struct SeqBlock {
    int   parent_id;
    int   start_item;
    int   end_item;
    int   div_y[12];
    WCHAR div_lbl[12][96];
    int   div_count;
    WCHAR tag[32];
    WCHAR label[128];
    int   has_rect_col;
    COLORREF rect_col;
    int   y_top;
    int   y_bot;
    int   depth;
} SeqBlock;

typedef struct SeqActSpan {
    int part;
    int level;
    int y_start;
    int y_end;
} SeqActSpan;

typedef struct SeqCtx {
    SeqPart    parts[SEQ_MAX_PARTS];
    int        part_count;
    SeqItem    items[SEQ_MAX_ITEMS];
    int        item_count;
    SeqBlock   blocks[SEQ_MAX_BLOCKS];
    int        block_count;
    int        blk_stack[16];
    int        blk_sp;
    int        autonumber;
    int        msg_seq;
} SeqCtx;

static void seq_trim(const WCHAR* s, size_t len, const WCHAR** os, size_t* ol) {
    while (len > 0 && (*s == L' ' || *s == L'\t')) { s++; len--; }
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t')) len--;
    *os = s; *ol = len;
}

static int seq_find_or_add(SeqCtx* ctx, const WCHAR* id, size_t len, int is_actor,
                           const WCHAR* alias, size_t alias_len) {
    int i;
    WCHAR buf[64];
    const WCHAR* ts; size_t tl;
    seq_trim(id, len, &ts, &tl);
    if (tl == 0) return -1;
    if (tl > 63) tl = 63;
    memcpy(buf, ts, tl * sizeof(WCHAR));
    buf[tl] = 0;

    for (i = 0; i < ctx->part_count; i++) {
        if (xp_wcscmp(ctx->parts[i].id, buf) == 0) {
            if (is_actor) ctx->parts[i].is_actor = 1;
            if (alias && alias_len > 0) {
                XpWBuf norm;
                xp_wbuf_init(&norm);
                diag_normalize_label(alias, alias_len, &norm);
                if (norm.len > 0) {
                    size_t c = norm.len < 127 ? norm.len : 127;
                    memcpy(ctx->parts[i].alias, norm.data, c * sizeof(WCHAR));
                    ctx->parts[i].alias[c] = 0;
                }
                xp_wbuf_free(&norm);
            }
            return i;
        }
    }
    if (ctx->part_count >= SEQ_MAX_PARTS) return -1;
    i = ctx->part_count++;
    memset(&ctx->parts[i], 0, sizeof(SeqPart));
    xp_wcscpy_s(ctx->parts[i].id, 64, buf);
    xp_wcscpy_s(ctx->parts[i].alias, 128, buf);
    ctx->parts[i].is_actor = is_actor;
    if (alias && alias_len > 0) {
        XpWBuf norm;
        xp_wbuf_init(&norm);
        diag_normalize_label(alias, alias_len, &norm);
        if (norm.len > 0) {
            size_t c = norm.len < 127 ? norm.len : 127;
            memcpy(ctx->parts[i].alias, norm.data, c * sizeof(WCHAR));
            ctx->parts[i].alias[c] = 0;
        }
        xp_wbuf_free(&norm);
    }
    return i;
}

static void draw_actor_box(DiagScene* sc, const DiagMeasurer* meas, const SeqPart* p,
                           int y_top, int box_h, const DiagTheme* dth) {
    if (p->is_actor) {
        int cx = p->cx;
        int hy = y_top + 7;
        /* Crisp stick figure with clean breathing gap above label */
        diag_cmd_ellipse(sc, cx - 6, hy - 6, 12, 12, 1, dth->node_fill, 1, dth->node_stroke, 2, DDASH_SOLID);
        diag_cmd_line(sc, cx, hy + 6, cx, hy + 17, dth->node_stroke, 2, DDASH_SOLID);
        diag_cmd_line(sc, cx - 9, hy + 10, cx + 9, hy + 10, dth->node_stroke, 2, DDASH_SOLID);
        diag_cmd_line(sc, cx, hy + 17, cx - 7, hy + 25, dth->node_stroke, 2, DDASH_SOLID);
        diag_cmd_line(sc, cx, hy + 17, cx + 7, hy + 25, dth->node_stroke, 2, DDASH_SOLID);
        diag_emit_wrapped_text(sc, meas, p->alias, xp_wcslen(p->alias),
                               cx - p->box_w / 2, y_top + 35, p->box_w, box_h - 35,
                               dth->text, 12, 1, 0, DALIGN_CENTER, DVALIGN_TOP);
    } else {
        diag_cmd_round_rect(sc, p->cx - p->box_w / 2, y_top, p->box_w, box_h, 6,
                            1, dth->node_fill, 1, dth->node_stroke, 2, DDASH_SOLID);
        diag_emit_wrapped_text(sc, meas, p->alias, xp_wcslen(p->alias),
                               p->cx - p->box_w / 2 + 8, y_top + 4, p->box_w - 16, box_h - 8,
                               dth->node_text, 13, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
    }
}

/* Match message arrow operators ordered longest-first */
static int match_seq_arrow(const WCHAR* s, size_t rem, SeqArrowKind* out_kind, size_t* out_len) {
    static const struct { const WCHAR* tok; size_t len; SeqArrowKind k; } OPS[] = {
        { L"-->>", 4, SEQ_ARR_DASHED },
        { L"-->",  3, SEQ_ARR_DASHED_OPEN },
        { L"--x",  3, SEQ_ARR_DASHED_CROSS },
        { L"--)",  3, SEQ_ARR_DASHED_ASYNC },
        { L"->>",  3, SEQ_ARR_SOLID },
        { L"->",   2, SEQ_ARR_SOLID_OPEN },
        { L"-x",   2, SEQ_ARR_SOLID_CROSS },
        { L"-)",   2, SEQ_ARR_SOLID_ASYNC }
    };
    size_t i;
    for (i = 0; i < sizeof(OPS) / sizeof(OPS[0]); i++) {
        if (rem >= OPS[i].len && xp_wcsnicmp(s, OPS[i].tok, OPS[i].len) == 0) {
            *out_kind = OPS[i].k;
            *out_len  = OPS[i].len;
            return 1;
        }
    }
    return 0;
}

void diagram_build_sequence(DiagScene* sc, const WCHAR* src, size_t len,
                            const DiagTheme* dth, const DiagMeasurer* meas) {
    SeqCtx* ctx = (SeqCtx*)xp_calloc(1, sizeof(SeqCtx));
    const WCHAR* p = src;
    const WCHAR* end = src + len;
    int i, j;
    int top_h = 44;
    int has_actor = 0;
    int cur_y;
    int left_margin = 28, right_margin = 28, top_margin = 20;
    SeqActSpan acts[SEQ_MAX_ACTS];
    int act_count = 0;
    int act_open_idx[SEQ_MAX_PARTS][6];
    int act_depth[SEQ_MAX_PARTS];

    if (!ctx) return;
    memset(act_depth, 0, sizeof(act_depth));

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

        /* Header */
        if ((le - ls >= 15 && xp_wcsnicmp(ls, L"sequenceDiagram", 15) == 0) ||
            (le - ls >= 8  && xp_wcsnicmp(ls, L"sequence", 8) == 0 && (le - ls == 8 || ls[8] == L' '))) {
            continue;
        }
        if (le - ls == 10 && xp_wcsnicmp(ls, L"autonumber", 10) == 0) {
            ctx->autonumber = 1;
            continue;
        }

        /* participant / actor */
        if ((le - ls > 12 && xp_wcsnicmp(ls, L"participant ", 12) == 0) ||
            (le - ls > 6  && xp_wcsnicmp(ls, L"actor ", 6) == 0)) {
            int is_act = (ls[0] == L'a' || ls[0] == L'A');
            const WCHAR* q = ls + (is_act ? 6 : 12);
            const WCHAR* as_pos = NULL;
            const WCHAR* scan = q;
            while (scan + 4 <= le) {
                if (scan[0] == L' ' && (scan[1] == L'a' || scan[1] == L'A') &&
                    (scan[2] == L's' || scan[2] == L'S') && scan[3] == L' ') {
                    as_pos = scan;
                    break;
                }
                scan++;
            }
            if (as_pos) {
                seq_find_or_add(ctx, q, (size_t)(as_pos - q), is_act, as_pos + 4, (size_t)(le - (as_pos + 4)));
            } else {
                seq_find_or_add(ctx, q, (size_t)(le - q), is_act, NULL, 0);
            }
            continue;
        }

        /* activate / deactivate */
        if (le - ls > 9 && xp_wcsnicmp(ls, L"activate ", 9) == 0) {
            int pi = seq_find_or_add(ctx, ls + 9, (size_t)(le - (ls + 9)), 0, NULL, 0);
            if (pi >= 0 && ctx->item_count < SEQ_MAX_ITEMS) {
                SeqItem* it = &ctx->items[ctx->item_count++];
                it->kind = SEQ_ACTIVATE; it->from = pi;
            }
            continue;
        }
        if (le - ls > 11 && xp_wcsnicmp(ls, L"deactivate ", 11) == 0) {
            int pi = seq_find_or_add(ctx, ls + 11, (size_t)(le - (ls + 11)), 0, NULL, 0);
            if (pi >= 0 && ctx->item_count < SEQ_MAX_ITEMS) {
                SeqItem* it = &ctx->items[ctx->item_count++];
                it->kind = SEQ_DEACTIVATE; it->from = pi;
            }
            continue;
        }

        /* Combined fragment starts: alt, loop, opt, par, critical, break, rect */
        {
            static const WCHAR* BTAGS[] = { L"alt", L"loop", L"opt", L"par", L"critical", L"break", L"rect" };
            int matched = 0;
            size_t ti;
            for (ti = 0; ti < sizeof(BTAGS) / sizeof(BTAGS[0]); ti++) {
                size_t tl = xp_wcslen(BTAGS[ti]);
                if ((size_t)(le - ls) >= tl && xp_wcsnicmp(ls, BTAGS[ti], tl) == 0 &&
                    ((size_t)(le - ls) == tl || ls[tl] == L' ' || ls[tl] == L'\t')) {
                    if (ctx->block_count < SEQ_MAX_BLOCKS && ctx->blk_sp < 16 && ctx->item_count < SEQ_MAX_ITEMS) {
                        int bid = ctx->block_count++;
                        SeqBlock* sb = &ctx->blocks[bid];
                        const WCHAR* rs; size_t rl;
                        SeqItem* it = &ctx->items[ctx->item_count++];
                        memset(sb, 0, sizeof(*sb));
                        sb->parent_id = (ctx->blk_sp > 0) ? ctx->blk_stack[ctx->blk_sp - 1] : -1;
                        sb->depth = ctx->blk_sp;
                        xp_wcscpy_s(sb->tag, 32, BTAGS[ti]);
                        seq_trim(ls + tl, (size_t)(le - (ls + tl)), &rs, &rl);
                        if (xp_wcsicmp(BTAGS[ti], L"rect") == 0) {
                            COLORREF rc;
                            if (diag_parse_color(rs, rl, &rc)) { sb->has_rect_col = 1; sb->rect_col = rc; }
                        } else if (rl > 0) {
                            size_t c = rl < 127 ? rl : 127;
                            memcpy(sb->label, rs, c * sizeof(WCHAR));
                            sb->label[c] = 0;
                        }
                        ctx->blk_stack[ctx->blk_sp++] = bid;
                        it->kind = SEQ_BLOCK_START;
                        it->block_id = bid;
                    }
                    matched = 1;
                    break;
                }
            }
            if (matched) continue;
        }

        /* Fragment divider: else / and / option */
        if ((le - ls >= 4 && xp_wcsnicmp(ls, L"else", 4) == 0 && (le - ls == 4 || ls[4] == L' ')) ||
            (le - ls >= 3 && xp_wcsnicmp(ls, L"and", 3) == 0 && (le - ls == 3 || ls[3] == L' ')) ||
            (le - ls >= 6 && xp_wcsnicmp(ls, L"option", 6) == 0 && (le - ls == 6 || ls[6] == L' '))) {
            if (ctx->blk_sp > 0 && ctx->item_count < SEQ_MAX_ITEMS) {
                SeqItem* it = &ctx->items[ctx->item_count++];
                const WCHAR* q = ls;
                const WCHAR* rs; size_t rl;
                while (q < le && *q != L' ' && *q != L'\t') q++;
                seq_trim(q, (size_t)(le - q), &rs, &rl);
                it->kind = SEQ_BLOCK_DIV;
                it->block_id = ctx->blk_stack[ctx->blk_sp - 1];
                if (rl > 0) {
                    size_t c = rl < 255 ? rl : 255;
                    memcpy(it->text, rs, c * sizeof(WCHAR));
                    it->text[c] = 0;
                }
            }
            continue;
        }

        /* end */
        if (le - ls == 3 && xp_wcsnicmp(ls, L"end", 3) == 0) {
            if (ctx->blk_sp > 0 && ctx->item_count < SEQ_MAX_ITEMS) {
                SeqItem* it = &ctx->items[ctx->item_count++];
                it->kind = SEQ_BLOCK_END;
                it->block_id = ctx->blk_stack[--ctx->blk_sp];
            }
            continue;
        }

        /* Note left of / right of / over */
        if (le - ls > 5 && xp_wcsnicmp(ls, L"Note ", 5) == 0) {
            const WCHAR* q = ls + 5;
            const WCHAR* col = q;
            SeqNotePos npos = SEQ_NOTE_RIGHT;
            while (col < le && *col != L':') col++;
            while (q < col && (*q == L' ' || *q == L'\t')) q++;
            if (col - q >= 8 && xp_wcsnicmp(q, L"left of ", 8) == 0) { npos = SEQ_NOTE_LEFT; q += 8; }
            else if (col - q >= 9 && xp_wcsnicmp(q, L"right of ", 9) == 0) { npos = SEQ_NOTE_RIGHT; q += 9; }
            else if (col - q >= 5 && xp_wcsnicmp(q, L"over ", 5) == 0) { npos = SEQ_NOTE_OVER; q += 5; }

            if (ctx->item_count < SEQ_MAX_ITEMS) {
                const WCHAR* comma = q;
                int p1, p2;
                while (comma < col && *comma != L',') comma++;
                p1 = seq_find_or_add(ctx, q, (size_t)(comma - q), 0, NULL, 0);
                p2 = (comma < col) ? seq_find_or_add(ctx, comma + 1, (size_t)(col - (comma + 1)), 0, NULL, 0) : p1;
                if (p1 >= 0) {
                    SeqItem* it = &ctx->items[ctx->item_count++];
                    it->kind = SEQ_NOTE;
                    it->note_pos = npos;
                    it->from = p1;
                    it->to   = (p2 >= 0) ? p2 : p1;
                    if (col < le && *col == L':') {
                        const WCHAR* ts; size_t tl;
                        XpWBuf norm;
                        seq_trim(col + 1, (size_t)(le - (col + 1)), &ts, &tl);
                        xp_wbuf_init(&norm);
                        diag_normalize_label(ts, tl, &norm);
                        if (norm.len > 0) {
                            size_t c = norm.len < 255 ? norm.len : 255;
                            memcpy(it->text, norm.data, c * sizeof(WCHAR));
                            it->text[c] = 0;
                        }
                        xp_wbuf_free(&norm);
                    }
                }
            }
            continue;
        }

        /* Message: A ->> B : text */
        {
            const WCHAR* scan = ls;
            const WCHAR* arr_pos = NULL;
            SeqArrowKind ak = SEQ_ARR_SOLID;
            size_t alen = 0;
            while (scan < le && *scan != L':') {
                if (*scan == L'-' && match_seq_arrow(scan, (size_t)(le - scan), &ak, &alen)) {
                    arr_pos = scan;
                    break;
                }
                scan++;
            }
            if (arr_pos && arr_pos > ls && ctx->item_count < SEQ_MAX_ITEMS) {
                const WCHAR* rhs = arr_pos + alen;
                int act_d = 0;
                const WCHAR* col;
                int pf, pt;
                if (rhs < le && *rhs == L'+') { act_d = 1; rhs++; }
                else if (rhs < le && *rhs == L'-') { act_d = -1; rhs++; }
                col = rhs;
                while (col < le && *col != L':') col++;
                pf = seq_find_or_add(ctx, ls, (size_t)(arr_pos - ls), 0, NULL, 0);
                pt = seq_find_or_add(ctx, rhs, (size_t)(col - rhs), 0, NULL, 0);
                if (pf >= 0 && pt >= 0) {
                    SeqItem* it = &ctx->items[ctx->item_count++];
                    it->kind = SEQ_MSG;
                    it->from = pf;
                    it->to   = pt;
                    it->arrow = ak;
                    it->activate_delta = act_d;
                    if (ctx->autonumber) it->num = ++ctx->msg_seq;
                    if (col < le && *col == L':') {
                        const WCHAR* ts; size_t tl;
                        XpWBuf norm;
                        seq_trim(col + 1, (size_t)(le - (col + 1)), &ts, &tl);
                        xp_wbuf_init(&norm);
                        diag_normalize_label(ts, tl, &norm);
                        if (norm.len > 0) {
                            size_t c = norm.len < 255 ? norm.len : 255;
                            memcpy(it->text, norm.data, c * sizeof(WCHAR));
                            it->text[c] = 0;
                        }
                        xp_wbuf_free(&norm);
                    }
                }
            }
        }
    }

    if (ctx->part_count == 0) {
        diag_set_error(sc, 1, 1, L"No participants found in sequence diagram.");
        xp_free(ctx);
        return;
    }

    /* Compute participant box widths & header height */
    for (i = 0; i < ctx->part_count; i++) {
        DiagWrapLine wl[6];
        int tw = 0, th = 0;
        diag_wrap_text(meas, ctx->parts[i].alias, xp_wcslen(ctx->parts[i].alias),
                       13, 1, 140, wl, 6, &tw, &th);
        ctx->parts[i].box_w = tw + 28;
        if (ctx->parts[i].box_w < 84) ctx->parts[i].box_w = 84;
        if (ctx->parts[i].is_actor) {
            has_actor = 1;
            if (th + 46 > top_h) top_h = th + 46;
        } else {
            if (th + 18 > top_h) top_h = th + 18;
        }
    }
    (void)has_actor;

    /* Compute dynamic horizontal column spacing from box widths + message label widths */
    {
        int gap[SEQ_MAX_PARTS];
        int x;
        for (i = 0; i < ctx->part_count; i++) gap[i] = 136;

        for (i = 0; i + 1 < ctx->part_count; i++) {
            int min_g = (ctx->parts[i].box_w + ctx->parts[i + 1].box_w) / 2 + 28;
            if (min_g > gap[i]) gap[i] = min_g;
        }

        for (i = 0; i < ctx->item_count; i++) {
            const SeqItem* it = &ctx->items[i];
            if (it->kind == SEQ_MSG && it->from != it->to) {
                int lo = it->from < it->to ? it->from : it->to;
                int hi = it->from < it->to ? it->to : it->from;
                int tw = 0, th = 0;
                DiagWrapLine wl[8];
                diag_wrap_text(meas, it->text, xp_wcslen(it->text), 12, 0, 210, wl, 8, &tw, &th);
                tw += (it->num > 0 ? 48 : 30);
                if (hi == lo + 1 && tw > gap[lo]) gap[lo] = tw;
                else if (hi > lo + 1) {
                    int span = 0, k;
                    for (k = lo; k < hi; k++) span += gap[k];
                    if (tw > span) {
                        int add = (tw - span) / (hi - lo) + 1;
                        for (k = lo; k < hi; k++) gap[k] += add;
                    }
                }
            }
        }

        /* Ensure room on left/right if notes sit outside leftmost/rightmost participant */
        for (i = 0; i < ctx->item_count; i++) {
            const SeqItem* it = &ctx->items[i];
            if (it->kind == SEQ_NOTE) {
                if (it->note_pos == SEQ_NOTE_LEFT && it->from == 0 && left_margin < 150) left_margin = 150;
                if (it->note_pos == SEQ_NOTE_RIGHT && it->from == ctx->part_count - 1 && right_margin < 150) right_margin = 150;
            }
            if (it->kind == SEQ_MSG && it->from == it->to && it->from == ctx->part_count - 1) {
                if (right_margin < 150) right_margin = 150;
            }
        }

        x = left_margin + ctx->parts[0].box_w / 2;
        for (i = 0; i < ctx->part_count; i++) {
            ctx->parts[i].cx = x;
            if (i + 1 < ctx->part_count) x += gap[i];
        }
        sc->width = x + ctx->parts[ctx->part_count - 1].box_w / 2 + right_margin;
    }

    /* Vertical layout pass + activation bar collection */
    cur_y = top_margin + top_h + 24;
    for (i = 0; i < ctx->item_count; i++) {
        SeqItem* it = &ctx->items[i];
        if (it->kind == SEQ_BLOCK_START) {
            SeqBlock* sb = &ctx->blocks[it->block_id];
            sb->y_top = cur_y;
            cur_y += 30;
        } else if (it->kind == SEQ_BLOCK_DIV) {
            SeqBlock* sb = &ctx->blocks[it->block_id];
            if (sb->div_count < 12) {
                sb->div_y[sb->div_count] = cur_y;
                xp_wcscpy_s(sb->div_lbl[sb->div_count], 96, it->text);
                sb->div_count++;
            }
            cur_y += 26;
        } else if (it->kind == SEQ_BLOCK_END) {
            SeqBlock* sb = &ctx->blocks[it->block_id];
            cur_y += 10;
            sb->y_bot = cur_y;
            cur_y += 12;
        } else if (it->kind == SEQ_ACTIVATE) {
            int p_id = it->from;
            if (act_depth[p_id] < 6 && act_count < SEQ_MAX_ACTS) {
                int ai = act_count++;
                acts[ai].part    = p_id;
                acts[ai].level   = act_depth[p_id];
                acts[ai].y_start = cur_y - 8;
                acts[ai].y_end   = 0;
                act_open_idx[p_id][act_depth[p_id]++] = ai;
            }
        } else if (it->kind == SEQ_DEACTIVATE) {
            int p_id = it->from;
            if (act_depth[p_id] > 0) {
                int ai = act_open_idx[p_id][--act_depth[p_id]];
                acts[ai].y_end = cur_y - 4;
            }
        } else if (it->kind == SEQ_NOTE) {
            DiagWrapLine wl[12];
            int tw = 0, th = 0;
            diag_wrap_text(meas, it->text, xp_wcslen(it->text), 12, 0, 150, wl, 12, &tw, &th);
            it->y = cur_y;
            it->h = th + 16;
            if (it->h < 30) it->h = 30;
            cur_y += it->h + 14;
        } else if (it->kind == SEQ_MSG) {
            DiagWrapLine wl[8];
            int tw = 0, th = 0;
            int max_w = (it->from == it->to) ? 140 : 210;
            diag_wrap_text(meas, it->text, xp_wcslen(it->text), 12, 0, max_w, wl, 8, &tw, &th);
            if (it->from == it->to) {
                it->y = cur_y + th + 6;
                it->h = 26;
                cur_y = it->y + it->h + 18;
            } else {
                it->y = cur_y + th + 8;
                it->h = 12;
                cur_y = it->y + 22;
            }
            if (it->activate_delta > 0 && act_depth[it->to] < 6 && act_count < SEQ_MAX_ACTS) {
                int ai = act_count++;
                acts[ai].part    = it->to;
                acts[ai].level   = act_depth[it->to];
                acts[ai].y_start = it->y;
                acts[ai].y_end   = 0;
                act_open_idx[it->to][act_depth[it->to]++] = ai;
            } else if (it->activate_delta < 0 && act_depth[it->from] > 0) {
                int ai = act_open_idx[it->from][--act_depth[it->from]];
                acts[ai].y_end = it->y;
            }
        }
    }

    /* Close any unclosed activations/blocks gracefully */
    for (i = 0; i < act_count; i++) {
        if (acts[i].y_end <= acts[i].y_start) acts[i].y_end = cur_y;
    }
    for (i = 0; i < ctx->block_count; i++) {
        if (ctx->blocks[i].y_bot <= ctx->blocks[i].y_top) ctx->blocks[i].y_bot = cur_y;
    }

    sc->height = cur_y + 18 + top_h + 18;

    /* 1. Draw combined fragment frames (alt/loop/opt/par/rect) behind lifelines */
    for (i = 0; i < ctx->block_count; i++) {
        const SeqBlock* sb = &ctx->blocks[i];
        int pad = 16 + sb->depth * 8;
        int bx = left_margin - 12 + sb->depth * 8;
        int bw = sc->width - bx - (right_margin - 12) - sb->depth * 8;
        int bh = sb->y_bot - sb->y_top;
        if (bw < 100) { bx = 12; bw = sc->width - 24; }
        (void)pad;

        if (sb->has_rect_col) {
            diag_cmd_rect(sc, bx, sb->y_top, bw, bh, 1, sb->rect_col, 1, dth->cluster_stroke, 1, DDASH_SOLID);
        } else {
            int tag_w = (int)xp_wcslen(sb->tag) * 9 + 24;
            DiagPoint tag_poly[5];
            if (tag_w < 54) tag_w = 54;
            diag_cmd_round_rect(sc, bx, sb->y_top, bw, bh, 4, 1, dth->cluster_fill, 1, dth->cluster_stroke, 1, DDASH_SOLID);
            /* Pentagon tag badge at top-left */
            tag_poly[0].x = bx;          tag_poly[0].y = sb->y_top;
            tag_poly[1].x = bx + tag_w;  tag_poly[1].y = sb->y_top;
            tag_poly[2].x = bx + tag_w;  tag_poly[2].y = sb->y_top + 14;
            tag_poly[3].x = bx + tag_w - 8; tag_poly[3].y = sb->y_top + 22;
            tag_poly[4].x = bx;          tag_poly[4].y = sb->y_top + 22;
            diag_cmd_polygon(sc, tag_poly, 5, 1, dth->node_fill, 1, dth->cluster_stroke, 1, DDASH_SOLID);
            diag_cmd_text(sc, bx + 4, sb->y_top + 1, tag_w - 10, 20,
                          sb->tag, xp_wcslen(sb->tag), dth->node_stroke, 11, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
            if (sb->label[0]) {
                WCHAR flbl[140];
                xp_wcscpy_s(flbl, 140, L"[");
                xp_wcscat_s(flbl, 140, sb->label);
                xp_wcscat_s(flbl, 140, L"]");
                diag_cmd_text(sc, bx + tag_w + 8, sb->y_top + 2, bw - tag_w - 16, 20,
                              flbl, xp_wcslen(flbl), dth->text, 12, 1, 0, DALIGN_LEFT, DVALIGN_MIDDLE);
            }
            for (j = 0; j < sb->div_count; j++) {
                diag_cmd_line(sc, bx, sb->div_y[j], bx + bw, sb->div_y[j], dth->cluster_stroke, 1, DDASH_DASHED);
                if (sb->div_lbl[j][0]) {
                    WCHAR dlbl[110];
                    xp_wcscpy_s(dlbl, 110, L"[");
                    xp_wcscat_s(dlbl, 110, sb->div_lbl[j]);
                    xp_wcscat_s(dlbl, 110, L"]");
                    diag_cmd_text(sc, bx + 10, sb->div_y[j] + 3, bw - 20, 18,
                                  dlbl, xp_wcslen(dlbl), dth->text_muted, 11, 1, 0, DALIGN_LEFT, DVALIGN_MIDDLE);
                }
            }
        }
    }

    /* 2. Draw vertical dashed lifelines */
    for (i = 0; i < ctx->part_count; i++) {
        diag_cmd_line(sc, ctx->parts[i].cx, top_margin + top_h,
                      ctx->parts[i].cx, cur_y + 18, dth->cluster_stroke, 1, DDASH_DASHED);
    }

    /* 3. Draw activation bars */
    for (i = 0; i < act_count; i++) {
        int cx = ctx->parts[acts[i].part].cx + acts[i].level * 6;
        diag_cmd_rect(sc, cx - 5, acts[i].y_start, 10, acts[i].y_end - acts[i].y_start,
                      1, dth->node_alt_fill, 1, dth->node_alt_stroke, 1, DDASH_SOLID);
    }

    /* 4. Draw top & bottom participant boxes / actors */
    for (i = 0; i < ctx->part_count; i++) {
        draw_actor_box(sc, meas, &ctx->parts[i], top_margin, top_h, dth);
        draw_actor_box(sc, meas, &ctx->parts[i], cur_y + 18, top_h, dth);
    }

    /* 5. Draw messages & notes */
    for (i = 0; i < ctx->item_count; i++) {
        const SeqItem* it = &ctx->items[i];
        if (it->kind == SEQ_NOTE) {
            int nx, nw;
            if (it->note_pos == SEQ_NOTE_LEFT) {
                nw = 136;
                nx = ctx->parts[it->from].cx - nw - 14;
            } else if (it->note_pos == SEQ_NOTE_RIGHT) {
                nw = 136;
                nx = ctx->parts[it->from].cx + 14;
            } else {
                int lo = it->from < it->to ? it->from : it->to;
                int hi = it->from < it->to ? it->to : it->from;
                if (lo == hi) {
                    nw = 152;
                    nx = ctx->parts[lo].cx - nw / 2;
                } else {
                    nx = ctx->parts[lo].cx - 24;
                    nw = ctx->parts[hi].cx - ctx->parts[lo].cx + 48;
                }
            }
            if (nx < 8) nx = 8;
            /* Folded corner note polygon */
            {
                DiagPoint poly[5];
                int fold = 9;
                poly[0].x = nx;            poly[0].y = it->y;
                poly[1].x = nx + nw - fold; poly[1].y = it->y;
                poly[2].x = nx + nw;       poly[2].y = it->y + fold;
                poly[3].x = nx + nw;       poly[3].y = it->y + it->h;
                poly[4].x = nx;            poly[4].y = it->y + it->h;
                diag_cmd_polygon(sc, poly, 5, 1, dth->note_fill, 1, dth->note_stroke, 1, DDASH_SOLID);
                diag_cmd_line(sc, nx + nw - fold, it->y, nx + nw - fold, it->y + fold, dth->note_stroke, 1, DDASH_SOLID);
                diag_cmd_line(sc, nx + nw - fold, it->y + fold, nx + nw, it->y + fold, dth->note_stroke, 1, DDASH_SOLID);
            }
            diag_emit_wrapped_text(sc, meas, it->text, xp_wcslen(it->text),
                                   nx + 8, it->y + 4, nw - 18, it->h - 8,
                                   dth->text, 12, 0, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
        } else if (it->kind == SEQ_MSG) {
            int fx = ctx->parts[it->from].cx;
            int tx = ctx->parts[it->to].cx;
            DiagDashStyle dash = (it->arrow == SEQ_ARR_DASHED || it->arrow == SEQ_ARR_DASHED_OPEN ||
                                  it->arrow == SEQ_ARR_DASHED_CROSS || it->arrow == SEQ_ARR_DASHED_ASYNC)
                                 ? DDASH_DASHED : DDASH_SOLID;

            if (it->from == it->to) {
                /* Self-call loop */
                DiagPoint lp[4];
                lp[0].x = fx;      lp[0].y = it->y;
                lp[1].x = fx + 40; lp[1].y = it->y;
                lp[2].x = fx + 40; lp[2].y = it->y + it->h;
                lp[3].x = fx;      lp[3].y = it->y + it->h;
                diag_cmd_polyline(sc, lp, 4, dth->edge_col, 2, dash);
                diag_emit_arrowhead(sc, fx + 40, it->y + it->h, fx, it->y + it->h, dth->edge_col, 9, 1);
                if (it->text[0]) {
                    diag_emit_wrapped_text(sc, meas, it->text, xp_wcslen(it->text),
                                           fx + 8, it->y - 22, 140, 20,
                                           dth->text, 12, 0, 0, DALIGN_LEFT, DVALIGN_BOTTOM);
                }
            } else {
                int lo_x = fx < tx ? fx : tx;
                int hi_x = fx < tx ? tx : fx;
                diag_cmd_line(sc, fx, it->y, tx, it->y, dth->edge_col, 2, dash);

                if (it->arrow == SEQ_ARR_SOLID_CROSS || it->arrow == SEQ_ARR_DASHED_CROSS) {
                    diag_emit_cross_head(sc, tx + (fx < tx ? -8 : 8), it->y, 5, dth->edge_col);
                } else if (it->arrow == SEQ_ARR_SOLID_ASYNC || it->arrow == SEQ_ARR_DASHED_ASYNC ||
                           it->arrow == SEQ_ARR_SOLID_OPEN || it->arrow == SEQ_ARR_DASHED_OPEN) {
                    diag_emit_arrowhead(sc, fx, it->y, tx, it->y, dth->edge_col, 9, 0);
                } else {
                    diag_emit_arrowhead(sc, fx, it->y, tx, it->y, dth->edge_col, 9, 1);
                }

                if (it->num > 0) {
                    WCHAR nb[12];
                    int bx = fx + (fx < tx ? 14 : -14);
                    xp_int_to_wstr(it->num, nb, 12);
                    diag_cmd_ellipse(sc, bx - 9, it->y - 9, 18, 18, 1, dth->node_stroke, 0, 0, 0, DDASH_SOLID);
                    diag_cmd_text(sc, bx - 9, it->y - 9, 18, 18, nb, xp_wcslen(nb),
                                  RGB(255, 255, 255), 10, 1, 0, DALIGN_CENTER, DVALIGN_MIDDLE);
                }

                if (it->text[0]) {
                    diag_emit_wrapped_text(sc, meas, it->text, xp_wcslen(it->text),
                                           lo_x + 8, it->y - 26, hi_x - lo_x - 16, 22,
                                           dth->text, 12, 0, 0, DALIGN_CENTER, DVALIGN_BOTTOM);
                }
            }
        }
    }

    xp_free(ctx);
}
