#include "md_doc.h"
#include "md4c.h"
#include "entity.h"
#include "diagram/diagram.h"

/* =========================================================================
 * Array growth helper
 * ========================================================================= */
static int grow_array(void** ptr, uint32_t* cap, uint32_t need, size_t elem_sz) {
    uint32_t ncap;
    void* np;
    if (need <= *cap) return 1;
    ncap = *cap ? (*cap * 2) : 32;
    while (ncap < need) ncap *= 2;
    np = xp_realloc(*ptr, (size_t)ncap * elem_sz);
    if (!np) return 0;
    *ptr = np;
    *cap = ncap;
    return 1;
}

static uint32_t pool_add_wstr(MdDoc* doc, const WCHAR* s, size_t len) {
    uint32_t off = (uint32_t)doc->pool.len;
    if (len > 0) xp_wbuf_append(&doc->pool, s, len);
    xp_wbuf_append_ch(&doc->pool, 0);
    return off;
}

static uint32_t pool_add_utf8(MdDoc* doc, const char* s, size_t len, uint32_t* out_len) {
    uint32_t off = (uint32_t)doc->pool.len;
    if (len > 0) xp_wbuf_append_utf8(&doc->pool, s, len);
    if (out_len) *out_len = (uint32_t)(doc->pool.len - off);
    xp_wbuf_append_ch(&doc->pool, 0);
    return off;
}

/* =========================================================================
 * HTML5 Entity Decoder (using MD4C's full entity table + numeric entities)
 * ========================================================================= */
static void append_decoded_entity(XpWBuf* out, const char* text, size_t size) {
    if (size >= 3 && text[0] == '&' && text[1] == '#') {
        unsigned int cp = 0;
        size_t i = 2;
        if (i < size && (text[i] == 'x' || text[i] == 'X')) {
            i++;
            while (i < size && text[i] != ';') {
                char c = text[i++];
                cp <<= 4;
                if (c >= '0' && c <= '9') cp |= (unsigned int)(c - '0');
                else if (c >= 'a' && c <= 'f') cp |= (unsigned int)(c - 'a' + 10);
                else if (c >= 'A' && c <= 'F') cp |= (unsigned int)(c - 'A' + 10);
            }
        } else {
            while (i < size && text[i] != ';') {
                char c = text[i++];
                if (c >= '0' && c <= '9') cp = cp * 10u + (unsigned int)(c - '0');
            }
        }
        xp_wbuf_append_codepoint(out, cp);
        return;
    }
    {
        const ENTITY* ent = entity_lookup(text, size);
        if (ent) {
            xp_wbuf_append_codepoint(out, ent->codepoints[0]);
            if (ent->codepoints[1] != 0) {
                xp_wbuf_append_codepoint(out, ent->codepoints[1]);
            }
            return;
        }
    }
    xp_wbuf_append_utf8(out, text, size);
}

static void decode_md_attribute(XpWBuf* out, const MD_ATTRIBUTE* attr) {
    int i;
    if (!attr || !attr->text || attr->size == 0) return;
    if (!attr->substr_offsets || !attr->substr_types) {
        xp_wbuf_append_utf8(out, attr->text, attr->size);
        return;
    }
    for (i = 0; attr->substr_offsets[i] < attr->size; i++) {
        MD_OFFSET beg = attr->substr_offsets[i];
        MD_OFFSET end = attr->substr_offsets[i + 1];
        MD_TEXTTYPE t = attr->substr_types[i];
        if (t == MD_TEXT_NULLCHAR) {
            xp_wbuf_append_ch(out, 0xFFFD);
        } else if (t == MD_TEXT_ENTITY) {
            append_decoded_entity(out, attr->text + beg, end - beg);
        } else {
            xp_wbuf_append_utf8(out, attr->text + beg, end - beg);
        }
    }
}

/* =========================================================================
 * Anchor Slug Generator (GitHub-style lowercase hyphenated slugs)
 * ========================================================================= */
