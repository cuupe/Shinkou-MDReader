#include "anno.h"

/* =========================================================================
 * Pure Zero-CRT SHA-256 (FIPS 180-4, IA-32 safe, no 64-bit div)
 * ========================================================================= */
static const uint32_t SHA256_K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

#define ROR32(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha256_transform(uint32_t st[8], const unsigned char blk[64]) {
    uint32_t w[64];
    uint32_t a, b, c, d, e, f, g, h;
    int i;
    for (i = 0; i < 16; i++) {
        w[i] = ((uint32_t)blk[i * 4] << 24) | ((uint32_t)blk[i * 4 + 1] << 16) |
               ((uint32_t)blk[i * 4 + 2] << 8) | (uint32_t)blk[i * 4 + 3];
    }
    for (i = 16; i < 64; i++) {
        uint32_t s0 = ROR32(w[i - 15], 7) ^ ROR32(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = ROR32(w[i - 2], 17) ^ ROR32(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = st[0]; b = st[1]; c = st[2]; d = st[3];
    e = st[4]; f = st[5]; g = st[6]; h = st[7];
    for (i = 0; i < 64; i++) {
        uint32_t S1 = ROR32(e, 6) ^ ROR32(e, 11) ^ ROR32(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + S1 + ch + SHA256_K[i] + w[i];
        uint32_t S0 = ROR32(a, 2) ^ ROR32(a, 13) ^ ROR32(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    st[0] += a; st[1] += b; st[2] += c; st[3] += d;
    st[4] += e; st[5] += f; st[6] += g; st[7] += h;
}

void anno_sha256_hex(const void* data, size_t len, char out_hex[65]) {
    static const char HEX[] = "0123456789abcdef";
    uint32_t st[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    const unsigned char* p = (const unsigned char*)data;
    unsigned char buf[64];
    size_t rem = len;
    uint32_t bit_lo, bit_hi;
    int i;

    if (!p) rem = len = 0;
    while (rem >= 64) {
        sha256_transform(st, p);
        p += 64;
        rem -= 64;
    }
    memset(buf, 0, sizeof(buf));
    if (rem > 0) memcpy(buf, p, rem);
    buf[rem] = 0x80;
    if (rem >= 56) {
        sha256_transform(st, buf);
        memset(buf, 0, sizeof(buf));
    }
    bit_lo = (uint32_t)(len << 3);
    bit_hi = (uint32_t)(len >> 29);
    buf[56] = (unsigned char)(bit_hi >> 24);
    buf[57] = (unsigned char)(bit_hi >> 16);
    buf[58] = (unsigned char)(bit_hi >> 8);
    buf[59] = (unsigned char)(bit_hi);
    buf[60] = (unsigned char)(bit_lo >> 24);
    buf[61] = (unsigned char)(bit_lo >> 16);
    buf[62] = (unsigned char)(bit_lo >> 8);
    buf[63] = (unsigned char)(bit_lo);
    sha256_transform(st, buf);

    for (i = 0; i < 8; i++) {
        out_hex[i * 8 + 0] = HEX[(st[i] >> 28) & 15];
        out_hex[i * 8 + 1] = HEX[(st[i] >> 24) & 15];
        out_hex[i * 8 + 2] = HEX[(st[i] >> 20) & 15];
        out_hex[i * 8 + 3] = HEX[(st[i] >> 16) & 15];
        out_hex[i * 8 + 4] = HEX[(st[i] >> 12) & 15];
        out_hex[i * 8 + 5] = HEX[(st[i] >> 8)  & 15];
        out_hex[i * 8 + 6] = HEX[(st[i] >> 4)  & 15];
        out_hex[i * 8 + 7] = HEX[(st[i])       & 15];
    }
    out_hex[64] = 0;
}

/* =========================================================================
 * Lifecycle & Document Binding
 * ========================================================================= */
void anno_init(AnnoDoc* ad) {
    memset(ad, 0, sizeof(*ad));
    ad->active_tool    = ANNO_TOOL_SELECT;
    ad->hl_color       = RGB(255, 243, 163); /* Warm Yellow */
    ad->fg_color       = RGB(201, 42, 42);   /* Crimson Red */
    ad->pen_color      = RGB(224, 49, 49);   /* Crimson Red */
    ad->pen_width      = 3;
    ad->auto_align     = 1;
    ad->bg_img_fit     = ANNO_BGFIT_COVER;
    ad->bg_img_opacity = 35;
    ad->bg_img_auto    = 1;
}

static void free_strokes_only(AnnoDoc* ad) {
    uint32_t i;
    for (i = 0; i < ad->stroke_count; i++) {
        xp_free(ad->strokes[i].pts);
    }
    xp_free(ad->strokes);
    ad->strokes = NULL;
    ad->stroke_count = 0;
    ad->stroke_cap = 0;
}

static void snapshot_free(AnnoSnapshot* sn) {
    uint32_t i;
    xp_free(sn->highlights);
    for (i = 0; i < sn->stroke_count; i++) {
        xp_free(sn->strokes[i].pts);
    }
    xp_free(sn->strokes);
    memset(sn, 0, sizeof(*sn));
}

static void snapshot_capture(const AnnoDoc* ad, AnnoSnapshot* out) {
    uint32_t i;
    memset(out, 0, sizeof(*out));
    out->has_custom_bg  = ad->has_custom_bg;
    out->custom_bg      = ad->custom_bg;
    out->has_custom_fg  = ad->has_custom_fg;
    out->custom_fg      = ad->custom_fg;
    out->has_bg_img     = ad->has_bg_img;
    xp_wcscpy_s(out->bg_img_path, MAX_PATH, ad->bg_img_path);
    out->bg_img_fit     = ad->bg_img_fit;
    out->bg_img_opacity = ad->bg_img_opacity;
    out->bg_img_auto    = ad->bg_img_auto;
    out->next_seq       = ad->next_seq;

    if (ad->hl_count > 0) {
        out->highlights = (AnnoHighlight*)xp_malloc(ad->hl_count * sizeof(AnnoHighlight));
        if (out->highlights) {
            memcpy(out->highlights, ad->highlights, ad->hl_count * sizeof(AnnoHighlight));
            out->hl_count = ad->hl_count;
        }
    }
    if (ad->stroke_count > 0) {
        out->strokes = (AnnoStroke*)xp_calloc(ad->stroke_count, sizeof(AnnoStroke));
        if (out->strokes) {
            out->stroke_count = ad->stroke_count;
            for (i = 0; i < ad->stroke_count; i++) {
                out->strokes[i] = ad->strokes[i];
                out->strokes[i].pts = NULL;
                out->strokes[i].pt_cap = ad->strokes[i].pt_count;
                if (ad->strokes[i].pt_count > 0 && ad->strokes[i].pts) {
                    out->strokes[i].pts = (AnnoPoint*)xp_malloc(ad->strokes[i].pt_count * sizeof(AnnoPoint));
                    if (out->strokes[i].pts) {
                        memcpy(out->strokes[i].pts, ad->strokes[i].pts, ad->strokes[i].pt_count * sizeof(AnnoPoint));
                    } else {
                        out->strokes[i].pt_count = 0;
                        out->strokes[i].pt_cap = 0;
                    }
                }
            }
        }
    }
}

static void snapshot_restore_move(AnnoDoc* ad, AnnoSnapshot* sn) {
    xp_free(ad->highlights);
    free_strokes_only(ad);
    ad->highlights     = sn->highlights;
    ad->hl_count       = sn->hl_count;
    ad->hl_cap         = sn->hl_count;
    ad->strokes        = sn->strokes;
    ad->stroke_count   = sn->stroke_count;
    ad->stroke_cap     = sn->stroke_count;
    ad->has_custom_bg  = sn->has_custom_bg;
    ad->custom_bg      = sn->custom_bg;
    ad->has_custom_fg  = sn->has_custom_fg;
    ad->custom_fg      = sn->custom_fg;
    ad->has_bg_img     = sn->has_bg_img;
    xp_wcscpy_s(ad->bg_img_path, MAX_PATH, sn->bg_img_path);
    ad->bg_img_fit     = sn->bg_img_fit;
    ad->bg_img_opacity = sn->bg_img_opacity;
    ad->bg_img_auto    = sn->bg_img_auto;
    ad->next_seq       = sn->next_seq;
    ad->dirty          = 1;
    memset(sn, 0, sizeof(*sn));
}

void anno_clear_history(AnnoDoc* ad) {
    int i;
    if (ad->undo_stack) {
        for (i = 0; i < ad->undo_count; i++) snapshot_free(&ad->undo_stack[i]);
    }
    if (ad->redo_stack) {
        for (i = 0; i < ad->redo_count; i++) snapshot_free(&ad->redo_stack[i]);
    }
    ad->undo_count = 0;
    ad->redo_count = 0;
}

static int ensure_history_stacks(AnnoDoc* ad) {
    if (!ad->undo_stack) ad->undo_stack = (AnnoSnapshot*)xp_calloc(ANNO_HISTORY_MAX, sizeof(AnnoSnapshot));
    if (!ad->redo_stack) ad->redo_stack = (AnnoSnapshot*)xp_calloc(ANNO_HISTORY_MAX, sizeof(AnnoSnapshot));
    return (ad->undo_stack && ad->redo_stack);
}

void anno_push_undo(AnnoDoc* ad) {
    int i;
    if (!ensure_history_stacks(ad)) return;
    /* Clear redo stack on any new edit */
    for (i = 0; i < ad->redo_count; i++) snapshot_free(&ad->redo_stack[i]);
    ad->redo_count = 0;

    if (ad->undo_count >= ANNO_HISTORY_MAX) {
        snapshot_free(&ad->undo_stack[0]);
        memmove(&ad->undo_stack[0], &ad->undo_stack[1], (ANNO_HISTORY_MAX - 1) * sizeof(AnnoSnapshot));
        ad->undo_count = ANNO_HISTORY_MAX - 1;
    }
    snapshot_capture(ad, &ad->undo_stack[ad->undo_count]);
    ad->undo_count++;
}

void anno_discard_top_undo(AnnoDoc* ad) {
    if (ad->undo_stack && ad->undo_count > 0) {
        ad->undo_count--;
        snapshot_free(&ad->undo_stack[ad->undo_count]);
    }
}

int anno_can_undo(const AnnoDoc* ad) {
    return (ad->undo_stack && ad->undo_count > 0);
}

int anno_can_redo(const AnnoDoc* ad) {
    return (ad->redo_stack && ad->redo_count > 0);
}

int anno_undo(AnnoDoc* ad) {
    AnnoSnapshot prev;
    if (!anno_can_undo(ad) || !ensure_history_stacks(ad)) return 0;
    if (ad->redo_count >= ANNO_HISTORY_MAX) {
        snapshot_free(&ad->redo_stack[0]);
        memmove(&ad->redo_stack[0], &ad->redo_stack[1], (ANNO_HISTORY_MAX - 1) * sizeof(AnnoSnapshot));
        ad->redo_count = ANNO_HISTORY_MAX - 1;
    }
    snapshot_capture(ad, &ad->redo_stack[ad->redo_count]);
    ad->redo_count++;

    ad->undo_count--;
    prev = ad->undo_stack[ad->undo_count];
    memset(&ad->undo_stack[ad->undo_count], 0, sizeof(AnnoSnapshot));
    snapshot_restore_move(ad, &prev);
    return 1;
}

int anno_redo(AnnoDoc* ad) {
    AnnoSnapshot next;
    if (!anno_can_redo(ad) || !ensure_history_stacks(ad)) return 0;
    if (ad->undo_count >= ANNO_HISTORY_MAX) {
        snapshot_free(&ad->undo_stack[0]);
        memmove(&ad->undo_stack[0], &ad->undo_stack[1], (ANNO_HISTORY_MAX - 1) * sizeof(AnnoSnapshot));
        ad->undo_count = ANNO_HISTORY_MAX - 1;
    }
    snapshot_capture(ad, &ad->undo_stack[ad->undo_count]);
    ad->undo_count++;

    ad->redo_count--;
    next = ad->redo_stack[ad->redo_count];
    memset(&ad->redo_stack[ad->redo_count], 0, sizeof(AnnoSnapshot));
    snapshot_restore_move(ad, &next);
    return 1;
}

void anno_free(AnnoDoc* ad) {
    anno_clear_history(ad);
    xp_free(ad->undo_stack);
    xp_free(ad->redo_stack);
    ad->undo_stack = NULL;
    ad->redo_stack = NULL;
    xp_free(ad->highlights);
    ad->highlights = NULL;
    ad->hl_count = 0;
    ad->hl_cap = 0;
    free_strokes_only(ad);
}

void anno_bind_document(AnnoDoc* ad, const char* utf8, size_t len, const WCHAR* doc_name, int clear_data) {
    anno_sha256_hex(utf8, len, ad->doc_sha256);
    ad->doc_size = len;
    if (doc_name && doc_name[0]) {
        /* Keep just basename for portable doc_name display */
        const WCHAR* base = doc_name;
        const WCHAR* p;
        for (p = doc_name; *p; p++) {
            if (*p == L'\\' || *p == L'/') base = p + 1;
        }
        xp_wcscpy_s(ad->doc_name, MAX_PATH, base);
    } else {
        xp_wcscpy_s(ad->doc_name, MAX_PATH, L"untitled.md");
    }
    if (clear_data) {
        anno_clear_history(ad);
        anno_clear_all(ad);
        /* Keep user reading background preferences (custom bg/fg/image) across document switches! */
        ad->mdnote_path[0] = 0;
        ad->dirty = 0;
    }
}

void anno_clear_highlights(AnnoDoc* ad) {
    if (ad->hl_count > 0) {
        ad->hl_count = 0;
        ad->dirty = 1;
    }
}

void anno_clear_strokes(AnnoDoc* ad) {
    if (ad->stroke_count > 0) {
        uint32_t i;
        for (i = 0; i < ad->stroke_count; i++) {
            xp_free(ad->strokes[i].pts);
            ad->strokes[i].pts = NULL;
            ad->strokes[i].pt_count = 0;
            ad->strokes[i].pt_cap = 0;
        }
        ad->stroke_count = 0;
        ad->dirty = 1;
    }
}

void anno_clear_all(AnnoDoc* ad) {
    anno_clear_highlights(ad);
    anno_clear_strokes(ad);
}

int anno_has_any(const AnnoDoc* ad) {
    return (ad->hl_count > 0 || ad->stroke_count > 0 || ad->has_custom_bg || ad->has_custom_fg || ad->has_bg_img);
}

int anno_has_unsaved(const AnnoDoc* ad) {
    if (!ad || !ad->dirty) return 0;
    return (ad->hl_count > 0 || ad->stroke_count > 0 || ad->mdnote_path[0] != 0);
}

static void capture_one_anchor(AnnoHighlight* h, const WCHAR* flat_text, size_t flat_len) {
    uint32_t s, e, len, pre_s, post_e;
    if (!h || !flat_text || flat_len == 0) return;
    if (h->flat_start >= flat_len || h->flat_end <= h->flat_start) return;
    s = h->flat_start;
    e = (h->flat_end <= flat_len) ? h->flat_end : (uint32_t)flat_len;
    len = e - s;
    if (len > 47) len = 47;
    memcpy(h->anchor_text, flat_text + s, len * sizeof(WCHAR));
    h->anchor_text[len] = 0;
    h->anchor_len = (uint8_t)len;

    pre_s = (s > 15) ? (s - 15) : 0;
    h->pre_len = (uint8_t)(s - pre_s);
    if (h->pre_len > 0) memcpy(h->anchor_pre, flat_text + pre_s, h->pre_len * sizeof(WCHAR));
    h->anchor_pre[h->pre_len] = 0;

    post_e = (e + 15 <= flat_len) ? (e + 15) : (uint32_t)flat_len;
    h->post_len = (uint8_t)(post_e - e);
    if (h->post_len > 0) memcpy(h->anchor_post, flat_text + e, h->post_len * sizeof(WCHAR));
    h->anchor_post[h->post_len] = 0;
}

void anno_capture_anchors(AnnoDoc* ad, const WCHAR* flat_text, size_t flat_len) {
    uint32_t i;
    if (!ad || !flat_text || flat_len == 0) return;
    for (i = 0; i < ad->hl_count; i++) {
        if (ad->highlights[i].anchor_len == 0) {
            capture_one_anchor(&ad->highlights[i], flat_text, flat_len);
        }
    }
}

int anno_relocate_anchors(AnnoDoc* ad, const WCHAR* flat_text, size_t flat_len) {
    uint32_t i;
    int relocated = 0;
    if (!ad || !flat_text || flat_len == 0) return 0;

    for (i = 0; i < ad->hl_count; i++) {
        AnnoHighlight* h = &ad->highlights[i];
        uint32_t orig_span;
        if (h->anchor_len == 0) {
            capture_one_anchor(h, flat_text, flat_len);
            continue;
        }
        /* Fast path: text at current [flat_start..] still matches anchor */
        if (h->flat_start + h->anchor_len <= flat_len &&
            memcmp(flat_text + h->flat_start, h->anchor_text, h->anchor_len * sizeof(WCHAR)) == 0) {
            continue;
        }
        /* Search for best match of anchor_text scored by prefix/suffix context and proximity */
        orig_span = (h->flat_end > h->flat_start) ? (h->flat_end - h->flat_start) : h->anchor_len;
        {
            size_t pos;
            int best_score = -1;
            uint32_t best_pos = 0;
            uint32_t best_dist = 0xFFFFFFFFu;
            size_t limit = (flat_len >= h->anchor_len) ? (flat_len - h->anchor_len + 1) : 0;

            for (pos = 0; pos < limit; pos++) {
                if (flat_text[pos] == h->anchor_text[0] &&
                    memcmp(flat_text + pos, h->anchor_text, h->anchor_len * sizeof(WCHAR)) == 0) {
                    int score = 100;
                    uint32_t dist = (pos >= h->flat_start) ? (uint32_t)(pos - h->flat_start) : (uint32_t)(h->flat_start - pos);
                    if (h->pre_len > 0 && pos >= h->pre_len &&
                        memcmp(flat_text + pos - h->pre_len, h->anchor_pre, h->pre_len * sizeof(WCHAR)) == 0) {
                        score += 50;
                    }
                    if (h->post_len > 0 && pos + orig_span + h->post_len <= flat_len &&
                        memcmp(flat_text + pos + orig_span, h->anchor_post, h->post_len * sizeof(WCHAR)) == 0) {
                        score += 50;
                    }
                    if (score > best_score || (score == best_score && dist < best_dist)) {
                        best_score = score;
                        best_pos = (uint32_t)pos;
                        best_dist = dist;
                    }
                }
            }
            if (best_score >= 0) {
                h->flat_start = best_pos;
                h->flat_end   = best_pos + orig_span;
                if (h->flat_end > flat_len) h->flat_end = (uint32_t)flat_len;
                capture_one_anchor(h, flat_text, flat_len);
                relocated++;
            }
        }
    }
    return relocated;
}

typedef struct AnnoSortItem {
    uint32_t idx;
    uint32_t start;
    uint32_t end;
} AnnoSortItem;

static int cmp_anno_sort(const void* a, const void* b) {
    const AnnoSortItem* x = (const AnnoSortItem*)a;
    const AnnoSortItem* y = (const AnnoSortItem*)b;
    if (x->start != y->start) return (x->start < y->start) ? -1 : 1;
    if (x->end != y->end) return (x->end < y->end) ? -1 : 1;
    return (x->idx < y->idx) ? -1 : 1;
}

static void append_hex_color(XpBuf* out, COLORREF c);

char* anno_export_markdown(const AnnoDoc* ad, const WCHAR* flat_text, size_t flat_len,
                           const WCHAR* doc_title, size_t* out_len) {
    XpBuf out;
    AnnoSortItem* order = NULL;
    uint32_t i;
    if (out_len) *out_len = 0;
    if (!ad) return NULL;

    xp_buf_init(&out);
    xp_buf_append_str(&out, "# ");
    if (doc_title && doc_title[0]) {
        size_t ul = 0;
        char* u8 = xp_wide_to_utf8(doc_title, xp_wcslen(doc_title), &ul);
        if (u8) { xp_buf_append(&out, u8, ul); xp_free(u8); }
    } else {
        xp_buf_append_str(&out, "Document");
    }
    xp_buf_append_str(&out, " - Review Notes\r\n\r\n");

    if (ad->hl_count > 0 && flat_text && flat_len > 0) {
        order = (AnnoSortItem*)xp_malloc(ad->hl_count * sizeof(AnnoSortItem));
        if (order) {
            for (i = 0; i < ad->hl_count; i++) {
                order[i].idx   = i;
                order[i].start = ad->highlights[i].flat_start;
                order[i].end   = ad->highlights[i].flat_end;
            }
            qsort(order, ad->hl_count, sizeof(AnnoSortItem), cmp_anno_sort);
            for (i = 0; i < ad->hl_count; i++) {
                const AnnoHighlight* h = &ad->highlights[order[i].idx];
                uint32_t s = h->flat_start;
                uint32_t e = (h->flat_end <= flat_len) ? h->flat_end : (uint32_t)flat_len;
                char* excerpt;
                size_t elen = 0, k;
                if (s >= e) continue;

                xp_buf_append_str(&out, "- **[");
                if (h->flags & ANNO_STYLE_BG) xp_buf_append_str(&out, "Highlight");
                else if (h->flags & ANNO_STYLE_FG) xp_buf_append_str(&out, "Color");
                else if (h->flags & ANNO_STYLE_WAVY) xp_buf_append_str(&out, "Wavy");
                else if (h->flags & ANNO_STYLE_UNDERLINE) xp_buf_append_str(&out, "Underline");
                else if (h->flags & ANNO_STYLE_STRIKE) xp_buf_append_str(&out, "Strike");
                else xp_buf_append_str(&out, "Note");
                xp_buf_append_ch(&out, ' ');
                append_hex_color(&out, h->color);
                xp_buf_append_str(&out, "]** ");

                excerpt = xp_wide_to_utf8(flat_text + s, e - s, &elen);
                if (excerpt) {
                    for (k = 0; k < elen; k++) {
                        if (excerpt[k] == '\r' || excerpt[k] == '\n') xp_buf_append_ch(&out, ' ');
                        else xp_buf_append_ch(&out, excerpt[k]);
                    }
                    xp_free(excerpt);
                }
                xp_buf_append_str(&out, "\r\n");
            }
            xp_free(order);
        }
    } else {
        xp_buf_append_str(&out, "_No text annotations found._\r\n");
    }

    if (ad->stroke_count > 0) {
        xp_buf_append_str(&out, "\r\n---\r\n\r\n_Freehand strokes recorded in `.mdnote`: ");
        xp_buf_append_int(&out, (int)ad->stroke_count);
        xp_buf_append_str(&out, "_\r\n");
    }

    if (out_len) *out_len = out.len;
    return out.data;
}

/* =========================================================================
 * Text Background / Font Color / Underline / Wavy / Strike Annotations
 * ========================================================================= */
int anno_add_text_style(AnnoDoc* ad, uint32_t flat_a, uint32_t flat_b, COLORREF color, uint8_t flags) {
    uint32_t s = (flat_a < flat_b) ? flat_a : flat_b;
    uint32_t e = (flat_a < flat_b) ? flat_b : flat_a;
    if (s >= e || flags == 0) return 0;

    if (ad->hl_count >= ad->hl_cap) {
        uint32_t ncap = ad->hl_cap ? ad->hl_cap * 2 : 32;
        AnnoHighlight* np = (AnnoHighlight*)xp_realloc(ad->highlights, ncap * sizeof(AnnoHighlight));
        if (!np) return 0;
        ad->highlights = np;
        ad->hl_cap = ncap;
    }
    memset(&ad->highlights[ad->hl_count], 0, sizeof(AnnoHighlight));
    ad->highlights[ad->hl_count].flat_start = s;
    ad->highlights[ad->hl_count].flat_end   = e;
    ad->highlights[ad->hl_count].color      = color;
    ad->highlights[ad->hl_count].flags      = flags;
    ad->highlights[ad->hl_count].seq        = ++ad->next_seq;
    ad->hl_count++;
    ad->dirty = 1;
    return 1;
}

int anno_add_highlight(AnnoDoc* ad, uint32_t flat_a, uint32_t flat_b, COLORREF color) {
    return anno_add_text_style(ad, flat_a, flat_b, color, ANNO_STYLE_BG);
}

int anno_has_highlight_at(const AnnoDoc* ad, uint32_t flat_pos) {
    uint32_t i;
    for (i = 0; i < ad->hl_count; i++) {
        if (flat_pos >= ad->highlights[i].flat_start && flat_pos < ad->highlights[i].flat_end) {
            return 1;
        }
    }
    return 0;
}

int anno_remove_highlight_at(AnnoDoc* ad, uint32_t flat_pos) {
    int removed = 0;
    uint32_t i = ad->hl_count;
    while (i > 0) {
        i--;
        if (flat_pos >= ad->highlights[i].flat_start && flat_pos < ad->highlights[i].flat_end) {
            if (i + 1 < ad->hl_count) {
                memmove(&ad->highlights[i], &ad->highlights[i + 1],
                        (ad->hl_count - i - 1) * sizeof(AnnoHighlight));
            }
            ad->hl_count--;
            removed = 1;
            ad->dirty = 1;
            break; /* remove topmost highlight at this spot */
        }
    }
    return removed;
}

int anno_remove_highlights_in_range(AnnoDoc* ad, uint32_t flat_a, uint32_t flat_b) {
    uint32_t s = (flat_a < flat_b) ? flat_a : flat_b;
    uint32_t e = (flat_a < flat_b) ? flat_b : flat_a;
    int removed = 0;
    uint32_t i = 0;
    if (s >= e) return 0;

    while (i < ad->hl_count) {
        AnnoHighlight h = ad->highlights[i];
        if (h.flat_end <= s || h.flat_start >= e) {
            i++;
            continue;
        }
        removed = 1;
        ad->dirty = 1;
        if (h.flat_start < s && h.flat_end > e) {
            /* Split into two remaining pieces: [h.flat_start, s) and [e, h.flat_end) */
            ad->highlights[i].flat_end = s;
            anno_add_text_style(ad, e, h.flat_end, h.color, h.flags);
            i++;
        } else if (h.flat_start < s) {
            ad->highlights[i].flat_end = s;
            i++;
        } else if (h.flat_end > e) {
            ad->highlights[i].flat_start = e;
            i++;
        } else {
            /* Fully covered: delete */
            if (i + 1 < ad->hl_count) {
                memmove(&ad->highlights[i], &ad->highlights[i + 1],
                        (ad->hl_count - i - 1) * sizeof(AnnoHighlight));
            }
            ad->hl_count--;
        }
    }
    return removed;
}

/* =========================================================================
 * Freehand Brush Strokes & Segment Eraser
 * ========================================================================= */
int32_t anno_to_logical10(int screen_px, int dpi, int zoom_pct) {
    int denom = MulDiv(dpi > 0 ? dpi : 96, zoom_pct > 0 ? zoom_pct : 100, 100);
    if (denom < 24) denom = 24;
    return (int32_t)MulDiv(screen_px, 960, denom);
}

int anno_from_logical10(int32_t log10, int dpi, int zoom_pct) {
    int num = MulDiv(dpi > 0 ? dpi : 96, zoom_pct > 0 ? zoom_pct : 100, 100);
    if (num < 24) num = 24;
    return MulDiv((int)log10, num, 960);
}

int anno_stroke_begin(AnnoDoc* ad, COLORREF color, int width_px, uint8_t alpha, int32_t x10, int32_t y10) {
    AnnoStroke* s;
    if (ad->stroke_count >= ad->stroke_cap) {
        uint32_t ncap = ad->stroke_cap ? ad->stroke_cap * 2 : 32;
        AnnoStroke* np = (AnnoStroke*)xp_realloc(ad->strokes, ncap * sizeof(AnnoStroke));
        if (!np) return 0;
        ad->strokes = np;
        ad->stroke_cap = ncap;
    }
    s = &ad->strokes[ad->stroke_count];
    memset(s, 0, sizeof(*s));
    s->color    = color;
    s->width_px = width_px < 1 ? 1 : (width_px > 48 ? 48 : width_px);
    s->alpha    = alpha;
    s->seq      = ++ad->next_seq;
    s->min_x = s->max_x = x10;
    s->min_y = s->max_y = y10;
    s->pts = (AnnoPoint*)xp_malloc(32 * sizeof(AnnoPoint));
    if (!s->pts) return 0;
    s->pt_cap = 32;
    s->pts[0].x = x10;
    s->pts[0].y = y10;
    s->pt_count = 1;
    ad->stroke_count++;
    ad->dirty = 1;
    return 1;
}

int anno_stroke_add_point(AnnoDoc* ad, int32_t x10, int32_t y10) {
    AnnoStroke* s;
    AnnoPoint prev;
    int32_t dx, dy;
    if (ad->stroke_count == 0) return 0;
    s = &ad->strokes[ad->stroke_count - 1];
    if (s->pt_count > 0) {
        prev = s->pts[s->pt_count - 1];
        dx = x10 - prev.x;
        dy = y10 - prev.y;
        /* Ignore tiny < 1.8px micro-jitter for clean smooth curves */
        if (dx * dx + dy * dy < 324) return 0;
    }
    if (s->pt_count >= s->pt_cap) {
        uint32_t ncap = s->pt_cap ? s->pt_cap * 2 : 32;
        AnnoPoint* np = (AnnoPoint*)xp_realloc(s->pts, ncap * sizeof(AnnoPoint));
        if (!np) return 0;
        s->pts = np;
        s->pt_cap = ncap;
    }
    s->pts[s->pt_count].x = x10;
    s->pts[s->pt_count].y = y10;
    s->pt_count++;
    if (x10 < s->min_x) s->min_x = x10;
    if (x10 > s->max_x) s->max_x = x10;
    if (y10 < s->min_y) s->min_y = y10;
    if (y10 > s->max_y) s->max_y = y10;
    return 1;
}

int anno_stroke_set_straight(AnnoDoc* ad, int32_t x10, int32_t y10) {
    AnnoStroke* s;
    int32_t sx, sy, dx, dy, ax, ay, ex, ey;
    if (ad->stroke_count == 0) return 0;
    s = &ad->strokes[ad->stroke_count - 1];
    if (s->pt_count == 0) return 0;
    sx = s->pts[0].x;
    sy = s->pts[0].y;
    dx = x10 - sx;
    dy = y10 - sy;
    ax = dx < 0 ? -dx : dx;
    ay = dy < 0 ? -dy : dy;
    /* Snap live ruler to horizontal or vertical when close to axis */
    if (ax >= ay * 2) {
        ex = x10; ey = sy;
    } else if (ay >= ax * 2) {
        ex = sx;  ey = y10;
    } else {
        ex = x10; ey = y10;
    }
    if (s->pt_cap < 2) return 0;
    s->pts[1].x = ex;
    s->pts[1].y = ey;
    s->pt_count = 2;
    s->min_x = sx < ex ? sx : ex;
    s->max_x = sx > ex ? sx : ex;
    s->min_y = sy < ey ? sy : ey;
    s->max_y = sy > ey ? sy : ey;
    return 1;
}

int anno_stroke_auto_align(AnnoDoc* ad, int has_line, int32_t line_top10, int32_t line_base10,
                           int32_t line_bot10, int force_straight) {
    AnnoStroke* s;
    int32_t span_x, span_y, vx, vy, avx, avy;
    int32_t dx_sum = 0, dy_sum = 0;
    int32_t bx0, by0;
    uint32_t i;

    if (ad->stroke_count == 0) return 0;
    s = &ad->strokes[ad->stroke_count - 1];
    if (s->pt_count < 2) return 0;

    span_x = s->max_x - s->min_x;
    span_y = s->max_y - s->min_y;
    bx0 = s->pts[0].x;
    by0 = s->pts[0].y;
    vx = s->pts[s->pt_count - 1].x - bx0;
    vy = s->pts[s->pt_count - 1].y - by0;
    avx = vx < 0 ? -vx : vx;
    avy = vy < 0 ? -vy : vy;

    /* Accumulate relative deltas in 32-bit int (zero 64-bit __alldiv on IA-32!) */
    for (i = 0; i < s->pt_count; i++) {
        dx_sum += (s->pts[i].x - bx0);
        dy_sum += (s->pts[i].y - by0);
    }

    /* 1. Horizontal stroke -> snap cleanly onto text line (marker center / pen underline / strike) */
    if ((span_x >= 180 && span_y * 4 <= span_x && avx * 2 >= span_x) ||
        (force_straight && avx >= avy && avx >= 40)) {
        int32_t avg_y10 = by0 + (dy_sum / (int32_t)s->pt_count);
        int32_t target_y10 = avg_y10;
        int32_t x0 = s->min_x;
        int32_t x1 = s->max_x;

        if (has_line && line_bot10 > line_top10) {
            int32_t mid10 = (line_top10 + line_bot10) / 2;
            int32_t lh10  = line_bot10 - line_top10;
            if (s->alpha < 250) {
                /* Translucent marker: align band right across text line center */
                target_y10 = mid10;
            } else {
                /* Solid pen: lower portion snaps to crisp baseline underline, middle snaps to strikethrough */
                if (avg_y10 >= mid10 + lh10 / 8) {
                    target_y10 = line_base10 + 25;
                } else if (avg_y10 >= line_top10 - 20 && avg_y10 <= line_bot10 + 20) {
                    target_y10 = mid10;
                }
            }
        }
        s->pts[0].x = x0; s->pts[0].y = target_y10;
        s->pts[1].x = x1; s->pts[1].y = target_y10;
        s->pt_count = 2;
        s->min_x = x0; s->max_x = x1;
        s->min_y = target_y10; s->max_y = target_y10;
        return 1;
    }

    /* 2. Vertical stroke (e.g. margin bar alongside a paragraph) -> crisp vertical line */
    if ((span_y >= 180 && span_x * 4 <= span_y && avy * 2 >= span_y) ||
        (force_straight && avy > avx && avy >= 40)) {
        int32_t avg_x10 = bx0 + (dx_sum / (int32_t)s->pt_count);
        int32_t y0 = s->min_y;
        int32_t y1 = s->max_y;
        s->pts[0].x = avg_x10; s->pts[0].y = y0;
        s->pts[1].x = avg_x10; s->pts[1].y = y1;
        s->pt_count = 2;
        s->min_x = avg_x10; s->max_x = avg_x10;
        s->min_y = y0; s->max_y = y1;
        return 1;
    }

    /* 3. Forced straight diagonal (holding Shift) */
    if (force_straight) {
        AnnoPoint a = s->pts[0];
        AnnoPoint b = s->pts[s->pt_count - 1];
        s->pts[0] = a;
        s->pts[1] = b;
        s->pt_count = 2;
        s->min_x = a.x < b.x ? a.x : b.x;
        s->max_x = a.x > b.x ? a.x : b.x;
        s->min_y = a.y < b.y ? a.y : b.y;
        s->max_y = a.y > b.y ? a.y : b.y;
        return 1;
    }
    return 0;
}

void anno_stroke_end(AnnoDoc* ad) {
    (void)ad;
}

static int point_near_segment(int32_t px, int32_t py, int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t r) {
    int32_t abx = bx - ax;
    int32_t aby = by - ay;
    int32_t apx = px - ax;
    int32_t apy = py - ay;
    int32_t len2 = abx * abx + aby * aby;
    int32_t cx, cy, dx, dy;

    /* Quick AABB reject */
    int32_t lx = (ax < bx ? ax : bx) - r;
    int32_t rx = (ax > bx ? ax : bx) + r;
    int32_t ty = (ay < by ? ay : by) - r;
    int32_t by2 = (ay > by ? ay : by) + r;
    if (px < lx || px > rx || py < ty || py > by2) return 0;

    if (len2 == 0) {
        return (apx * apx + apy * apy <= r * r);
    }
    {
        /* Project onto segment using MulDiv to avoid 32-bit overflow & 64-bit div on IA-32 */
        int32_t dot = apx * abx + apy * aby;
        if (dot <= 0) {
            cx = ax; cy = ay;
        } else if (dot >= len2) {
            cx = bx; cy = by;
        } else {
            cx = ax + MulDiv(abx, dot, len2);
            cy = ay + MulDiv(aby, dot, len2);
        }
        dx = px - cx;
        dy = py - cy;
        return (dx * dx + dy * dy <= r * r);
    }
}

int anno_erase_stroke_at(AnnoDoc* ad, int32_t x10, int32_t y10, int32_t radius10) {
    uint32_t i = ad->stroke_count;
    while (i > 0) {
        const AnnoStroke* s;
        int32_t r;
        uint32_t p;
        int hit = 0;
        i--;
        s = &ad->strokes[i];
        r = radius10 + s->width_px * 5;
        if (x10 < s->min_x - r || x10 > s->max_x + r || y10 < s->min_y - r || y10 > s->max_y + r) {
            continue;
        }
        if (s->pt_count == 1) {
            int32_t dx = x10 - s->pts[0].x;
            int32_t dy = y10 - s->pts[0].y;
            if (dx * dx + dy * dy <= r * r) hit = 1;
        } else {
            for (p = 0; p + 1 < s->pt_count; p++) {
                if (point_near_segment(x10, y10, s->pts[p].x, s->pts[p].y,
                                       s->pts[p + 1].x, s->pts[p + 1].y, r)) {
                    hit = 1;
                    break;
                }
            }
        }
        if (hit) {
            xp_free(ad->strokes[i].pts);
            if (i + 1 < ad->stroke_count) {
                memmove(&ad->strokes[i], &ad->strokes[i + 1],
                        (ad->stroke_count - i - 1) * sizeof(AnnoStroke));
            }
            ad->stroke_count--;
            ad->dirty = 1;
            return 1;
        }
    }
    return 0;
}

int anno_undo_last(AnnoDoc* ad) {
    if (anno_can_undo(ad)) return anno_undo(ad);
    {
        uint32_t hl_seq = (ad->hl_count > 0) ? ad->highlights[ad->hl_count - 1].seq : 0;
        uint32_t st_seq = (ad->stroke_count > 0) ? ad->strokes[ad->stroke_count - 1].seq : 0;
        if (hl_seq == 0 && st_seq == 0) return 0;
        if (st_seq >= hl_seq) {
            ad->stroke_count--;
            xp_free(ad->strokes[ad->stroke_count].pts);
            ad->strokes[ad->stroke_count].pts = NULL;
        } else {
            ad->hl_count--;
        }
        ad->dirty = 1;
        return 1;
    }
}

/* =========================================================================
 * .mdnote File Serialization & Strict Document-Bound Import
 * ========================================================================= */
static void append_hex_color(XpBuf* out, COLORREF c) {
    static const char HEX[] = "0123456789ABCDEF";
    char tmp[8];
    BYTE r = GetRValue(c), g = GetGValue(c), b = GetBValue(c);
    tmp[0] = '#';
    tmp[1] = HEX[r >> 4]; tmp[2] = HEX[r & 15];
    tmp[3] = HEX[g >> 4]; tmp[4] = HEX[g & 15];
    tmp[5] = HEX[b >> 4]; tmp[6] = HEX[b & 15];
    tmp[7] = 0;
    xp_buf_append(out, tmp, 7);
}

static void append_int(XpBuf* out, int32_t v) {
    char num[20];
    if (v < 0) {
        xp_buf_append_ch(out, '-');
        xp_uint_to_str((unsigned int)(-v), num, sizeof(num));
    } else {
        xp_uint_to_str((unsigned int)v, num, sizeof(num));
    }
    xp_buf_append_str(out, num);
}

static int parse_hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int parse_hex_color(const char* s, COLORREF* out) {
    int h[6], i;
    if (!s || s[0] != '#') return 0;
    for (i = 0; i < 6; i++) {
        h[i] = parse_hex_nibble(s[1 + i]);
        if (h[i] < 0) return 0;
    }
    *out = RGB((h[0] << 4) | h[1], (h[2] << 4) | h[3], (h[4] << 4) | h[5]);
    return 1;
}

static int parse_int32(const char** ps, int32_t* out) {
    const char* p = *ps;
    int neg = 0;
    uint32_t v = 0;
    int any = 0;
    if (*p == '-') { neg = 1; p++; }
    while (*p >= '0' && *p <= '9') {
        v = v * 10u + (uint32_t)(*p - '0');
        p++;
        any = 1;
    }
    if (!any) return 0;
    *out = neg ? -(int32_t)v : (int32_t)v;
    *ps = p;
    return 1;
}

int anno_save_file(AnnoDoc* ad, const WCHAR* path) {
    XpBuf out;
    char* name_u8;
    size_t name_len = 0;
    uint32_t i, p;
    int ok;

    xp_buf_init(&out);
    xp_buf_append_str(&out, "# Shinkou MDReader Annotation File (.mdnote)\r\n");
    xp_buf_append_str(&out, "SHINKOU_MDNOTE_V1\r\n");
    xp_buf_append_str(&out, "doc_sha256=");
    xp_buf_append_str(&out, ad->doc_sha256);
    xp_buf_append_str(&out, "\r\n");
    xp_buf_append_str(&out, "doc_size=");
    append_int(&out, (int32_t)ad->doc_size);
    xp_buf_append_str(&out, "\r\n");

    xp_buf_append_str(&out, "doc_name=");
    name_u8 = xp_wide_to_utf8(ad->doc_name, xp_wcslen(ad->doc_name), &name_len);
    if (name_u8) {
        xp_buf_append(&out, name_u8, name_len);
        xp_free(name_u8);
    }
    xp_buf_append_str(&out, "\r\n");

    if (ad->has_custom_bg) {
        xp_buf_append_str(&out, "custom_bg=");
        append_hex_color(&out, ad->custom_bg);
        xp_buf_append_str(&out, "\r\n");
    }
    if (ad->has_custom_fg) {
        xp_buf_append_str(&out, "custom_fg=");
        append_hex_color(&out, ad->custom_fg);
        xp_buf_append_str(&out, "\r\n");
    }
    if (ad->has_bg_img && ad->bg_img_path[0]) {
        size_t bg_len = 0;
        char* bg_u8 = xp_wide_to_utf8(ad->bg_img_path, xp_wcslen(ad->bg_img_path), &bg_len);
        if (bg_u8) {
            xp_buf_append_str(&out, "bg_img=");
            xp_buf_append(&out, bg_u8, bg_len);
            xp_buf_append_str(&out, "\r\n");
            xp_free(bg_u8);
        }
        xp_buf_append_str(&out, "bg_fit=");
        append_int(&out, (int32_t)ad->bg_img_fit);
        xp_buf_append_str(&out, "\r\n");
        xp_buf_append_str(&out, "bg_opacity=");
        append_int(&out, (int32_t)ad->bg_img_opacity);
        xp_buf_append_str(&out, "\r\n");
        xp_buf_append_str(&out, "bg_auto=");
        append_int(&out, (int32_t)ad->bg_img_auto);
        xp_buf_append_str(&out, "\r\n");
    }

    for (i = 0; i < ad->hl_count; i++) {
        if (ad->highlights[i].flags == ANNO_STYLE_BG) {
            xp_buf_append_str(&out, "hl=");
            append_int(&out, (int32_t)ad->highlights[i].flat_start);
            xp_buf_append_ch(&out, ',');
            append_int(&out, (int32_t)ad->highlights[i].flat_end);
            xp_buf_append_ch(&out, ',');
            append_hex_color(&out, ad->highlights[i].color);
            xp_buf_append_str(&out, "\r\n");
        } else {
            xp_buf_append_str(&out, "ts=");
            append_int(&out, (int32_t)ad->highlights[i].flat_start);
            xp_buf_append_ch(&out, ',');
            append_int(&out, (int32_t)ad->highlights[i].flat_end);
            xp_buf_append_ch(&out, ',');
            append_int(&out, (int32_t)ad->highlights[i].flags);
            xp_buf_append_ch(&out, ',');
            append_hex_color(&out, ad->highlights[i].color);
            xp_buf_append_str(&out, "\r\n");
        }
    }

    for (i = 0; i < ad->stroke_count; i++) {
        const AnnoStroke* s = &ad->strokes[i];
        if (s->pt_count == 0) continue;
        xp_buf_append_str(&out, "stroke=");
        append_hex_color(&out, s->color);
        xp_buf_append_ch(&out, ',');
        append_int(&out, (int32_t)s->width_px);
        xp_buf_append_ch(&out, ',');
        append_int(&out, (int32_t)s->alpha);
        for (p = 0; p < s->pt_count; p++) {
            xp_buf_append_ch(&out, ';');
            append_int(&out, s->pts[p].x);
            xp_buf_append_ch(&out, ',');
            append_int(&out, s->pts[p].y);
        }
        xp_buf_append_str(&out, "\r\n");
    }

    ok = xp_write_file_atomic(path, out.data, out.len);
    xp_buf_free(&out);
    if (ok) {
        ad->dirty = 0;
        xp_wcscpy_s(ad->mdnote_path, MAX_PATH, path);
    }
    return ok;
}

AnnoImportResult anno_import_file(AnnoDoc* ad, const WCHAR* path,
                                  WCHAR* out_expected_name, size_t name_cap,
                                  char out_expected_hash[65]) {
    size_t len = 0;
    XpEncoding enc;
    char* raw = xp_read_file_as_utf8(path, &len, &enc);
    const char* p;
    const char* end;
    int has_magic = 0;
    char file_sha[65];
    int has_sha = 0;
    int32_t file_size = -1;
    WCHAR exp_name[MAX_PATH];
    AnnoDoc* tmp;

    if (out_expected_name && name_cap > 0) out_expected_name[0] = 0;
    if (out_expected_hash) out_expected_hash[0] = 0;
    if (!raw) return ANNO_IMPORT_ERR_OPEN;

    tmp = (AnnoDoc*)xp_calloc(1, sizeof(AnnoDoc));
    if (!tmp) { xp_free(raw); return ANNO_IMPORT_ERR_OPEN; }

    file_sha[0] = 0;
    exp_name[0] = 0;
    anno_init(tmp);

    p = raw;
    end = raw + len;
    while (p < end) {
        const char* ls = p;
        const char* le;
        size_t llen;
        while (p < end && *p != '\n' && *p != '\r') p++;
        le = p;
        while (p < end && (*p == '\n' || *p == '\r')) p++;
        while (ls < le && (*ls == ' ' || *ls == '\t')) ls++;
        while (le > ls && (le[-1] == ' ' || le[-1] == '\t')) le--;
        llen = (size_t)(le - ls);
        if (llen == 0 || ls[0] == '#') continue;

        if (llen == 17 && xp_strncmp(ls, "SHINKOU_MDNOTE_V1", 17) == 0) {
            has_magic = 1;
            continue;
        }
        if (llen == 11 + 64 && xp_strncmp(ls, "doc_sha256=", 11) == 0) {
            memcpy(file_sha, ls + 11, 64);
            file_sha[64] = 0;
            has_sha = 1;
            continue;
        }
        if (llen > 9 && xp_strncmp(ls, "doc_size=", 9) == 0) {
            const char* q = ls + 9;
            parse_int32(&q, &file_size);
            continue;
        }
        if (llen > 9 && xp_strncmp(ls, "doc_name=", 9) == 0) {
            size_t wl = 0;
            WCHAR* wn = xp_utf8_to_wide(ls + 9, llen - 9, &wl);
            if (wn) {
                xp_wcscpy_s(exp_name, MAX_PATH, wn);
                xp_free(wn);
            }
            continue;
        }
        if (llen >= 10 + 7 && xp_strncmp(ls, "custom_bg=", 10) == 0) {
            COLORREF c;
            if (parse_hex_color(ls + 10, &c)) {
                tmp->has_custom_bg = 1;
                tmp->custom_bg = c;
            }
            continue;
        }
        if (llen >= 10 + 7 && xp_strncmp(ls, "custom_fg=", 10) == 0) {
            COLORREF c;
            if (parse_hex_color(ls + 10, &c)) {
                tmp->has_custom_fg = 1;
                tmp->custom_fg = c;
            }
            continue;
        }
        if (llen > 7 && xp_strncmp(ls, "bg_img=", 7) == 0) {
            size_t wl = 0;
            WCHAR* wp = xp_utf8_to_wide(ls + 7, llen - 7, &wl);
            if (wp && wp[0]) {
                tmp->has_bg_img = 1;
                xp_wcscpy_s(tmp->bg_img_path, MAX_PATH, wp);
            }
            xp_free(wp);
            continue;
        }
        if (llen > 7 && xp_strncmp(ls, "bg_fit=", 7) == 0) {
            const char* q = ls + 7;
            int32_t v = 0;
            if (parse_int32(&q, &v) && v >= 0 && v <= 4) tmp->bg_img_fit = (AnnoBgFit)v;
            continue;
        }
        if (llen > 11 && xp_strncmp(ls, "bg_opacity=", 11) == 0) {
            const char* q = ls + 11;
            int32_t v = 35;
            if (parse_int32(&q, &v)) {
                if (v < 10) v = 10;
                if (v > 100) v = 100;
                tmp->bg_img_opacity = (int)v;
            }
            continue;
        }
        if (llen > 8 && xp_strncmp(ls, "bg_auto=", 8) == 0) {
            const char* q = ls + 8;
            int32_t v = 1;
            if (parse_int32(&q, &v)) tmp->bg_img_auto = v ? 1 : 0;
            continue;
        }
        if (llen > 3 && xp_strncmp(ls, "hl=", 3) == 0) {
            const char* q = ls + 3;
            int32_t a = 0, b = 0;
            COLORREF c = RGB(255, 243, 163);
            if (parse_int32(&q, &a) && q < le && *q == ',') {
                q++;
                if (parse_int32(&q, &b) && q < le && *q == ',') {
                    q++;
                    if (q + 7 <= le && parse_hex_color(q, &c) && a >= 0 && b > a) {
                        anno_add_text_style(tmp, (uint32_t)a, (uint32_t)b, c, ANNO_STYLE_BG);
                    }
                }
            }
            continue;
        }
        if (llen > 3 && xp_strncmp(ls, "ts=", 3) == 0) {
            const char* q = ls + 3;
            int32_t a = 0, b = 0, fl = 0;
            COLORREF c = RGB(201, 42, 42);
            if (parse_int32(&q, &a) && q < le && *q == ',') {
                q++;
                if (parse_int32(&q, &b) && q < le && *q == ',') {
                    q++;
                    if (parse_int32(&q, &fl) && q < le && *q == ',') {
                        q++;
                        if (q + 7 <= le && parse_hex_color(q, &c) && a >= 0 && b > a && fl > 0 && fl <= 31) {
                            anno_add_text_style(tmp, (uint32_t)a, (uint32_t)b, c, (uint8_t)fl);
                        }
                    }
                }
            }
            continue;
        }
        if (llen > 7 && xp_strncmp(ls, "stroke=", 7) == 0) {
            const char* q = ls + 7;
            COLORREF c = RGB(224, 49, 49);
            int32_t w = 3, al = 255;
            if (q + 7 <= le && parse_hex_color(q, &c)) {
                q += 7;
                if (q < le && *q == ',') {
                    q++;
                    if (parse_int32(&q, &w) && q < le && *q == ',') {
                        q++;
                        if (parse_int32(&q, &al)) {
                            int started = 0;
                            if (al < 1) al = 1;
                            if (al > 255) al = 255;
                            while (q < le && *q == ';') {
                                int32_t x10 = 0, y10 = 0;
                                q++;
                                if (parse_int32(&q, &x10) && q < le && *q == ',') {
                                    q++;
                                    if (parse_int32(&q, &y10)) {
                                        if (!started) {
                                            anno_stroke_begin(tmp, c, (int)w, (uint8_t)al, x10, y10);
                                            started = 1;
                                        } else {
                                            AnnoStroke* st = &tmp->strokes[tmp->stroke_count - 1];
                                            if (st->pt_count >= st->pt_cap) {
                                                uint32_t ncap = st->pt_cap ? st->pt_cap * 2 : 32;
                                                AnnoPoint* np = (AnnoPoint*)xp_realloc(st->pts, ncap * sizeof(AnnoPoint));
                                                if (np) { st->pts = np; st->pt_cap = ncap; }
                                            }
                                            if (st->pt_count < st->pt_cap) {
                                                st->pts[st->pt_count].x = x10;
                                                st->pts[st->pt_count].y = y10;
                                                st->pt_count++;
                                                if (x10 < st->min_x) st->min_x = x10;
                                                if (x10 > st->max_x) st->max_x = x10;
                                                if (y10 < st->min_y) st->min_y = y10;
                                                if (y10 > st->max_y) st->max_y = y10;
                                            }
                                        }
                                    }
                                } else {
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            continue;
        }
    }

    xp_free(raw);

    if (out_expected_name && name_cap > 0) xp_wcscpy_s(out_expected_name, name_cap, exp_name);
    if (out_expected_hash && has_sha) memcpy(out_expected_hash, file_sha, 65);

    if (!has_magic || !has_sha) {
        anno_free(tmp); xp_free(tmp);
        return ANNO_IMPORT_ERR_FORMAT;
    }

    /* STRICT document fingerprint verification: refuse import for any different Markdown file! */
    if (xp_stricmp(file_sha, ad->doc_sha256) != 0 ||
        (file_size >= 0 && (size_t)file_size != ad->doc_size)) {
        anno_free(tmp); xp_free(tmp);
        return ANNO_IMPORT_ERR_MISMATCH;
    }

    /* Commit imported annotations into active document (preserving Undo history!) */
    anno_push_undo(ad);
    xp_free(ad->highlights);
    free_strokes_only(ad);
    ad->highlights    = tmp->highlights;
    ad->hl_count      = tmp->hl_count;
    ad->hl_cap        = tmp->hl_cap;
    ad->strokes       = tmp->strokes;
    ad->stroke_count  = tmp->stroke_count;
    ad->stroke_cap    = tmp->stroke_cap;
    ad->has_custom_bg  = tmp->has_custom_bg;
    ad->custom_bg      = tmp->custom_bg;
    ad->has_custom_fg  = tmp->has_custom_fg;
    ad->custom_fg      = tmp->custom_fg;
    ad->has_bg_img     = tmp->has_bg_img;
    xp_wcscpy_s(ad->bg_img_path, MAX_PATH, tmp->bg_img_path);
    ad->bg_img_fit     = tmp->bg_img_fit;
    ad->bg_img_opacity = tmp->bg_img_opacity;
    ad->bg_img_auto    = tmp->bg_img_auto;
    ad->next_seq       = tmp->next_seq;
    ad->dirty         = 0;
    xp_free(tmp);
    xp_wcscpy_s(ad->mdnote_path, MAX_PATH, path);
    return ANNO_IMPORT_OK;
}