static void make_slug(const WCHAR* src, size_t len, XpWBuf* out) {
    size_t i;
    int last_dash = 0;
    for (i = 0; i < len; i++) {
        WCHAR c = src[i];
        if (c >= L'A' && c <= L'Z') {
            xp_wbuf_append_ch(out, (WCHAR)(c + (L'a' - L'A')));
            last_dash = 0;
        } else if ((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'_' || c >= 0x80) {
            /* Keep ASCII alnum, underscore, and CJK/Unicode letters */
            if (c == 0x3000 || c == 0xFF0C || c == 0x3002 || c == 0xFF1A || c == 0xFF1B) {
                /* Skip common CJK punctuation in slugs */
                continue;
            }
            xp_wbuf_append_ch(out, c);
            last_dash = 0;
        } else if (c == L' ' || c == L'-' || c == L'\t') {
            if (!last_dash && out->len > 0) {
                xp_wbuf_append_ch(out, L'-');
                last_dash = 1;
            }
        }
    }
    while (out->len > 0 && out->data[out->len - 1] == L'-') {
        out->len--;
        out->data[out->len] = 0;
    }
}

/* =========================================================================
 * Parser Builder Context
 * ========================================================================= */
typedef struct ListCtx {
    uint8_t  is_ol;
    uint8_t  is_tight;
    uint32_t next_num;
    uint8_t  li_has_emitted_marker;
    uint8_t  li_is_task;
    uint8_t  li_task_checked;
} ListCtx;

typedef struct SlugSlot {
    uint32_t hash;
    uint32_t off;
    uint32_t len;
    uint32_t count;
} SlugSlot;

typedef struct ParseCtx {
    MdDoc*       doc;
    int          cur_block;       /* index in doc->blocks, or -1 */
    int          in_table;
    int          in_table_head;
    int          cur_row;
    int          cur_cell;
    int          in_code;
    XpWBuf       code_buf;        /* collects raw code block text */
    int          in_img;
    int32_t      cur_img_idx;
    XpWBuf       img_alt_buf;
    int          in_math_display;
    XpWBuf       math_buf;
    int          in_html_block;
    XpWBuf       html_buf;

    /* Reusable scratch buffers & O(1) heading slug dedup hash table (zero per-token alloc!) */
    XpWBuf       tmp_wbuf;
    XpWBuf       tmp_slug;
    SlugSlot*    slug_ht;
    uint32_t     slug_ht_cap;
    uint32_t     slug_ht_cnt;

    /* Nesting stacks */
    uint8_t      quote_depth;
    uint8_t      admon_stack[8];
    uint8_t      admon_emitted[8];
    int          admon_depth;

    ListCtx      list_stack[16];
    int          list_depth;

    /* Inline style state */
    uint32_t     style_mask;
    int          style_counts[16]; /* ref counts for nested em/strong/etc */
    int32_t      link_stack[8];
    int          link_depth;

    /* Footnotes */
    int          in_footnote_def;
    uint32_t     cur_footnote_id;
    int          footnote_first_block;
    int          footnote_sep_emitted;
} ParseCtx;

static uint32_t slug_hash_ci(const WCHAR* s, size_t len) {
    uint32_t h = 2166136261u;
    size_t i;
    for (i = 0; i < len; i++) {
        WCHAR c = xp_towlower(s[i]);
        h ^= (uint32_t)c;
        h *= 16777619u;
    }
    return h ? h : 1u;
}

static int slug_ht_grow(ParseCtx* c) {
    uint32_t ncap = c->slug_ht_cap ? (c->slug_ht_cap * 2u) : 128u;
    SlugSlot* nt = (SlugSlot*)xp_calloc(ncap, sizeof(SlugSlot));
    uint32_t i;
    if (!nt) return 0;
    for (i = 0; i < c->slug_ht_cap; i++) {
        if (c->slug_ht[i].hash) {
            uint32_t mask = ncap - 1u;
            uint32_t idx = c->slug_ht[i].hash & mask;
            while (nt[idx].hash) idx = (idx + 1u) & mask;
            nt[idx] = c->slug_ht[i];
        }
    }
    xp_free(c->slug_ht);
    c->slug_ht = nt;
    c->slug_ht_cap = ncap;
    return 1;
}

/* Returns duplicate index (0 for first occurrence, 1 for second -> "-1", etc.) in O(1) */
static uint32_t slug_ht_register(ParseCtx* c, const WCHAR* slug, size_t len, uint32_t* out_stored_off) {
    MdDoc* doc = c->doc;
    uint32_t h, mask, idx;
    if (len == 0) {
        if (out_stored_off) *out_stored_off = 0;
        return 0;
    }
    if (c->slug_ht_cap == 0 || (c->slug_ht_cnt + 1u) * 2u >= c->slug_ht_cap) {
        if (!slug_ht_grow(c)) return 0;
    }
    h = slug_hash_ci(slug, len);
    mask = c->slug_ht_cap - 1u;
    idx = h & mask;
    while (c->slug_ht[idx].hash) {
        if (c->slug_ht[idx].hash == h &&
            c->slug_ht[idx].len == (uint32_t)len &&
            xp_wcsnicmp(doc->pool.data + c->slug_ht[idx].off, slug, len) == 0) {
            uint32_t dup = c->slug_ht[idx].count++;
            if (out_stored_off) *out_stored_off = c->slug_ht[idx].off;
            return dup;
        }
        idx = (idx + 1u) & mask;
    }
    {
        uint32_t off = pool_add_wstr(doc, slug, len);
        c->slug_ht[idx].hash  = h;
        c->slug_ht[idx].off   = off;
        c->slug_ht[idx].len   = (uint32_t)len;
        c->slug_ht[idx].count = 1u;
        c->slug_ht_cnt++;
        if (out_stored_off) *out_stored_off = off;
        return 0;
    }
}

static int alloc_block(ParseCtx* c, DocBlockType type) {
    MdDoc* doc = c->doc;
    DocBlock* b;
    if (!grow_array((void**)&doc->blocks, &doc->block_cap, doc->block_count + 1, sizeof(DocBlock))) {
        return -1;
    }
    b = &doc->blocks[doc->block_count];
    memset(b, 0, sizeof(*b));
    b->type = type;
    b->quote_depth = c->quote_depth;
    b->list_depth  = (uint8_t)(c->list_depth > 8 ? 8 : c->list_depth);
    b->run_start   = doc->run_count;
    b->run_count   = 0;

    if (c->admon_depth > 0) {
        int top = c->admon_depth - 1;
        b->admon_type = c->admon_stack[top];
        if (!c->admon_emitted[top]) {
            b->admon_is_first = 1;
            c->admon_emitted[top] = 1;
        }
    }

    if (c->list_depth > 0) {
        ListCtx* lc = &c->list_stack[c->list_depth - 1];
        b->is_tight_list = lc->is_tight;
        if (!lc->li_has_emitted_marker) {
            lc->li_has_emitted_marker = 1;
            if (lc->li_is_task) {
                b->list_marker = lc->li_task_checked ? MARKER_TASK_CHECKED : MARKER_TASK_UNCHECKED;
            } else if (lc->is_ol) {
                b->list_marker = MARKER_OL;
                b->list_number = lc->next_num++;
            } else {
                b->list_marker = MARKER_UL;
            }
        }
    }

    if (c->in_footnote_def) {
        b->is_footnote_def = 1;
        if (c->footnote_first_block) {
            b->footnote_id = c->cur_footnote_id;
            c->footnote_first_block = 0;
        }
    }

    return (int)(doc->block_count++);
}

static void add_run_w(ParseCtx* c, const WCHAR* text, size_t len, uint32_t style, int32_t link_idx, int32_t img_idx) {
    MdDoc* doc = c->doc;
    DocRun* r;

    /* Tight list items in MD4C emit text/spans directly inside MD_BLOCK_LI without MD_BLOCK_P */
    if (c->cur_cell < 0 && c->cur_block < 0) {
        c->cur_block = alloc_block(c, BLK_PARAGRAPH);
        if (c->cur_block < 0) return;
    }

    /* Count words/chars for status bar stats */
    if (len > 0 && !(style & RUN_HARD_BREAK)) {
        size_t i;
        int in_word = 0;
        doc->char_count += (uint32_t)len;
        for (i = 0; i < len; i++) {
            WCHAR ch = text[i];
            if (ch >= 0x4E00 && ch <= 0x9FFF) {
                doc->word_count++;
                in_word = 0;
            } else if (ch == L' ' || ch == L'\t' || ch == L'\r' || ch == L'\n') {
                in_word = 0;
            } else if (!in_word) {
                doc->word_count++;
                in_word = 1;
            }
        }
    }

    if (!grow_array((void**)&doc->runs, &doc->run_cap, doc->run_count + 1, sizeof(DocRun))) return;

    /* Coalesce with previous run if identical style/link/img and not special break/image */
    if (!(style & (RUN_HARD_BREAK | RUN_IMAGE)) && len > 0) {
        uint32_t target_cnt = 0;
        if (c->cur_cell >= 0) target_cnt = doc->table_cells[c->cur_cell].run_count;
        else if (c->cur_block >= 0) target_cnt = doc->blocks[c->cur_block].run_count;

        if (target_cnt > 0) {
            DocRun* prev = &doc->runs[doc->run_count - 1];
            if (prev->style == style && prev->link_idx == link_idx && prev->img_idx == img_idx &&
                prev->text_off + prev->text_len + 1 == doc->pool.len) {
                /* Overwrite trailing NUL and extend contiguous slice */
                doc->pool.len--;
                xp_wbuf_append(&doc->pool, text, len);
                xp_wbuf_append_ch(&doc->pool, 0);
                prev->text_len += (uint32_t)len;
                return;
            }
        }
    }

    r = &doc->runs[doc->run_count++];
    r->text_off = (len > 0) ? pool_add_wstr(doc, text, len) : 0;
    r->text_len = (uint32_t)len;
    r->style    = style;
    r->link_idx = link_idx;
    r->img_idx  = img_idx;

    if (c->cur_cell >= 0) {
        doc->table_cells[c->cur_cell].run_count++;
    } else if (c->cur_block >= 0) {
        doc->blocks[c->cur_block].run_count++;
    }
}

static void style_push(ParseCtx* c, int bit_idx) {
    c->style_counts[bit_idx]++;
    c->style_mask |= (1u << bit_idx);
}

static void style_pop(ParseCtx* c, int bit_idx) {
    if (c->style_counts[bit_idx] > 0) {
        c->style_counts[bit_idx]--;
        if (c->style_counts[bit_idx] == 0) {
            c->style_mask &= ~(1u << bit_idx);
        }
    }
}

static int32_t cur_link(const ParseCtx* c) {
    return (c->link_depth > 0) ? c->link_stack[c->link_depth - 1] : -1;
}

static DocAdmonType detect_admon(const MD_ATTRIBUTE* attr) {
    if (!attr || !attr->text || attr->size == 0) return ADMON_NOTE;
    if (xp_strnicmp(attr->text, "note", 4) == 0) return ADMON_NOTE;
    if (xp_strnicmp(attr->text, "tip", 3) == 0) return ADMON_TIP;
    if (xp_strnicmp(attr->text, "important", 9) == 0) return ADMON_IMPORTANT;
    if (xp_strnicmp(attr->text, "warning", 7) == 0) return ADMON_WARNING;
    if (xp_strnicmp(attr->text, "caution", 7) == 0) return ADMON_CAUTION;
    return ADMON_NOTE;
}

/* =========================================================================
 * Inline HTML Mini-Handler (handles <br>, <kbd>, <sup>, <sub>, <mark>, <u>, etc.)
 * ========================================================================= */
static void handle_inline_html(ParseCtx* c, const char* s, size_t len) {
    size_t i = 0;
    int is_close = 0;
    size_t name_s, name_e;
    if (len < 3 || s[0] != '<' || s[len - 1] != '>') return;
    /* Ignore comments <!-- ... --> */
    if (len >= 4 && s[1] == '!') return;
    i = 1;
    while (i < len && (s[i] == ' ' || s[i] == '\t')) i++;
    if (i < len && s[i] == '/') { is_close = 1; i++; }
    name_s = i;
    while (i < len && ((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= 'A' && s[i] <= 'Z') ||
                       (s[i] >= '0' && s[i] <= '9'))) i++;
    name_e = i;
    if (name_e <= name_s) return;

    {
        size_t nlen = name_e - name_s;
        const char* nm = s + name_s;
        if (nlen == 2 && xp_strnicmp(nm, "br", 2) == 0) {
            add_run_w(c, L"", 0, RUN_HARD_BREAK, -1, -1);
        } else if ((nlen == 1 && xp_strnicmp(nm, "b", 1) == 0) ||
                   (nlen == 6 && xp_strnicmp(nm, "strong", 6) == 0)) {
            if (is_close) style_pop(c, 0); else style_push(c, 0);
        } else if ((nlen == 1 && xp_strnicmp(nm, "i", 1) == 0) ||
                   (nlen == 2 && xp_strnicmp(nm, "em", 2) == 0)) {
            if (is_close) style_pop(c, 1); else style_push(c, 1);
        } else if (nlen == 4 && xp_strnicmp(nm, "code", 4) == 0) {
            if (is_close) style_pop(c, 2); else style_push(c, 2);
        } else if ((nlen == 1 && xp_strnicmp(nm, "s", 1) == 0) ||
                   (nlen == 3 && xp_strnicmp(nm, "del", 3) == 0)) {
            if (is_close) style_pop(c, 3); else style_push(c, 3);
        } else if ((nlen == 1 && xp_strnicmp(nm, "u", 1) == 0) ||
                   (nlen == 3 && xp_strnicmp(nm, "ins", 3) == 0)) {
            if (is_close) style_pop(c, 4); else style_push(c, 4);
        } else if (nlen == 4 && xp_strnicmp(nm, "mark", 4) == 0) {
            if (is_close) style_pop(c, 6); else style_push(c, 6);
        } else if (nlen == 3 && xp_strnicmp(nm, "sup", 3) == 0) {
            if (is_close) style_pop(c, 7); else style_push(c, 7);
        } else if (nlen == 3 && xp_strnicmp(nm, "sub", 3) == 0) {
            if (is_close) style_pop(c, 8); else style_push(c, 8);
        } else if (nlen == 3 && xp_strnicmp(nm, "kbd", 3) == 0) {
            if (is_close) style_pop(c, 10); else style_push(c, 10);
        } else if (nlen == 3 && xp_strnicmp(nm, "img", 3) == 0 && !is_close) {
            /* Extract src="...", alt="...", width="...", height="..." from raw <img ...> tag */
            const char* p = s + name_e;
            const char* end = s + len - 1;
            XpWBuf srcb, altb;
            int req_w = 0, req_h = 0;
            xp_wbuf_init(&srcb);
            xp_wbuf_init(&altb);
            while (p < end) {
                if (p + 5 < end && xp_strnicmp(p, "src=", 4) == 0) {
                    char q = p[4];
                    p += 5;
                    if (q == '"' || q == '\'') {
                        const char* vs = p;
                        while (p < end && *p != q) p++;
                        xp_wbuf_append_utf8(&srcb, vs, (size_t)(p - vs));
                    }
                } else if (p + 5 < end && xp_strnicmp(p, "alt=", 4) == 0) {
                    char q = p[4];
                    p += 5;
                    if (q == '"' || q == '\'') {
                        const char* vs = p;
                        while (p < end && *p != q) p++;
                        xp_wbuf_append_utf8(&altb, vs, (size_t)(p - vs));
                    }
                } else if (p + 7 < end && xp_strnicmp(p, "width=", 6) == 0) {
                    const char* vp = p + 6;
                    int val = 0;
                    if (*vp == '"' || *vp == '\'') vp++;
                    while (vp < end && *vp >= '0' && *vp <= '9') { val = val * 10 + (*vp - '0'); vp++; }
                    if (val > 0 && val <= 4096) req_w = val;
                    p = vp;
                    continue;
                } else if (p + 8 < end && xp_strnicmp(p, "height=", 7) == 0) {
                    const char* vp = p + 7;
                    int val = 0;
                    if (*vp == '"' || *vp == '\'') vp++;
                    while (vp < end && *vp >= '0' && *vp <= '9') { val = val * 10 + (*vp - '0'); vp++; }
                    if (val > 0 && val <= 4096) req_h = val;
                    p = vp;
                    continue;
                }
                p++;
            }
            if (srcb.len > 0) {
                MdDoc* doc = c->doc;
                if (grow_array((void**)&doc->images, &doc->image_cap, doc->image_count + 1, sizeof(DocImage))) {
                    int32_t idx = (int32_t)doc->image_count++;
                    DocImage* im = &doc->images[idx];
                    memset(im, 0, sizeof(*im));
                    im->src_off = pool_add_wstr(doc, srcb.data, srcb.len);
                    im->src_len = (uint32_t)srcb.len;
                    im->alt_off = pool_add_wstr(doc, altb.data ? altb.data : L"", altb.len);
                    im->alt_len = (uint32_t)altb.len;
                    im->req_w   = req_w;
                    im->req_h   = req_h;
                    add_run_w(c, altb.data ? altb.data : L"[image]", altb.len ? altb.len : 7,
                              c->style_mask | RUN_IMAGE, cur_link(c), idx);
                }
            }
            xp_wbuf_free(&srcb);
            xp_wbuf_free(&altb);
        }
    }
}

/* =========================================================================
 * Split collected code block buffer into syntax-tracked lines
 * ========================================================================= */
static void finalize_code_block(ParseCtx* c, int blk_idx) {
    MdDoc* doc = c->doc;
    DocBlock* b = &doc->blocks[blk_idx];
    const WCHAR* data = c->code_buf.data;
    size_t len = c->code_buf.len;
    size_t pos = 0;
    uint8_t syn_state = 0;
    SynSpan dummy[64];

    /* Trim single trailing newline emitted by MD4C */
    if (len > 0 && data[len - 1] == L'\n') len--;
    if (len > 0 && data[len - 1] == L'\r') len--;

    /* Detect Mermaid / Flowchart / Sequence fenced blocks and promote to BLK_DIAGRAM
     * while ALWAYS preserving raw lines in code_lines for Source toggle, Copy & Fallback! */
    if (b->extra_len > 0 &&
        diagram_is_lang_tag(doc->pool.data + b->extra_off, b->extra_len)) {
        b->type = BLK_DIAGRAM;
        b->diag_src_off = pool_add_wstr(doc, (data && len > 0) ? data : L"", len);
        b->diag_src_len = (uint32_t)len;
        b->diag_type = (uint8_t)diagram_detect_type(doc->pool.data + b->extra_off, b->extra_len,
                                                    doc->pool.data + b->diag_src_off, b->diag_src_len);
        b->diag_show_source = 0;
    }

    b->aux_start = doc->code_line_count;
    b->aux_count = 0;

    if (len == 0) {
        if (grow_array((void**)&doc->code_lines, &doc->code_line_cap, doc->code_line_count + 1, sizeof(DocCodeLine))) {
            DocCodeLine* cl = &doc->code_lines[doc->code_line_count++];
            cl->text_off = pool_add_wstr(doc, L"", 0);
            cl->text_len = 0;
            cl->start_state = 0;
            b->aux_count = 1;
        }
        return;
    }

    while (pos <= len) {
        size_t line_start = pos;
        size_t line_end = pos;
        uint8_t line_st = syn_state;
        while (line_end < len && data[line_end] != L'\n' && data[line_end] != L'\r') line_end++;
        if (grow_array((void**)&doc->code_lines, &doc->code_line_cap, doc->code_line_count + 1, sizeof(DocCodeLine))) {
            DocCodeLine* cl = &doc->code_lines[doc->code_line_count++];
            size_t k, has_tab = 0;
            for (k = line_start; k < line_end; k++) {
                if (data[k] == L'\t') { has_tab = 1; break; }
            }
            if (!has_tab) {
                size_t ll = line_end - line_start;
                cl->text_off = pool_add_wstr(doc, ll > 0 ? (data + line_start) : L"", ll);
                cl->text_len = (uint32_t)ll;
                cl->start_state = line_st;
                if (b->syn_lang != SYN_LANG_NONE && ll > 0) {
                    syn_tokenize_line((SynLang)b->syn_lang, data + line_start, ll, &syn_state, dummy, 64);
                }
            } else {
                /* Expand tabs to 4 spaces reusing ParseCtx scratch buffer (zero per-line alloc!) */
                size_t col = 0;
                c->tmp_wbuf.len = 0;
                for (k = line_start; k < line_end; k++) {
                    if (data[k] == L'\t') {
                        size_t sp = 4 - (col % 4);
                        while (sp--) { xp_wbuf_append_ch(&c->tmp_wbuf, L' '); col++; }
                    } else {
                        xp_wbuf_append_ch(&c->tmp_wbuf, data[k]);
                        col++;
                    }
                }
                cl->text_off = pool_add_wstr(doc, c->tmp_wbuf.data ? c->tmp_wbuf.data : L"", c->tmp_wbuf.len);
                cl->text_len = (uint32_t)c->tmp_wbuf.len;
                cl->start_state = line_st;
                if (b->syn_lang != SYN_LANG_NONE && c->tmp_wbuf.len > 0) {
                    syn_tokenize_line((SynLang)b->syn_lang, c->tmp_wbuf.data, c->tmp_wbuf.len, &syn_state, dummy, 64);
                }
            }
            b->aux_count++;
        }
        pos = line_end;
        if (pos < len && data[pos] == L'\r') pos++;
        if (pos < len && data[pos] == L'\n') pos++;
        else if (pos >= len) break;
    }
}

/* =========================================================================
 * MD4C Callbacks
 * ========================================================================= */
static int cb_enter_block(MD_BLOCKTYPE type, void* detail, void* userdata) {
    ParseCtx* c = (ParseCtx*)userdata;
    MdDoc* doc = c->doc;

    /* Close any implicit tight-list paragraph before entering a nested block container */
    if (type != MD_BLOCK_DOC && type != MD_BLOCK_THEAD && type != MD_BLOCK_TBODY &&
        type != MD_BLOCK_TR && type != MD_BLOCK_TH && type != MD_BLOCK_TD) {
        if (!c->in_table) c->cur_block = -1;
    }

    switch (type) {
        case MD_BLOCK_DOC:
            break;

        case MD_BLOCK_QUOTE:
            if (c->quote_depth < 8) c->quote_depth++;
            break;

        case MD_BLOCK_ADMONITION: {
            MD_BLOCK_ADMONITION_DETAIL* d = (MD_BLOCK_ADMONITION_DETAIL*)detail;
            if (c->admon_depth < 8) {
                c->admon_stack[c->admon_depth] = (uint8_t)detect_admon(d ? &d->type : NULL);
                c->admon_emitted[c->admon_depth] = 0;
                c->admon_depth++;
            }
            if (c->quote_depth < 8) c->quote_depth++;
            break;
        }

        case MD_BLOCK_UL: {
            MD_BLOCK_UL_DETAIL* d = (MD_BLOCK_UL_DETAIL*)detail;
            if (c->list_depth < 16) {
                ListCtx* lc = &c->list_stack[c->list_depth++];
                memset(lc, 0, sizeof(*lc));
                lc->is_ol = 0;
                lc->is_tight = (uint8_t)(d && d->is_tight ? 1 : 0);
            }
            break;
        }

        case MD_BLOCK_OL: {
            MD_BLOCK_OL_DETAIL* d = (MD_BLOCK_OL_DETAIL*)detail;
            if (c->list_depth < 16) {
                ListCtx* lc = &c->list_stack[c->list_depth++];
                memset(lc, 0, sizeof(*lc));
                lc->is_ol = 1;
                lc->is_tight = (uint8_t)(d && d->is_tight ? 1 : 0);
                lc->next_num = d ? d->start : 1;
            }
            break;
        }

        case MD_BLOCK_LI: {
            MD_BLOCK_LI_DETAIL* d = (MD_BLOCK_LI_DETAIL*)detail;
            if (c->list_depth > 0) {
                ListCtx* lc = &c->list_stack[c->list_depth - 1];
                lc->li_has_emitted_marker = 0;
                lc->li_is_task = (uint8_t)(d && d->is_task ? 1 : 0);
                lc->li_task_checked = (uint8_t)(d && d->is_task && (d->task_mark == 'x' || d->task_mark == 'X'));
            }
            break;
        }

        case MD_BLOCK_HR:
            alloc_block(c, BLK_HR);
            break;

        case MD_BLOCK_H: {
            MD_BLOCK_H_DETAIL* d = (MD_BLOCK_H_DETAIL*)detail;
            int idx = alloc_block(c, BLK_HEADING);
            if (idx >= 0) {
                doc->blocks[idx].heading_level = (uint8_t)(d ? d->level : 1);
                c->cur_block = idx;
            }
            break;
        }

        case MD_BLOCK_P: {
            int idx = alloc_block(c, BLK_PARAGRAPH);
            if (idx >= 0) c->cur_block = idx;
            break;
        }

        case MD_BLOCK_CODE: {
            MD_BLOCK_CODE_DETAIL* d = (MD_BLOCK_CODE_DETAIL*)detail;
            int idx = alloc_block(c, BLK_CODE);
            if (idx >= 0) {
                XpWBuf langb;
                xp_wbuf_init(&langb);
                if (d && d->lang.size > 0) decode_md_attribute(&langb, &d->lang);
                doc->blocks[idx].extra_off = pool_add_wstr(doc, langb.data ? langb.data : L"", langb.len);
                doc->blocks[idx].extra_len = (uint32_t)langb.len;
                doc->blocks[idx].syn_lang  = (uint8_t)syn_detect_lang(langb.data, langb.len);
                xp_wbuf_free(&langb);
                c->cur_block = idx;
                c->in_code = 1;
                c->code_buf.len = 0;
            }
            break;
        }

        case MD_BLOCK_HTML:
            c->in_html_block = 1;
            c->html_buf.len = 0;
            break;

        case MD_BLOCK_TABLE: {
            MD_BLOCK_TABLE_DETAIL* d = (MD_BLOCK_TABLE_DETAIL*)detail;
            int idx = alloc_block(c, BLK_TABLE);
            if (idx >= 0) {
                uint32_t cols = d ? d->col_count : 0;
                uint32_t i;
                doc->blocks[idx].extra_off = doc->table_align_count;
                doc->blocks[idx].extra_len = cols;
                doc->blocks[idx].aux_start = doc->table_row_count;
                doc->blocks[idx].aux_count = 0;
                if (grow_array((void**)&doc->table_aligns, &doc->table_align_cap, doc->table_align_count + cols, sizeof(uint8_t))) {
                    for (i = 0; i < cols; i++) doc->table_aligns[doc->table_align_count++] = ALIGN_LEFT;
                }
                c->cur_block = idx;
                c->in_table = 1;
            }
            break;
        }

        case MD_BLOCK_THEAD:
            c->in_table_head = 1;
            break;

        case MD_BLOCK_TBODY:
            c->in_table_head = 0;
            break;

        case MD_BLOCK_TR:
            if (c->in_table && c->cur_block >= 0) {
                if (grow_array((void**)&doc->table_rows, &doc->table_row_cap, doc->table_row_count + 1, sizeof(DocTableRow))) {
                    DocTableRow* tr = &doc->table_rows[doc->table_row_count];
                    tr->cell_start = doc->table_cell_count;
                    tr->cell_count = 0;
                    tr->is_header  = (uint8_t)c->in_table_head;
                    c->cur_row = (int)doc->table_row_count++;
                    doc->blocks[c->cur_block].aux_count++;
                }
            }
            break;

        case MD_BLOCK_TH:
        case MD_BLOCK_TD:
            if (c->cur_row >= 0) {
                MD_BLOCK_TD_DETAIL* d = (MD_BLOCK_TD_DETAIL*)detail;
                if (grow_array((void**)&doc->table_cells, &doc->table_cell_cap, doc->table_cell_count + 1, sizeof(DocTableCell))) {
                    DocTableCell* td = &doc->table_cells[doc->table_cell_count];
                    uint8_t align = ALIGN_LEFT;
                    if (d && d->align == MD_ALIGN_CENTER) align = ALIGN_CENTER;
                    else if (d && d->align == MD_ALIGN_RIGHT) align = ALIGN_RIGHT;
                    td->run_start = doc->run_count;
                    td->run_count = 0;
                    td->align     = align;
                    td->is_header = (type == MD_BLOCK_TH) ? 1 : 0;
                    {
                        uint32_t col_i = doc->table_rows[c->cur_row].cell_count;
                        DocBlock* tb = &doc->blocks[c->cur_block];
                        if (col_i < tb->extra_len) {
                            doc->table_aligns[tb->extra_off + col_i] = align;
                        }
                    }
                    c->cur_cell = (int)doc->table_cell_count++;
                    doc->table_rows[c->cur_row].cell_count++;
                }
            }
            break;

        case MD_BLOCK_FOOTNOTE_DEF_SECTION:
            if (!c->footnote_sep_emitted) {
                alloc_block(c, BLK_FOOTNOTE_SEP);
                c->footnote_sep_emitted = 1;
            }
            break;

        case MD_BLOCK_FOOTNOTE_DEF: {
            MD_BLOCK_FOOTNOTE_DEF_DETAIL* d = (MD_BLOCK_FOOTNOTE_DEF_DETAIL*)detail;
            c->in_footnote_def = 1;
            c->cur_footnote_id = d ? d->id : 1;
            c->footnote_first_block = 1;
            break;
        }

        default:
            break;
    }
    return 0;
}

static int cb_leave_block(MD_BLOCKTYPE type, void* detail, void* userdata) {
    ParseCtx* c = (ParseCtx*)userdata;
    MdDoc* doc = c->doc;
    (void)detail;

    switch (type) {
        case MD_BLOCK_QUOTE:
            if (c->quote_depth > 0) c->quote_depth--;
            break;

        case MD_BLOCK_ADMONITION:
            if (c->admon_depth > 0) c->admon_depth--;
            if (c->quote_depth > 0) c->quote_depth--;
            break;

        case MD_BLOCK_UL:
        case MD_BLOCK_OL:
            if (c->list_depth > 0) c->list_depth--;
            break;

        case MD_BLOCK_LI:
            /* If an empty list item had no child block, ensure marker is still visible */
            if (c->list_depth > 0 && !c->list_stack[c->list_depth - 1].li_has_emitted_marker) {
                alloc_block(c, BLK_PARAGRAPH);
            }
            c->cur_block = -1;
            break;

        case MD_BLOCK_H:
            if (c->cur_block >= 0) {
                DocBlock* b = &doc->blocks[c->cur_block];
                uint32_t i;
                c->tmp_wbuf.len = 0;
                c->tmp_slug.len = 0;
                for (i = 0; i < b->run_count; i++) {
                    DocRun* r = &doc->runs[b->run_start + i];
                    if (r->text_len > 0) {
                        xp_wbuf_append(&c->tmp_wbuf, doc->pool.data + r->text_off, r->text_len);
                    }
                }
                make_slug(c->tmp_wbuf.data ? c->tmp_wbuf.data : L"", c->tmp_wbuf.len, &c->tmp_slug);
                /* O(1) hash-table deduplication of identical heading slugs with -1, -2... */
                if (c->tmp_slug.len > 0) {
                    uint32_t base_off = 0;
                    uint32_t dup = slug_ht_register(c, c->tmp_slug.data, c->tmp_slug.len, &base_off);
                    if (dup == 0) {
                        b->anchor_off = base_off;
                        b->anchor_len = (uint32_t)c->tmp_slug.len;
                    } else {
                        WCHAR num[16];
                        xp_int_to_wstr((int)dup, num, 16);
                        xp_wbuf_append_ch(&c->tmp_slug, L'-');
                        xp_wbuf_append_str(&c->tmp_slug, num);
                        b->anchor_off = pool_add_wstr(doc, c->tmp_slug.data, c->tmp_slug.len);
                        b->anchor_len = (uint32_t)c->tmp_slug.len;
                    }
                } else {
                    b->anchor_off = 0;
                    b->anchor_len = 0;
                }

                if (grow_array((void**)&doc->toc, &doc->toc_cap, doc->toc_count + 1, sizeof(DocTocItem))) {
                    DocTocItem* ti = &doc->toc[doc->toc_count++];
                    ti->block_idx  = (uint32_t)c->cur_block;
                    ti->level      = b->heading_level;
                    ti->text_off   = pool_add_wstr(doc, c->tmp_wbuf.data ? c->tmp_wbuf.data : L"", c->tmp_wbuf.len);
                    ti->text_len   = (uint32_t)c->tmp_wbuf.len;
                    ti->anchor_off = b->anchor_off;
                    ti->anchor_len = b->anchor_len;
                }
            }
            c->cur_block = -1;
            break;

        case MD_BLOCK_P:
            if (c->cur_block >= 0) {
                /* If paragraph belongs to a footnote def and had footnote_id set, attach anchor "fn-N" */
                DocBlock* b = &doc->blocks[c->cur_block];
                if (b->is_footnote_def && b->footnote_id > 0 && b->anchor_len == 0) {
                    WCHAR fn[32];
                    WCHAR num[16];
                    xp_wcscpy_s(fn, 32, L"fn-");
                    xp_int_to_wstr((int)b->footnote_id, num, 16);
                    xp_wcscat_s(fn, 32, num);
                    b->anchor_off = pool_add_wstr(doc, fn, xp_wcslen(fn));
                    b->anchor_len = (uint32_t)xp_wcslen(fn);
                }
            }
            c->cur_block = -1;
            break;

        case MD_BLOCK_CODE:
            if (c->cur_block >= 0) {
                finalize_code_block(c, c->cur_block);
            }
            c->in_code = 0;
            c->cur_block = -1;
            break;

        case MD_BLOCK_HTML:
            /* Render meaningful text from simple HTML blocks (like <details>/<summary>/<div>) */
            if (c->html_buf.len > 0) {
                /* Strip tags, extract visible text lines if non-whitespace */
                XpWBuf plain;
                size_t i = 0;
                int in_tag = 0;
                xp_wbuf_init(&plain);
                while (i < c->html_buf.len) {
                    WCHAR ch = c->html_buf.data[i];
                    if (ch == L'<') {
                        if (i + 3 < c->html_buf.len && xp_wcsnicmp(c->html_buf.data + i, L"<hr", 3) == 0) {
                            alloc_block(c, BLK_HR);
                        } else if (i + 4 < c->html_buf.len && xp_wcsnicmp(c->html_buf.data + i, L"<img", 4) == 0 &&
                                   (c->html_buf.data[i + 4] == L' ' || c->html_buf.data[i + 4] == L'\t')) {
                            size_t te = i + 4;
                            while (te < c->html_buf.len && c->html_buf.data[te] != L'>') te++;
                            if (te < c->html_buf.len) te++;
                            {
                                size_t u8l = 0;
                                char* u8 = xp_wide_to_utf8(c->html_buf.data + i, te - i, &u8l);
                                if (u8 && u8l > 0) {
                                    int idx = alloc_block(c, BLK_PARAGRAPH);
                                    if (idx >= 0) {
                                        c->cur_block = idx;
                                        handle_inline_html(c, u8, u8l);
                                        c->cur_block = -1;
                                    }
                                }
                                xp_free(u8);
                            }
                            i = te;
                            continue;
                        }
                        in_tag = 1;
                    } else if (ch == L'>') {
                        in_tag = 0;
                    } else if (!in_tag) {
                        if (ch == L'\r') { /* skip */ }
                        else if (ch == L'\n') {
                            if (plain.len > 0 && plain.data[plain.len - 1] != L' ')
                                xp_wbuf_append_ch(&plain, L' ');
                        } else {
                            xp_wbuf_append_ch(&plain, ch);
                        }
                    }
                    i++;
                }
                while (plain.len > 0 && (plain.data[plain.len - 1] == L' ' || plain.data[plain.len - 1] == L'\t'))
                    plain.len--;
                if (plain.len > 0) {
                    size_t lead = 0;
                    while (lead < plain.len && (plain.data[lead] == L' ' || plain.data[lead] == L'\t')) lead++;
                    if (lead < plain.len) {
                        int idx = alloc_block(c, BLK_PARAGRAPH);
                        if (idx >= 0) {
                            c->cur_block = idx;
                            add_run_w(c, plain.data + lead, plain.len - lead, 0, -1, -1);
                            c->cur_block = -1;
                        }
                    }
                }
                xp_wbuf_free(&plain);
            }
            c->in_html_block = 0;
            break;

        case MD_BLOCK_TH:
        case MD_BLOCK_TD:
            c->cur_cell = -1;
            break;

        case MD_BLOCK_TR:
            c->cur_row = -1;
            break;

        case MD_BLOCK_TABLE:
            c->in_table = 0;
            c->cur_block = -1;
            break;

        case MD_BLOCK_FOOTNOTE_DEF:
            c->in_footnote_def = 0;
            c->cur_footnote_id = 0;
            break;

        default:
            break;
    }
    return 0;
}

static int cb_enter_span(MD_SPANTYPE type, void* detail, void* userdata) {
    ParseCtx* c = (ParseCtx*)userdata;
    MdDoc* doc = c->doc;

    switch (type) {
        case MD_SPAN_STRONG: style_push(c, 0); break;
        case MD_SPAN_EM:     style_push(c, 1); break;
        case MD_SPAN_CODE:   style_push(c, 2); break;
        case MD_SPAN_DEL:    style_push(c, 3); break;
        case MD_SPAN_U:
        case MD_SPAN_INS:    style_push(c, 4); break;
        case MD_SPAN_MARK:   style_push(c, 6); break;
        case MD_SPAN_SUPERSCRIPT: style_push(c, 7); break;
        case MD_SPAN_SUBSCRIPT:   style_push(c, 8); break;
        case MD_SPAN_SPOILER:     style_push(c, 12); break;

        case MD_SPAN_LATEXMATH:
            style_push(c, 9);
            c->math_buf.len = 0;
            break;

        case MD_SPAN_LATEXMATH_DISPLAY:
            c->in_math_display = 1;
            c->math_buf.len = 0;
            break;

        case MD_SPAN_A: {
            MD_SPAN_A_DETAIL* d = (MD_SPAN_A_DETAIL*)detail;
            XpWBuf hb, tb;
            xp_wbuf_init(&hb);
            xp_wbuf_init(&tb);
            if (d) {
                decode_md_attribute(&hb, &d->href);
                decode_md_attribute(&tb, &d->title);
            }
            if (grow_array((void**)&doc->links, &doc->link_cap, doc->link_count + 1, sizeof(DocLink))) {
                int32_t lidx = (int32_t)doc->link_count++;
                DocLink* lk = &doc->links[lidx];
                lk->href_off    = pool_add_wstr(doc, hb.data ? hb.data : L"", hb.len);
                lk->href_len    = (uint32_t)hb.len;
                lk->title_off   = pool_add_wstr(doc, tb.data ? tb.data : L"", tb.len);
                lk->title_len   = (uint32_t)tb.len;
                lk->is_internal = (hb.len > 0 && hb.data[0] == L'#') ? 1 : 0;
                lk->is_footnote = 0;
                if (c->link_depth < 8) c->link_stack[c->link_depth++] = lidx;
                style_push(c, 5);
            }
            xp_wbuf_free(&hb);
            xp_wbuf_free(&tb);
            break;
        }

        case MD_SPAN_IMG: {
            MD_SPAN_IMG_DETAIL* d = (MD_SPAN_IMG_DETAIL*)detail;
            XpWBuf sb, tb;
            xp_wbuf_init(&sb);
            xp_wbuf_init(&tb);
            if (d) {
                decode_md_attribute(&sb, &d->src);
                decode_md_attribute(&tb, &d->title);
            }
            if (grow_array((void**)&doc->images, &doc->image_cap, doc->image_count + 1, sizeof(DocImage))) {
                int32_t iidx = (int32_t)doc->image_count++;
                DocImage* im = &doc->images[iidx];
                memset(im, 0, sizeof(*im));
                im->src_off   = pool_add_wstr(doc, sb.data ? sb.data : L"", sb.len);
                im->src_len   = (uint32_t)sb.len;
                im->title_off = pool_add_wstr(doc, tb.data ? tb.data : L"", tb.len);
                im->title_len = (uint32_t)tb.len;
                c->in_img++;
                if (c->in_img == 1) {
                    c->cur_img_idx = iidx;
                    c->img_alt_buf.len = 0;
                }
            }
            xp_wbuf_free(&sb);
            xp_wbuf_free(&tb);
            break;
        }

        case MD_SPAN_FOOTNOTE_REF: {
            MD_SPAN_FOOTNOTE_REF_DETAIL* d = (MD_SPAN_FOOTNOTE_REF_DETAIL*)detail;
            uint32_t fn_id = d ? d->id : 1;
            WCHAR label[32], href[32], num[16];
            xp_int_to_wstr((int)fn_id, num, 16);
            xp_wcscpy_s(label, 32, L"[");
            xp_wcscat_s(label, 32, num);
            xp_wcscat_s(label, 32, L"]");
            xp_wcscpy_s(href, 32, L"#fn-");
            xp_wcscat_s(href, 32, num);
            if (grow_array((void**)&doc->links, &doc->link_cap, doc->link_count + 1, sizeof(DocLink))) {
                int32_t lidx = (int32_t)doc->link_count++;
                DocLink* lk = &doc->links[lidx];
                lk->href_off    = pool_add_wstr(doc, href, xp_wcslen(href));
                lk->href_len    = (uint32_t)xp_wcslen(href);
                lk->title_off   = 0;
                lk->title_len   = 0;
                lk->is_internal = 1;
                lk->is_footnote = 1;
                add_run_w(c, label, xp_wcslen(label),
                          c->style_mask | RUN_LINK | RUN_SUP | RUN_FOOTNOTE_REF, lidx, -1);
            }
            break;
        }

        default:
            break;
    }
    return 0;
}

static int cb_leave_span(MD_SPANTYPE type, void* detail, void* userdata) {
    ParseCtx* c = (ParseCtx*)userdata;
    MdDoc* doc = c->doc;
    (void)detail;

    switch (type) {
        case MD_SPAN_STRONG: style_pop(c, 0); break;
        case MD_SPAN_EM:     style_pop(c, 1); break;
        case MD_SPAN_CODE:   style_pop(c, 2); break;
        case MD_SPAN_DEL:    style_pop(c, 3); break;
        case MD_SPAN_U:
        case MD_SPAN_INS:    style_pop(c, 4); break;
        case MD_SPAN_MARK:   style_pop(c, 6); break;
        case MD_SPAN_SUPERSCRIPT: style_pop(c, 7); break;
        case MD_SPAN_SUBSCRIPT:   style_pop(c, 8); break;
        case MD_SPAN_SPOILER:     style_pop(c, 12); break;

        case MD_SPAN_LATEXMATH:
            if (c->math_buf.len > 0) {
                size_t s = 0, e = c->math_buf.len;
                while (s < e && (c->math_buf.data[s] == L' ' || c->math_buf.data[s] == L'\t' ||
                                 c->math_buf.data[s] == L'\r' || c->math_buf.data[s] == L'\n')) s++;
                while (e > s && (c->math_buf.data[e - 1] == L' ' || c->math_buf.data[e - 1] == L'\t' ||
                                 c->math_buf.data[e - 1] == L'\r' || c->math_buf.data[e - 1] == L'\n')) e--;
                if (e > s) {
                    add_run_w(c, c->math_buf.data + s, e - s, c->style_mask | RUN_MATH, cur_link(c), -1);
                }
            }
            style_pop(c, 9);
            break;

        case MD_SPAN_LATEXMATH_DISPLAY:
            if (c->math_buf.len > 0) {
                size_t s = 0, e = c->math_buf.len;
                while (s < e && (c->math_buf.data[s] == L' ' || c->math_buf.data[s] == L'\t' ||
                                 c->math_buf.data[s] == L'\r' || c->math_buf.data[s] == L'\n')) s++;
                while (e > s && (c->math_buf.data[e - 1] == L' ' || c->math_buf.data[e - 1] == L'\t' ||
                                 c->math_buf.data[e - 1] == L'\r' || c->math_buf.data[e - 1] == L'\n')) e--;
                if (e > s) {
                    if (c->cur_block >= 0 && doc->blocks[c->cur_block].type == BLK_PARAGRAPH &&
                        doc->blocks[c->cur_block].run_count == 0 && c->cur_cell < 0) {
                        doc->blocks[c->cur_block].type = BLK_MATH_DISPLAY;
                        add_run_w(c, c->math_buf.data + s, e - s, RUN_MATH | RUN_MATH_DISPLAY, -1, -1);
                    } else {
                        add_run_w(c, c->math_buf.data + s, e - s,
                                  c->style_mask | RUN_MATH | RUN_MATH_DISPLAY, cur_link(c), -1);
                    }
                }
            }
            c->in_math_display = 0;
            break;

        case MD_SPAN_A:
            if (c->link_depth > 0) c->link_depth--;
            style_pop(c, 5);
            break;

        case MD_SPAN_IMG:
            if (c->in_img > 0) {
                c->in_img--;
                if (c->in_img == 0 && c->cur_img_idx >= 0) {
                    DocImage* im = &doc->images[c->cur_img_idx];
                    const WCHAR* alt = (c->img_alt_buf.len > 0) ? c->img_alt_buf.data : L"image";
                    size_t alt_len   = (c->img_alt_buf.len > 0) ? c->img_alt_buf.len : 5;
                    im->alt_off = pool_add_wstr(doc, alt, alt_len);
                    im->alt_len = (uint32_t)alt_len;
                    add_run_w(c, alt, alt_len, c->style_mask | RUN_IMAGE, cur_link(c), c->cur_img_idx);
                    c->cur_img_idx = -1;
                }
            }
            break;

        default:
            break;
    }
    return 0;
}

static int cb_text(MD_TEXTTYPE type, const MD_CHAR* text, MD_SIZE size, void* userdata) {
    ParseCtx* c = (ParseCtx*)userdata;

    if (c->in_code) {
        if (type == MD_TEXT_NULLCHAR) xp_wbuf_append_ch(&c->code_buf, 0xFFFD);
        else xp_wbuf_append_utf8(&c->code_buf, text, size);
        return 0;
    }
    if (c->in_html_block) {
        xp_wbuf_append_utf8(&c->html_buf, text, size);
        return 0;
    }
    if (c->in_img > 0) {
        if (type == MD_TEXT_ENTITY) append_decoded_entity(&c->img_alt_buf, text, size);
        else if (type == MD_TEXT_SOFTBR || type == MD_TEXT_BR) xp_wbuf_append_ch(&c->img_alt_buf, L' ');
        else xp_wbuf_append_utf8(&c->img_alt_buf, text, size);
        return 0;
    }
    if (type == MD_TEXT_LATEXMATH || c->in_math_display || (c->style_mask & RUN_MATH)) {
        xp_wbuf_append_utf8(&c->math_buf, text, size);
        return 0;
    }

    switch (type) {
        case MD_TEXT_NORMAL:
        case MD_TEXT_CODE:
            c->tmp_wbuf.len = 0;
            xp_wbuf_append_utf8(&c->tmp_wbuf, text, size);
            if (c->tmp_wbuf.len > 0) {
                add_run_w(c, c->tmp_wbuf.data, c->tmp_wbuf.len, c->style_mask, cur_link(c), -1);
            }
            break;
        case MD_TEXT_NULLCHAR: {
            WCHAR ch = 0xFFFD;
            add_run_w(c, &ch, 1, c->style_mask, cur_link(c), -1);
            break;
        }
        case MD_TEXT_BR:
            add_run_w(c, L"", 0, RUN_HARD_BREAK, -1, -1);
            break;
        case MD_TEXT_SOFTBR: {
            WCHAR sp = L' ';
            add_run_w(c, &sp, 1, c->style_mask, cur_link(c), -1);
            break;
        }
        case MD_TEXT_ENTITY:
            c->tmp_wbuf.len = 0;
            append_decoded_entity(&c->tmp_wbuf, text, size);
            if (c->tmp_wbuf.len > 0) {
                add_run_w(c, c->tmp_wbuf.data, c->tmp_wbuf.len, c->style_mask, cur_link(c), -1);
            }
            break;
        case MD_TEXT_HTML:
            handle_inline_html(c, text, size);
            break;
        default:
            break;
    }
    return 0;
}

/* =========================================================================
 * YAML Frontmatter Pre-parser (detects leading --- ... --- metadata block)
 * ========================================================================= */
static size_t parse_frontmatter(MdDoc* doc, const char* utf8, size_t len) {
    size_t pos = 0, body_start, end_pos = 0;
    int found_end = 0;

    if (len < 8) return 0;
    if (!(utf8[0] == '-' && utf8[1] == '-' && utf8[2] == '-')) return 0;
    pos = 3;
    while (pos < len && (utf8[pos] == ' ' || utf8[pos] == '\t')) pos++;
    if (pos < len && utf8[pos] == '\r') pos++;
    if (pos >= len || utf8[pos] != '\n') return 0;
    pos++;
    body_start = pos;

    while (pos < len) {
        size_t ls = pos;
        size_t le = pos;
        while (le < len && utf8[le] != '\n' && utf8[le] != '\r') le++;
        if (le - ls >= 3 &&
            ((utf8[ls] == '-' && utf8[ls+1] == '-' && utf8[ls+2] == '-') ||
             (utf8[ls] == '.' && utf8[ls+1] == '.' && utf8[ls+2] == '.'))) {
            size_t k = ls + 3;
            while (k < le && (utf8[k] == ' ' || utf8[k] == '\t')) k++;
            if (k == le) {
                found_end = 1;
                end_pos = le;
                if (end_pos < len && utf8[end_pos] == '\r') end_pos++;
                if (end_pos < len && utf8[end_pos] == '\n') end_pos++;
                break;
            }
        }
        pos = le;
        if (pos < len && utf8[pos] == '\r') pos++;
        if (pos < len && utf8[pos] == '\n') pos++;
        /* Frontmatter shouldn't exceed 4KB without closing --- */
        if (pos - body_start > 4096) return 0;
    }

    if (!found_end) return 0;

    /* Extract key: value pairs */
    {
        uint32_t fm_start = doc->fm_count;
        pos = body_start;
        while (pos < end_pos) {
            size_t ls = pos;
            size_t le = pos;
            size_t colon = 0;
            while (le < end_pos && utf8[le] != '\n' && utf8[le] != '\r') le++;
            if (le - ls >= 3 && (utf8[ls] == '-' || utf8[ls] == '.') &&
                utf8[ls+1] == utf8[ls] && utf8[ls+2] == utf8[ls]) {
                break;
            }
            colon = ls;
            while (colon < le && utf8[colon] != ':') colon++;
            if (colon > ls && colon < le) {
                size_t ks = ls, ke = colon;
                size_t vs = colon + 1, ve = le;
                while (ks < ke && (utf8[ks] == ' ' || utf8[ks] == '\t')) ks++;
                while (ke > ks && (utf8[ke - 1] == ' ' || utf8[ke - 1] == '\t')) ke--;
                while (vs < ve && (utf8[vs] == ' ' || utf8[vs] == '\t')) vs++;
                while (ve > vs && (utf8[ve - 1] == ' ' || utf8[ve - 1] == '\t')) ve--;
                /* Strip surrounding quotes if present */
                if (ve - vs >= 2 && ((utf8[vs] == '"' && utf8[ve - 1] == '"') ||
                                     (utf8[vs] == '\'' && utf8[ve - 1] == '\''))) {
                    vs++; ve--;
                }
                if (ke > ks && grow_array((void**)&doc->fm_items, &doc->fm_cap, doc->fm_count + 1, sizeof(DocFrontItem))) {
                    DocFrontItem* fi = &doc->fm_items[doc->fm_count++];
                    fi->key_off = pool_add_utf8(doc, utf8 + ks, ke - ks, &fi->key_len);
                    fi->val_off = pool_add_utf8(doc, utf8 + vs, ve - vs, &fi->val_len);
                }
            }
            pos = le;
            if (pos < end_pos && utf8[pos] == '\r') pos++;
            if (pos < end_pos && utf8[pos] == '\n') pos++;
        }
        if (doc->fm_count > fm_start) {
            if (grow_array((void**)&doc->blocks, &doc->block_cap, doc->block_count + 1, sizeof(DocBlock))) {
                DocBlock* b = &doc->blocks[doc->block_count++];
                memset(b, 0, sizeof(*b));
                b->type = BLK_FRONTMATTER;
                b->extra_off = fm_start;
                b->extra_len = doc->fm_count - fm_start;
            }
            return end_pos;
        }
    }
    return 0;
}

/* =========================================================================
 * Public API
 * ========================================================================= */
MdDoc* md_doc_parse(const char* utf8, size_t len, const WCHAR* base_dir) {
    MdDoc* doc = (MdDoc*)xp_calloc(1, sizeof(MdDoc));
    ParseCtx ctx;
    MD_PARSER parser;
    LARGE_INTEGER t0;
    size_t skip = 0;

    if (!doc) return NULL;
    xp_perf_start(&t0);
    xp_wbuf_init(&doc->pool);
    /* Pre-reserve pool & core arrays based on input size to minimize realloc churn on large docs */
    if (len > 0) {
        xp_wbuf_reserve(&doc->pool, len + 128);
        grow_array((void**)&doc->blocks, &doc->block_cap, (uint32_t)(len / 80 + 32), sizeof(DocBlock));
        grow_array((void**)&doc->runs,   &doc->run_cap,   (uint32_t)(len / 28 + 64), sizeof(DocRun));
    }
    /* Reserve offset 0 as empty string */
    xp_wbuf_append_ch(&doc->pool, 0);

    if (base_dir) xp_wcscpy_s(doc->base_dir, MAX_PATH, base_dir);

    memset(&ctx, 0, sizeof(ctx));
    ctx.doc = doc;
    ctx.cur_block = -1;
    ctx.cur_row   = -1;
    ctx.cur_cell  = -1;
    ctx.cur_img_idx = -1;
    xp_wbuf_init(&ctx.code_buf);
    xp_wbuf_init(&ctx.img_alt_buf);
    xp_wbuf_init(&ctx.math_buf);
    xp_wbuf_init(&ctx.html_buf);
    xp_wbuf_init(&ctx.tmp_wbuf);
    xp_wbuf_init(&ctx.tmp_slug);
    xp_wbuf_reserve(&ctx.tmp_wbuf, 512);
    xp_wbuf_reserve(&ctx.tmp_slug, 128);

    if (utf8 && len > 0) {
        skip = parse_frontmatter(doc, utf8, len);
    }

    memset(&parser, 0, sizeof(parser));
    parser.abi_version = 0;
    parser.flags = MD_DIALECT_GITHUB
                 | MD_FLAG_LATEXMATHSPANS
                 | MD_FLAG_HIGHLIGHT
                 | MD_FLAG_SUPERSCRIPTS
                 | MD_FLAG_SUBSCRIPTS
                 | MD_FLAG_INSERT
                 | MD_FLAG_SPOILERS;
    parser.enter_block = cb_enter_block;
    parser.leave_block = cb_leave_block;
    parser.enter_span  = cb_enter_span;
    parser.leave_span  = cb_leave_span;
    parser.text        = cb_text;

    if (utf8 && len > skip) {
        md_parse(utf8 + skip, (MD_SIZE)(len - skip), &parser, &ctx);
    }

    /* Expand standalone [TOC] / [[_TOC_]] paragraphs into clickable internal anchor TOC links! */
    if (doc->toc_count > 0) {
        uint32_t bi;
        for (bi = 0; bi < doc->block_count; bi++) {
            DocBlock* b = &doc->blocks[bi];
            if (b->type == BLK_PARAGRAPH && b->run_count >= 1 && b->run_count <= 8) {
                WCHAR tbuf[24];
                size_t tlen = 0;
                uint32_t ri;
                int too_long = 0;
                for (ri = 0; ri < b->run_count; ri++) {
                    const DocRun* r = &doc->runs[b->run_start + ri];
                    const WCHAR* rs = doc->pool.data + r->text_off;
                    uint32_t k;
                    for (k = 0; k < r->text_len; k++) {
                        WCHAR ch = rs[k];
                        if (ch == L' ' || ch == L'\t') continue;
                        if (tlen >= 20) { too_long = 1; break; }
                        tbuf[tlen++] = ch;
                    }
                    if (too_long) break;
                }
                tbuf[tlen] = 0;
                if (!too_long &&
                    ((tlen == 5 && xp_wcsnicmp(tbuf, L"[TOC]", 5) == 0) ||
                     (tlen == 9 && xp_wcsnicmp(tbuf, L"[[_TOC_]]", 9) == 0))) {
                    uint32_t ti;
                    b->run_start = doc->run_count;
                    b->run_count = 0;
                    b->quote_depth = 1;
                    ctx.cur_block = (int)bi;
                    for (ti = 0; ti < doc->toc_count; ti++) {
                        const DocTocItem* it = &doc->toc[ti];
                        WCHAR prefix[32];
                        int lvl = (it->level > 1 && it->level <= 6) ? (it->level - 1) : 0;
                        int k;
                        int32_t lidx = -1;
                        prefix[0] = 0;
                        for (k = 0; k < lvl; k++) xp_wcscat_s(prefix, 32, L"    ");
                        xp_wcscat_s(prefix, 32, L"\x2022 ");
                        add_run_w(&ctx, prefix, xp_wcslen(prefix), 0, -1, -1);

                        if (grow_array((void**)&doc->links, &doc->link_cap, doc->link_count + 1, sizeof(DocLink))) {
                            XpWBuf hb;
                            DocLink* lk;
                            xp_wbuf_init(&hb);
                            xp_wbuf_append_ch(&hb, L'#');
                            xp_wbuf_append(&hb, doc->pool.data + it->anchor_off, it->anchor_len);
                            lidx = (int32_t)doc->link_count++;
                            lk = &doc->links[lidx];
                            memset(lk, 0, sizeof(*lk));
                            lk->href_off = pool_add_wstr(doc, hb.data ? hb.data : L"#", hb.len);
                            lk->href_len = (uint32_t)hb.len;
                            lk->is_internal = 1;
                            xp_wbuf_free(&hb);
                        }
                        add_run_w(&ctx, doc->pool.data + it->text_off, it->text_len, RUN_LINK, lidx, -1);
                        if (ti + 1 < doc->toc_count) {
                            add_run_w(&ctx, L"", 0, RUN_HARD_BREAK, -1, -1);
                        }
                    }
                    ctx.cur_block = -1;
                }
            }
        }
    }

    xp_wbuf_free(&ctx.code_buf);
    xp_wbuf_free(&ctx.img_alt_buf);
    xp_wbuf_free(&ctx.math_buf);
    xp_wbuf_free(&ctx.html_buf);
    xp_wbuf_free(&ctx.tmp_wbuf);
    xp_wbuf_free(&ctx.tmp_slug);
    xp_free(ctx.slug_ht);

    doc->parse_us = xp_perf_elapsed_us(&t0);
    return doc;
}

MdDoc* md_doc_parse_raw_source(const char* utf8, size_t len, const WCHAR* base_dir) {
    MdDoc* doc = (MdDoc*)xp_calloc(1, sizeof(MdDoc));
    ParseCtx ctx;
    LARGE_INTEGER t0;

    if (!doc) return NULL;
    xp_perf_start(&t0);
    xp_wbuf_init(&doc->pool);
    xp_wbuf_append_ch(&doc->pool, 0);
    if (base_dir) xp_wcscpy_s(doc->base_dir, MAX_PATH, base_dir);

    memset(&ctx, 0, sizeof(ctx));
    ctx.doc = doc;
    xp_wbuf_init(&ctx.code_buf);
    if (utf8 && len > 0) xp_wbuf_append_utf8(&ctx.code_buf, utf8, len);

    {
        int idx = alloc_block(&ctx, BLK_CODE);
        if (idx >= 0) {
            doc->blocks[idx].extra_off = pool_add_wstr(doc, L"markdown (source)", 17);
            doc->blocks[idx].extra_len = 17;
            doc->blocks[idx].syn_lang  = SYN_LANG_NONE;
            finalize_code_block(&ctx, idx);
        }
    }
    doc->char_count = (uint32_t)ctx.code_buf.len;
    xp_wbuf_free(&ctx.code_buf);
    doc->parse_us = xp_perf_elapsed_us(&t0);
    return doc;
}

void md_doc_free(MdDoc* doc) {
    uint32_t i;
    if (!doc) return;
    for (i = 0; i < doc->image_count; i++) {
        if (doc->images[i].hbmp) {
            DeleteObject(doc->images[i].hbmp);
            doc->images[i].hbmp = NULL;
        }
    }
    xp_wbuf_free(&doc->pool);
    xp_free(doc->blocks);
    xp_free(doc->runs);
    xp_free(doc->links);
    xp_free(doc->images);
    xp_free(doc->code_lines);
    xp_free(doc->table_rows);
    xp_free(doc->table_cells);
    xp_free(doc->table_aligns);
    xp_free(doc->fm_items);
    xp_free(doc->toc);
    xp_free(doc);
}

int md_doc_resolve_image_path(const MdDoc* doc, int32_t img_idx, WCHAR* out, size_t cap) {
    const DocImage* im;
    const WCHAR* src;
    if (!doc || !out || cap == 0 || img_idx < 0 || (uint32_t)img_idx >= doc->image_count) return 0;
    out[0] = 0;
    im = &doc->images[img_idx];
    src = doc->pool.data + im->src_off;
    if (!src || im->src_len == 0) return 0;

    /* Skip remote http/https/data URLs so we never block UI on network */
    if (xp_wcsnicmp(src, L"http://", 7) == 0 ||
        xp_wcsnicmp(src, L"https://", 8) == 0 ||
        xp_wcsnicmp(src, L"data:", 5) == 0) {
        return 0;
    }

    xp_path_resolve_relative(doc->base_dir, src, out, cap);
    return out[0] ? 1 : 0;
}

void md_doc_probe_image(MdDoc* doc, int32_t img_idx) {
    DocImage* im;
    WCHAR full[512];
    int w = 0, h = 0;

    if (!doc || img_idx < 0 || (uint32_t)img_idx >= doc->image_count) return;
    im = &doc->images[img_idx];
    if (im->probed) return;
    im->probed = 1;

    if (im->hbmp && im->width > 0 && im->height > 0) {
        im->load_failed = 0;
        return;
    }
    if (!md_doc_resolve_image_path(doc, img_idx, full, 512)) {
        im->load_failed = 1;
        return;
    }
    if (xp_img_probe_size(full, &w, &h) && w > 0 && h > 0) {
        im->width = w;
        im->height = h;
        im->load_failed = 0;
    } else {
        im->load_failed = 1;
    }
}

void md_doc_ensure_image(MdDoc* doc, int32_t img_idx) {
    DocImage* im;
    WCHAR full[512];

    if (!doc || img_idx < 0 || (uint32_t)img_idx >= doc->image_count) return;
    im = &doc->images[img_idx];
    if (im->attempted) return;
    im->attempted = 1;
    im->probed = 1;

    if (!md_doc_resolve_image_path(doc, img_idx, full, 512)) {
        im->load_failed = 1;
        return;
    }
    im->hbmp = xp_img_load_file(full, &im->width, &im->height);
    im->load_failed = (im->hbmp == NULL) ? 1 : 0;
}

HBITMAP md_doc_load_image_full(const MdDoc* doc, int32_t img_idx, int* out_w, int* out_h) {
    WCHAR full[512];
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!md_doc_resolve_image_path(doc, img_idx, full, 512)) return NULL;
    return xp_img_load_file(full, out_w, out_h);
}

int md_doc_find_anchor(const MdDoc* doc, const WCHAR* anchor, size_t len) {
    uint32_t i;
    if (!doc || !anchor || len == 0) return -1;
    if (anchor[0] == L'#') { anchor++; len--; }
    for (i = 0; i < doc->block_count; i++) {
        const DocBlock* b = &doc->blocks[i];
        if (b->anchor_len == len &&
            xp_wcsnicmp(doc->pool.data + b->anchor_off, anchor, len) == 0) {
            return (int)i;
        }
    }
    return -1;
}

/* =========================================================================
 * Standalone HTML5 Exporter (clean, self-contained, zero CRT)
 * ========================================================================= */
static void html_esc_wstr(XpBuf* out, const WCHAR* ws, size_t wlen) {
    size_t ulen = 0, i;
    char* u8 = xp_wide_to_utf8(ws, wlen, &ulen);
    if (!u8) return;
    for (i = 0; i < ulen; i++) {
        char c = u8[i];
        if (c == '&') xp_buf_append_str(out, "&amp;");
        else if (c == '<') xp_buf_append_str(out, "&lt;");
        else if (c == '>') xp_buf_append_str(out, "&gt;");
        else if (c == '"') xp_buf_append_str(out, "&quot;");
        else xp_buf_append_ch(out, c);
    }
    xp_free(u8);
}

static void html_emit_runs(XpBuf* out, const MdDoc* doc, uint32_t start, uint32_t count) {
    uint32_t i;
    for (i = 0; i < count; i++) {
        const DocRun* r = &doc->runs[start + i];
        if (r->style & RUN_HARD_BREAK) {
            xp_buf_append_str(out, "<br>\n");
            continue;
        }
        if ((r->style & RUN_IMAGE) && r->img_idx >= 0) {
            const DocImage* im = &doc->images[r->img_idx];
            xp_buf_append_str(out, "<img src=\"");
            html_esc_wstr(out, doc->pool.data + im->src_off, im->src_len);
            xp_buf_append_str(out, "\" alt=\"");
            html_esc_wstr(out, doc->pool.data + im->alt_off, im->alt_len);
            xp_buf_append_str(out, "\">");
            continue;
        }
        if ((r->style & RUN_LINK) && r->link_idx >= 0) {
            const DocLink* lk = &doc->links[r->link_idx];
            xp_buf_append_str(out, "<a href=\"");
            html_esc_wstr(out, doc->pool.data + lk->href_off, lk->href_len);
            xp_buf_append_str(out, "\">");
        }
        if (r->style & RUN_BOLD) xp_buf_append_str(out, "<strong>");
        if (r->style & RUN_ITALIC) xp_buf_append_str(out, "<em>");
        if (r->style & RUN_CODE) xp_buf_append_str(out, "<code>");
        if (r->style & RUN_STRIKE) xp_buf_append_str(out, "<del>");
        if (r->style & RUN_UNDERLINE) xp_buf_append_str(out, "<u>");
        if (r->style & RUN_HIGHLIGHT) xp_buf_append_str(out, "<mark>");
        if (r->style & RUN_KBD) xp_buf_append_str(out, "<kbd>");
        if (r->style & RUN_SUP) xp_buf_append_str(out, "<sup>");
        if (r->style & RUN_SUB) xp_buf_append_str(out, "<sub>");

        html_esc_wstr(out, doc->pool.data + r->text_off, r->text_len);

        if (r->style & RUN_SUB) xp_buf_append_str(out, "</sub>");
        if (r->style & RUN_SUP) xp_buf_append_str(out, "</sup>");
        if (r->style & RUN_KBD) xp_buf_append_str(out, "</kbd>");
        if (r->style & RUN_HIGHLIGHT) xp_buf_append_str(out, "</mark>");
        if (r->style & RUN_UNDERLINE) xp_buf_append_str(out, "</u>");
        if (r->style & RUN_STRIKE) xp_buf_append_str(out, "</del>");
        if (r->style & RUN_CODE) xp_buf_append_str(out, "</code>");
        if (r->style & RUN_ITALIC) xp_buf_append_str(out, "</em>");
        if (r->style & RUN_BOLD) xp_buf_append_str(out, "</strong>");
        if ((r->style & RUN_LINK) && r->link_idx >= 0) xp_buf_append_str(out, "</a>");
    }
}

char* md_doc_export_html(const MdDoc* doc, const WCHAR* title, int theme_id, size_t* out_len) {
    XpBuf b;
    uint32_t i;
    const char* bg = (theme_id == 1) ? "#0d1117" : (theme_id == 2 ? "#f8f4e8" : "#ffffff");
    const char* fg = (theme_id == 1) ? "#e6edf3" : (theme_id == 2 ? "#3b3228" : "#1f2328");
    const char* cbg = (theme_id == 1) ? "#161b22" : (theme_id == 2 ? "#efe9d8" : "#f6f8fa");
    const char* brd = (theme_id == 1) ? "#30363d" : (theme_id == 2 ? "#d6ccb8" : "#d0d7de");
    const char* lnk = (theme_id == 1) ? "#58a6ff" : (theme_id == 2 ? "#8c5319" : "#0969da");

    xp_buf_init(&b);
    xp_buf_append_str(&b, "<!DOCTYPE html>\n<html lang=\"zh-CN\">\n<head>\n<meta charset=\"utf-8\">\n<title>");
    html_esc_wstr(&b, title ? title : L"Markdown", title ? xp_wcslen(title) : 8);
    xp_buf_append_str(&b, "</title>\n<style>\nbody{max-width:860px;margin:32px auto;padding:0 24px;"
                          "font-family:-apple-system,BlinkMacSystemFont,'Segoe UI','Microsoft YaHei',sans-serif;"
                          "line-height:1.65;background:");
    xp_buf_append_str(&b, bg);
    xp_buf_append_str(&b, ";color:");
    xp_buf_append_str(&b, fg);
    xp_buf_append_str(&b, ";}a{color:");
    xp_buf_append_str(&b, lnk);
    xp_buf_append_str(&b, ";}pre,code{font-family:Consolas,'Courier New',monospace;background:");
    xp_buf_append_str(&b, cbg);
    xp_buf_append_str(&b, ";border-radius:4px;}code{padding:2px 5px;}pre{padding:14px;overflow:auto;border:1px solid ");
    xp_buf_append_str(&b, brd);
    xp_buf_append_str(&b, ";}blockquote{margin:12px 0;padding:8px 16px;border-left:4px solid ");
    xp_buf_append_str(&b, lnk);
    xp_buf_append_str(&b, ";background:");
    xp_buf_append_str(&b, cbg);
    xp_buf_append_str(&b, ";}table{border-collapse:collapse;width:100%;margin:16px 0;}th,td{border:1px solid ");
    xp_buf_append_str(&b, brd);
    xp_buf_append_str(&b, ";padding:8px 12px;}th{background:");
    xp_buf_append_str(&b, cbg);
    xp_buf_append_str(&b, ";}img,svg{max-width:100%;height:auto;}hr{border:0;border-top:1px solid ");
    xp_buf_append_str(&b, brd);
    xp_buf_append_str(&b, ";margin:24px 0;}mark{background:#fff3a8;color:#111;padding:0 3px;}"
                          "figure.diagram{margin:18px 0;padding:12px;text-align:center;background:");
    xp_buf_append_str(&b, cbg);
    xp_buf_append_str(&b, ";border:1px solid ");
    xp_buf_append_str(&b, brd);
    xp_buf_append_str(&b, ";border-radius:6px;}details.diag-src{margin-top:8px;text-align:left;font-size:13px;}"
                          "details.diag-src summary{cursor:pointer;opacity:0.75;}\n</style>\n</head>\n<body>\n");

    for (i = 0; i < doc->block_count; i++) {
        const DocBlock* blk = &doc->blocks[i];
        if (blk->type == BLK_HEADING) {
            char tag[4] = {'h', (char)('0' + (blk->heading_level < 1 ? 1 : (blk->heading_level > 6 ? 6 : blk->heading_level))), 0, 0};
            xp_buf_append_ch(&b, '<'); xp_buf_append_str(&b, tag);
            if (blk->anchor_len > 0) {
                xp_buf_append_str(&b, " id=\"");
                html_esc_wstr(&b, doc->pool.data + blk->anchor_off, blk->anchor_len);
                xp_buf_append_ch(&b, '"');
            }
            xp_buf_append_ch(&b, '>');
            html_emit_runs(&b, doc, blk->run_start, blk->run_count);
            xp_buf_append_str(&b, "</"); xp_buf_append_str(&b, tag); xp_buf_append_str(&b, ">\n");
        } else if (blk->type == BLK_PARAGRAPH || blk->type == BLK_MATH_DISPLAY) {
            if (blk->quote_depth > 0) xp_buf_append_str(&b, "<blockquote>");
            xp_buf_append_str(&b, "<p>");
            if (blk->list_marker == MARKER_UL) xp_buf_append_str(&b, "&bull; ");
            else if (blk->list_marker == MARKER_OL) {
                char nb[16]; xp_uint_to_str(blk->list_number, nb, 16);
                xp_buf_append_str(&b, nb); xp_buf_append_str(&b, ". ");
            } else if (blk->list_marker == MARKER_TASK_UNCHECKED) {
                xp_buf_append_str(&b, "&#9744; ");
            } else if (blk->list_marker == MARKER_TASK_CHECKED) {
                xp_buf_append_str(&b, "&#9745; ");
            }
            html_emit_runs(&b, doc, blk->run_start, blk->run_count);
            xp_buf_append_str(&b, "</p>");
            if (blk->quote_depth > 0) xp_buf_append_str(&b, "</blockquote>");
            xp_buf_append_ch(&b, '\n');
        } else if (blk->type == BLK_CODE) {
            uint32_t ln;
            xp_buf_append_str(&b, "<pre><code");
            if (blk->extra_len > 0) {
                xp_buf_append_str(&b, " class=\"language-");
                html_esc_wstr(&b, doc->pool.data + blk->extra_off, blk->extra_len);
                xp_buf_append_ch(&b, '"');
            }
            xp_buf_append_ch(&b, '>');
            for (ln = 0; ln < blk->aux_count; ln++) {
                const DocCodeLine* cl = &doc->code_lines[blk->aux_start + ln];
                html_esc_wstr(&b, doc->pool.data + cl->text_off, cl->text_len);
                if (ln + 1 < blk->aux_count) xp_buf_append_ch(&b, '\n');
            }
            xp_buf_append_str(&b, "</code></pre>\n");
        } else if (blk->type == BLK_DIAGRAM) {
            const WCHAR* lang_s = (blk->extra_len > 0) ? (doc->pool.data + blk->extra_off) : L"mermaid";
            const WCHAR* src_s  = (blk->diag_src_len > 0) ? (doc->pool.data + blk->diag_src_off) : L"";
            DiagTheme dth;
            DiagScene sc;
            DiagMeasurer meas = { NULL, NULL };
            uint32_t ln;
            ThemeId tid = (theme_id == 1) ? THEME_DARK : (theme_id == 2 ? THEME_SEPIA : THEME_LIGHT);
            diagram_theme_from_app(&dth, theme_get(tid));
            diagram_scene_init(&sc);
            diagram_compile(&sc, lang_s, blk->extra_len, src_s, blk->diag_src_len, &dth, &meas);
            if (!sc.has_error && !sc.unsupported && sc.width > 0 && sc.height > 0) {
                size_t slen = 0;
                char* svg = diagram_export_svg(&sc, &dth, &slen);
                if (svg && slen > 0) {
                    xp_buf_append_str(&b, "<figure class=\"diagram\">\n");
                    xp_buf_append(&b, svg, slen);
                    xp_buf_append_str(&b, "<details class=\"diag-src\"><summary>Mermaid Source</summary><pre><code class=\"language-mermaid\">");
                    for (ln = 0; ln < blk->aux_count; ln++) {
                        const DocCodeLine* cl = &doc->code_lines[blk->aux_start + ln];
                        html_esc_wstr(&b, doc->pool.data + cl->text_off, cl->text_len);
                        if (ln + 1 < blk->aux_count) xp_buf_append_ch(&b, '\n');
                    }
                    xp_buf_append_str(&b, "</code></pre></details>\n</figure>\n");
                    xp_free(svg);
                    diagram_scene_free(&sc);
                    continue;
                }
                xp_free(svg);
            }
            diagram_scene_free(&sc);
            xp_buf_append_str(&b, "<pre><code class=\"language-mermaid\">");
            for (ln = 0; ln < blk->aux_count; ln++) {
                const DocCodeLine* cl = &doc->code_lines[blk->aux_start + ln];
                html_esc_wstr(&b, doc->pool.data + cl->text_off, cl->text_len);
                if (ln + 1 < blk->aux_count) xp_buf_append_ch(&b, '\n');
            }
            xp_buf_append_str(&b, "</code></pre>\n");
        } else if (blk->type == BLK_HR || blk->type == BLK_FOOTNOTE_SEP) {
            xp_buf_append_str(&b, "<hr>\n");
        } else if (blk->type == BLK_TABLE) {
            uint32_t r;
            xp_buf_append_str(&b, "<table>\n");
            for (r = 0; r < blk->aux_count; r++) {
                const DocTableRow* tr = &doc->table_rows[blk->aux_start + r];
                uint32_t ci;
                xp_buf_append_str(&b, "<tr>");
                for (ci = 0; ci < tr->cell_count; ci++) {
                    const DocTableCell* td = &doc->table_cells[tr->cell_start + ci];
                    const char* ttag = td->is_header ? "th" : "td";
                    xp_buf_append_ch(&b, '<'); xp_buf_append_str(&b, ttag);
                    if (td->align == ALIGN_CENTER) xp_buf_append_str(&b, " style=\"text-align:center\"");
                    else if (td->align == ALIGN_RIGHT) xp_buf_append_str(&b, " style=\"text-align:right\"");
                    xp_buf_append_ch(&b, '>');
                    html_emit_runs(&b, doc, td->run_start, td->run_count);
                    xp_buf_append_str(&b, "</"); xp_buf_append_str(&b, ttag); xp_buf_append_ch(&b, '>');
                }
                xp_buf_append_str(&b, "</tr>\n");
            }
            xp_buf_append_str(&b, "</table>\n");
        }
    }
    xp_buf_append_str(&b, "</body>\n</html>\n");
    if (out_len) *out_len = b.len;
    return b.data;
}
