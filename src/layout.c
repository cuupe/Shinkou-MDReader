#include "layout.h"
#include "math_render.h"
#include "diagram/diagram.h"

static int grow_arr(void** p, uint32_t* cap, uint32_t need, size_t sz) {
    uint32_t nc;
    void* np;
    if (need <= *cap) return 1;
    nc = *cap ? (*cap * 2) : 64;
    while (nc < need) nc *= 2;
    np = xp_realloc(*p, (size_t)nc * sz);
    if (!np) return 0;
    *p = np;
    *cap = nc;
    return 1;
}

void layout_init(DocLayout* lo) {
    memset(lo, 0, sizeof(*lo));
    xp_wbuf_init(&lo->flat_text);
}

void layout_free(DocLayout* lo) {
    xp_free(lo->blocks);
    xp_free(lo->lines);
    xp_free(lo->segs);
    xp_free(lo->cells);
    xp_wbuf_free(&lo->flat_text);
    memset(lo, 0, sizeof(*lo));
}

static void layout_clear(DocLayout* lo) {
    /* Reclaim oversized buffers when switching from a huge doc to a small one */
    if (lo->block_cap > 4096 && lo->block_count * 4 < lo->block_cap) {
        xp_free(lo->blocks); lo->blocks = NULL; lo->block_cap = 0;
    }
    if (lo->line_cap > 8192 && lo->line_count * 4 < lo->line_cap) {
        xp_free(lo->lines); lo->lines = NULL; lo->line_cap = 0;
    }
    if (lo->seg_cap > 16384 && lo->seg_count * 4 < lo->seg_cap) {
        xp_free(lo->segs); lo->segs = NULL; lo->seg_cap = 0;
    }
    if (lo->cell_cap > 4096 && lo->cell_count * 4 < lo->cell_cap) {
        xp_free(lo->cells); lo->cells = NULL; lo->cell_cap = 0;
    }
    if (lo->flat_text.cap > 262144 && lo->flat_text.len * 4 < lo->flat_text.cap) {
        xp_wbuf_free(&lo->flat_text);
        xp_wbuf_init(&lo->flat_text);
    }
    lo->block_count = 0;
    lo->line_count  = 0;
    lo->seg_count   = 0;
    lo->cell_count  = 0;
    lo->flat_text.len = 0;
    if (lo->flat_text.data) lo->flat_text.data[0] = 0;
    lo->total_height = 0;
}

/* Can line break cleanly BEFORE character c? (handles CJK & punctuation nicely) */
static int is_cjk_char(WCHAR c) {
    return (c >= 0x2E80 && c <= 0x9FFF) || (c >= 0xAC00 && c <= 0xD7AF) ||
           (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFF00 && c <= 0xFFEF);
}

static int is_break_after(WCHAR c) {
    return c == L' ' || c == L'\t' || c == L'-' || c == L'/' || c == L'\\' ||
           c == 0x3001 || c == 0x3002 || c == 0xFF0C || c == 0xFF1B || c == 0xFF1A ||
           c == 0xFF01 || c == 0xFF1F || c == 0x3009 || c == 0x300B || c == 0x300D ||
           c == 0x300F || c == 0xFF09 || c == 0x3011;
}

/* Fast user-mode line-fit using CachedFont ASCII/CJK width tables (zero GDI syscalls!).
 * Returns >= 0 fit count when handled purely in user-mode; returns -1 to fall back to GDI. */
static int measure_fit_fast(const CachedFont* cf, const WCHAR* s, int len, int max_w, int* out_w) {
    int i = 0, w = 0;
    if (!cf || !cf->has_widths) return -1;
    if (len <= 0) {
        if (out_w) *out_w = 0;
        return 0;
    }
    if (len > 512) len = 512;
    if (max_w < 1) max_w = 1;

    if (cf->is_fixed_ascii) {
        int fw = (int)cf->ascii_w[0];
        while (i < len) {
            WCHAR c = s[i];
            int cw;
            if (c >= 0x20 && c <= 0x7E) cw = fw;
            else if (cf->cjk_uniform && c >= 0x4E00 && c <= 0x9FFF) cw = (int)cf->cjk_w;
            else return -1;
            if (w + cw > max_w) break;
            w += cw;
            i++;
        }
    } else {
        while (i < len) {
            WCHAR c = s[i];
            int cw;
            if (c >= 0x20 && c <= 0x7E) cw = (int)cf->ascii_w[c - 0x20];
            else if (cf->cjk_uniform && c >= 0x4E00 && c <= 0x9FFF) cw = (int)cf->cjk_w;
            else return -1;
            if (w + cw > max_w) break;
            w += cw;
            i++;
        }
    }
    if (out_w) *out_w = w;
    return i;
}

/* Measure how many chars fit in max_w using XP-native GetTextExtentExPointW */
static int measure_fit(HDC hdc, const WCHAR* s, int len, int max_w, int* out_w) {
    SIZE sz;
    int fit = 0;
    if (len <= 0) {
        if (out_w) *out_w = 0;
        return 0;
    }
    /* Cap single GetTextExtentExPointW chunk at 512 chars for XP GDI safety & speed */
    if (len > 512) len = 512;
    sz.cx = 0; sz.cy = 0;
    if (!GetTextExtentExPointW(hdc, s, len, max_w > 0 ? max_w : 1, &fit, NULL, &sz)) {
        if (out_w) *out_w = 0;
        return 1;
    }
    if (fit < len) {
        GetTextExtentPoint32W(hdc, s, fit, &sz);
    }
    if (out_w) *out_w = sz.cx;
    return fit;
}

/* Find nice break position <= fit within s[0..len) */
static int choose_wrap_len(const WCHAR* s, int len, int fit, int at_line_start) {
    int k;
    if (fit >= len) return len;
    if (fit <= 0) return at_line_start ? 1 : 0;

    /* Walk back from fit to find a space, CJK boundary, or break punctuation */
    for (k = fit; k > 0; k--) {
        WCHAR prev = s[k - 1];
        WCHAR cur  = s[k];
        if (is_break_after(prev)) return k;
        if (is_cjk_char(prev) || is_cjk_char(cur)) {
            /* Avoid breaking right before closing punctuation */
            if (cur != 0x3001 && cur != 0x3002 && cur != 0xFF0C && cur != 0xFF1B &&
                cur != 0xFF1A && cur != 0xFF01 && cur != 0xFF1F && cur != 0xFF09 &&
                cur != 0x300B && cur != 0x300D && cur != 0x3011 && cur != L',' &&
                cur != L'.' && cur != L';' && cur != L':' && cur != L'!' && cur != L'?') {
                return k;
            }
        }
    }
    /* No nice break found */
    return at_line_start ? (fit > 0 ? fit : 1) : 0;
}

typedef struct WrapCtx {
    DocLayout*        lo;
    MdDoc*            doc;
    HDC               hdc;
    FontCache*        fc;
    const CachedFont* base_f;
    HFONT             cur_hfont;
    HGDIOBJ           saved_hfont;
    int               x_left;
    int               max_w;
    int               heading_level;
    int               align;         /* ALIGN_LEFT / CENTER / RIGHT */
    int               line_spacing;  /* extra px between lines */
    int               cur_y;
    int               cur_x;
    uint32_t          line_seg_start;
    int               line_max_ascent;
    int               line_max_descent;
    int               line_has_content;
    uint32_t          first_line_idx;
    uint32_t          emitted_lines;
} WrapCtx;

static void wc_select_font(WrapCtx* wc, HFONT hf) {
    if (wc->cur_hfont != hf) {
        HGDIOBJ prev = SelectObject(wc->hdc, hf);
        if (!wc->saved_hfont) wc->saved_hfont = prev;
        wc->cur_hfont = hf;
    }
}

static void wc_restore_font(WrapCtx* wc) {
    if (wc->saved_hfont) {
        SelectObject(wc->hdc, wc->saved_hfont);
        wc->saved_hfont = NULL;
        wc->cur_hfont = NULL;
    }
}

static void wrap_flush_line(WrapCtx* wc, int force_empty) {
    DocLayout* lo = wc->lo;
    uint32_t scnt = lo->seg_count - wc->line_seg_start;
    int lh, baseline;
    const CachedFont* base_f;

    if (!wc->line_has_content && !force_empty) return;

    base_f = wc->base_f ? wc->base_f : font_cache_for_run(wc->fc, wc->hdc, 0, wc->heading_level, 0);
    wc->base_f = base_f;
    if (wc->line_max_ascent < base_f->tm_ascent) wc->line_max_ascent = base_f->tm_ascent;
    if (wc->line_max_descent < (base_f->tm_height - base_f->tm_ascent))
        wc->line_max_descent = base_f->tm_height - base_f->tm_ascent;

    lh = wc->line_max_ascent + wc->line_max_descent + wc->line_spacing;
    baseline = wc->line_max_ascent + (wc->line_spacing / 2);

    /* Trim trailing whitespace width on last segment for CENTER / RIGHT alignment */
    if (scnt > 0 && wc->align != ALIGN_LEFT) {
        int line_w = (lo->segs[wc->line_seg_start + scnt - 1].x +
                      lo->segs[wc->line_seg_start + scnt - 1].w) - wc->x_left;
        int shift = 0;
        if (wc->align == ALIGN_CENTER && line_w < wc->max_w) shift = (wc->max_w - line_w) / 2;
        else if (wc->align == ALIGN_RIGHT && line_w < wc->max_w) shift = wc->max_w - line_w;
        if (shift > 0) {
            uint32_t i;
            for (i = 0; i < scnt; i++) {
                lo->segs[wc->line_seg_start + i].x += shift;
            }
        }
    }

    if (grow_arr((void**)&lo->lines, &lo->line_cap, lo->line_count + 1, sizeof(LayoutLine))) {
        LayoutLine* ln = &lo->lines[lo->line_count++];
        ln->y             = wc->cur_y;
        ln->height        = lh;
        ln->baseline      = baseline;
        ln->seg_start     = wc->line_seg_start;
        ln->seg_count     = scnt;
        ln->code_line_idx = -1;
        ln->code_line_num = 0;
        ln->flat_pos      = (scnt > 0) ? lo->segs[wc->line_seg_start].flat_pos : (uint32_t)lo->flat_text.len;
        ln->flat_len      = 0;
        if (scnt > 0) {
            LayoutSeg* last = &lo->segs[wc->line_seg_start + scnt - 1];
            ln->flat_len = (last->flat_pos + last->text_len) - ln->flat_pos;
        }
        wc->emitted_lines++;
    }

    wc->cur_y += lh;
    wc->cur_x = wc->x_left;
    wc->line_seg_start = lo->seg_count;
    wc->line_max_ascent = 0;
    wc->line_max_descent = 0;
    wc->line_has_content = 0;
}

static void wrap_runs(WrapCtx* wc, uint32_t run_start, uint32_t run_count) {
    DocLayout* lo = wc->lo;
    MdDoc* doc = wc->doc;
    uint32_t ri;
    int code_pad = font_scale_px(wc->fc, 4);

    for (ri = 0; ri < run_count; ri++) {
        const DocRun* r = &doc->runs[run_start + ri];

        if (r->style & RUN_HARD_BREAK) {
            wrap_flush_line(wc, 1);
            xp_wbuf_append_ch(&lo->flat_text, L'\n');
            continue;
        }

        if ((r->style & RUN_IMAGE) && r->img_idx >= 0) {
            DocImage* im;
            int iw, ih;
            md_doc_probe_image(doc, r->img_idx);
            im = &doc->images[r->img_idx];
            if (!im->load_failed && im->width > 0 && im->height > 0) {
                int log_w = im->width;
                int log_h = im->height;
                if (im->req_w > 0 && im->req_h > 0) {
                    log_w = im->req_w;
                    log_h = im->req_h;
                } else if (im->req_w > 0) {
                    log_h = MulDiv(im->height, im->req_w, im->width);
                    log_w = im->req_w;
                } else if (im->req_h > 0) {
                    log_w = MulDiv(im->width, im->req_h, im->height);
                    log_h = im->req_h;
                }
                iw = MulDiv(log_w, wc->fc->dpi * wc->fc->zoom_pct, 9600);
                ih = MulDiv(log_h, wc->fc->dpi * wc->fc->zoom_pct, 9600);
                if (iw > wc->max_w) {
                    ih = MulDiv(ih, wc->max_w, iw);
                    iw = wc->max_w;
                }
                if (ih < 16) ih = 16;
                if (iw < 16) iw = 16;
            } else {
                /* Missing / remote image placeholder badge */
                const CachedFont* cf = font_cache_for_run(wc->fc, wc->hdc, RUN_ITALIC, 0, 1);
                HGDIOBJ old = SelectObject(wc->hdc, cf->hfont);
                SIZE sz = {0, 0};
                const WCHAR* alt = doc->pool.data + im->alt_off;
                int alen = (int)im->alt_len;
                if (alen > 64) alen = 64;
                if (alen > 0) GetTextExtentPoint32W(wc->hdc, alt, alen, &sz);
                SelectObject(wc->hdc, old);
                iw = sz.cx + font_scale_px(wc->fc, 36);
                if (iw < font_scale_px(wc->fc, 110)) iw = font_scale_px(wc->fc, 110);
                if (iw > wc->max_w) iw = wc->max_w;
                ih = cf->tm_height + font_scale_px(wc->fc, 12);
            }

            if (wc->cur_x > wc->x_left && (wc->cur_x - wc->x_left) + iw > wc->max_w) {
                wrap_flush_line(wc, 0);
            }
            if (grow_arr((void**)&lo->segs, &lo->seg_cap, lo->seg_count + 1, sizeof(LayoutSeg))) {
                LayoutSeg* seg = &lo->segs[lo->seg_count++];
                seg->x        = wc->cur_x;
                seg->w        = iw;
                seg->h        = ih;
                seg->ascent   = ih;
                seg->text_off = im->alt_off;
                seg->text_len = im->alt_len;
                seg->style    = r->style;
                seg->link_idx = r->link_idx;
                seg->img_idx  = r->img_idx;
                seg->flat_pos = (uint32_t)lo->flat_text.len;
                if (im->alt_len > 0) xp_wbuf_append(&lo->flat_text, doc->pool.data + im->alt_off, im->alt_len);
                wc->cur_x += iw + font_scale_px(wc->fc, 4);
                if (ih > wc->line_max_ascent) wc->line_max_ascent = ih;
                wc->line_has_content = 1;
            }
            continue;
        }

        if (r->text_len == 0) continue;

        /* 2D Typeset LaTeX Math (both inline $...$ and display $$...$$) */
        if (r->style & RUN_MATH) {
            static const int H_SIZES[7] = { 16, 28, 22, 19, 17, 15, 14 };
            int is_disp = (r->style & RUN_MATH_DISPLAY) ? 1 : 0;
            int base_px = is_disp ? 19 : H_SIZES[(wc->heading_level >= 1 && wc->heading_level <= 6) ? wc->heading_level : 0];
            const WCHAR* txt = doc->pool.data + r->text_off;
            MathMetrics mm;
            int pad_x = font_scale_px(wc->fc, 3);

            math_measure(wc->hdc, wc->fc, txt, r->text_len, base_px, is_disp, &mm);
            /* Auto-scale down ultra-wide display formulas so they fit cleanly inside the container */
            while (is_disp && mm.width + pad_x * 2 > wc->max_w && base_px > 11) {
                base_px--;
                math_measure(wc->hdc, wc->fc, txt, r->text_len, base_px, is_disp, &mm);
            }

            if (wc->cur_x > wc->x_left && (wc->cur_x - wc->x_left) + mm.width + pad_x * 2 > wc->max_w) {
                wrap_flush_line(wc, 0);
            }
            if (grow_arr((void**)&lo->segs, &lo->seg_cap, lo->seg_count + 1, sizeof(LayoutSeg))) {
                LayoutSeg* seg = &lo->segs[lo->seg_count++];
                seg->x        = wc->cur_x;
                seg->w        = mm.width + pad_x * 2;
                seg->h        = mm.ascent + mm.descent;
                seg->ascent   = mm.ascent;
                seg->text_off = r->text_off;
                seg->text_len = r->text_len;
                seg->style    = r->style;
                seg->link_idx = r->link_idx;
                seg->img_idx  = base_px; /* store chosen math logical_px for exact draw parity */
                seg->flat_pos = (uint32_t)lo->flat_text.len;
                xp_wbuf_append(&lo->flat_text, txt, r->text_len);

                wc->cur_x += seg->w;
                if (mm.ascent > wc->line_max_ascent) wc->line_max_ascent = mm.ascent;
                if (mm.descent > wc->line_max_descent) wc->line_max_descent = mm.descent;
                wc->line_has_content = 1;
            }
            continue;
        }

        {
            const CachedFont* cf = font_cache_for_run(wc->fc, wc->hdc, r->style, wc->heading_level, 0);
            const WCHAR* txt = doc->pool.data + r->text_off;
            uint32_t pos = 0;
            int extra_pad = (r->style & (RUN_CODE | RUN_KBD)) ? code_pad * 2 : 0;

            while (pos < r->text_len) {
                /* Skip leading space at start of wrapped line */
                if (!wc->line_has_content && txt[pos] == L' ' && !(r->style & RUN_CODE)) {
                    pos++;
                    continue;
                }
                {
                    int rem_len = (int)(r->text_len - pos);
                    int avail_w = (wc->x_left + wc->max_w) - wc->cur_x - extra_pad;
                    int seg_w = 0, fit, take;
                    int used_fast = 0;

                    if (avail_w <= 8 && wc->line_has_content) {
                        wrap_flush_line(wc, 0);
                        continue;
                    }
                    if (avail_w < 8) avail_w = wc->max_w;

                    fit = measure_fit_fast(cf, txt + pos, rem_len, avail_w, &seg_w);
                    if (fit >= 0) {
                        used_fast = 1;
                    } else {
                        wc_select_font(wc, cf->hfont);
                        fit = measure_fit(wc->hdc, txt + pos, rem_len, avail_w, &seg_w);
                    }
                    take = choose_wrap_len(txt + pos, rem_len, fit, !wc->line_has_content);

                    if (take == 0) {
                        /* Didn't fit on current partial line -> wrap to fresh line and retry */
                        wrap_flush_line(wc, 0);
                        continue;
                    }

                    if (take != fit) {
                        int fw = used_fast ? cached_font_measure_fast(cf, txt + pos, take) : -1;
                        if (fw >= 0) {
                            seg_w = fw;
                        } else {
                            SIZE sz = {0, 0};
                            wc_select_font(wc, cf->hfont);
                            GetTextExtentPoint32W(wc->hdc, txt + pos, take, &sz);
                            seg_w = sz.cx;
                        }
                    }

                    if (grow_arr((void**)&lo->segs, &lo->seg_cap, lo->seg_count + 1, sizeof(LayoutSeg))) {
                        LayoutSeg* seg = &lo->segs[lo->seg_count++];
                        seg->x        = wc->cur_x;
                        seg->w        = seg_w + extra_pad;
                        seg->h        = cf->tm_height;
                        seg->ascent   = cf->tm_ascent;
                        seg->text_off = r->text_off + pos;
                        seg->text_len = (uint32_t)take;
                        seg->style    = r->style;
                        seg->link_idx = r->link_idx;
                        seg->img_idx  = -1;
                        seg->flat_pos = (uint32_t)lo->flat_text.len;
                        xp_wbuf_append(&lo->flat_text, txt + pos, (size_t)take);

                        wc->cur_x += seg->w;
                        if (cf->tm_ascent > wc->line_max_ascent) wc->line_max_ascent = cf->tm_ascent;
                        if ((cf->tm_height - cf->tm_ascent) > wc->line_max_descent)
                            wc->line_max_descent = cf->tm_height - cf->tm_ascent;
                        wc->line_has_content = 1;
                    }
                    pos += (uint32_t)take;

                    if (pos < r->text_len) {
                        wrap_flush_line(wc, 0);
                    }
                }
            }
        }
    }

    if (wc->line_has_content) {
        wrap_flush_line(wc, 0);
    }
    wc_restore_font(wc);
}

/* Measure natural single-line width of runs (for table column auto-sizing) */
static int measure_runs_natural_w(MdDoc* doc, HDC hdc, FontCache* fc, uint32_t run_start, uint32_t run_count) {
    int total = 0;
    uint32_t i;
    int code_pad = font_scale_px(fc, 8);
    for (i = 0; i < run_count; i++) {
        const DocRun* r = &doc->runs[run_start + i];
        if (r->style & RUN_HARD_BREAK) break;
        if (r->text_len == 0) continue;
        if (r->style & RUN_MATH) {
            MathMetrics mm;
            math_measure(hdc, fc, doc->pool.data + r->text_off, r->text_len, 16,
                         (r->style & RUN_MATH_DISPLAY) ? 1 : 0, &mm);
            total += mm.width + font_scale_px(fc, 6);
            continue;
        }
        {
            const CachedFont* cf = font_cache_for_run(fc, hdc, r->style, 0, 0);
            int len = (int)(r->text_len > 256 ? 256 : r->text_len);
            int fw = cached_font_measure_fast(cf, doc->pool.data + r->text_off, len);
            if (fw >= 0) {
                total += fw + ((r->style & (RUN_CODE | RUN_KBD)) ? code_pad : 0);
            } else {
                HGDIOBJ old = SelectObject(hdc, cf->hfont);
                SIZE sz = {0, 0};
                GetTextExtentPoint32W(hdc, doc->pool.data + r->text_off, len, &sz);
                SelectObject(hdc, old);
                total += sz.cx + ((r->style & (RUN_CODE | RUN_KBD)) ? code_pad : 0);
            }
        }
    }
    return total;
}

void layout_compute_metrics(const FontCache* fc, int viewport_w, int wide_mode,
                            int* out_content_x, int* out_content_w) {
    int pad_x, max_col_w, content_w, content_x;
    pad_x = font_scale_px(fc, 32);
    if (viewport_w < pad_x * 3) pad_x = font_scale_px(fc, 12);

    max_col_w = wide_mode ? (viewport_w - pad_x * 2) : font_scale_px(fc, 860);
    content_w = viewport_w - pad_x * 2;
    if (content_w > max_col_w) content_w = max_col_w;
    if (content_w < font_scale_px(fc, 160)) content_w = font_scale_px(fc, 160);
    content_x = (viewport_w - content_w) / 2;
    if (content_x < pad_x) content_x = pad_x;

    if (out_content_x) *out_content_x = content_x;
    if (out_content_w) *out_content_w = content_w;
}

void layout_shift_x(DocLayout* lo, int new_viewport_w, int new_content_x) {
    int dx;
    uint32_t i;
    if (!lo) return;
    dx = new_content_x - lo->content_x;
    lo->viewport_w = new_viewport_w;
    lo->content_x  = new_content_x;
    if (dx == 0) return;

    for (i = 0; i < lo->block_count; i++) {
        LayoutBlock* lb = &lo->blocks[i];
        lb->x_left  += dx;
        lb->x_right += dx;
        if (lb->copy_btn_rc.right > lb->copy_btn_rc.left) {
            lb->copy_btn_rc.left  += dx;
            lb->copy_btn_rc.right += dx;
        }
        if (lb->diag_draw_w > 0) {
            lb->diag_draw_x += dx;
        }
        if (lb->diag_btn_src_rc.right > lb->diag_btn_src_rc.left) {
            lb->diag_btn_src_rc.left  += dx;
            lb->diag_btn_src_rc.right += dx;
        }
        if (lb->diag_btn_zoom_rc.right > lb->diag_btn_zoom_rc.left) {
            lb->diag_btn_zoom_rc.left  += dx;
            lb->diag_btn_zoom_rc.right += dx;
        }
        if (lb->diag_btn_svg_rc.right > lb->diag_btn_svg_rc.left) {
            lb->diag_btn_svg_rc.left  += dx;
            lb->diag_btn_svg_rc.right += dx;
        }
    }
    for (i = 0; i < lo->cell_count; i++) {
        lo->cells[i].x += dx;
    }
    for (i = 0; i < lo->seg_count; i++) {
        lo->segs[i].x += dx;
    }
}

void layout_build(DocLayout* lo, MdDoc* doc, HDC hdc, FontCache* fc,
                  int viewport_w, int wide_mode) {
    LARGE_INTEGER t0;
    int content_w, content_x;
    int y;
    uint32_t bi;

    xp_perf_start(&t0);
    layout_clear(lo);
    lo->viewport_w = viewport_w;

    if (!doc) return;

    layout_compute_metrics(fc, viewport_w, wide_mode, &content_x, &content_w);

    lo->content_x = content_x;
    lo->content_w = content_w;

    /* Pre-reserve layout arrays & flat_text to eliminate realloc storms on large documents */
    if (doc->block_count > 0) {
        grow_arr((void**)&lo->blocks, &lo->block_cap, doc->block_count, sizeof(LayoutBlock));
        grow_arr((void**)&lo->lines,  &lo->line_cap,  doc->block_count * 2 + doc->code_line_count + 64, sizeof(LayoutLine));
        grow_arr((void**)&lo->segs,   &lo->seg_cap,   doc->run_count + doc->block_count + 64, sizeof(LayoutSeg));
        xp_wbuf_reserve(&lo->flat_text, (size_t)doc->char_count + (size_t)doc->block_count * 2 + 128);
    }

    y = font_scale_px(fc, 24);

    for (bi = 0; bi < doc->block_count; bi++) {
        const DocBlock* db = &doc->blocks[bi];
        LayoutBlock* lb;
        int indent_l = 0;
        int indent_r = 0;
        int blk_x, blk_w;

        if (!grow_arr((void**)&lo->blocks, &lo->block_cap, lo->block_count + 1, sizeof(LayoutBlock))) break;
        lb = &lo->blocks[lo->block_count++];
        memset(lb, 0, sizeof(*lb));
        lb->doc_block_idx = bi;

        /* Compute indentation from blockquote + list depth */
        if (db->quote_depth > 0) {
            indent_l += db->quote_depth * font_scale_px(fc, 20);
            indent_r += font_scale_px(fc, 12);
        }
        if (db->list_depth > 0) {
            indent_l += db->list_depth * font_scale_px(fc, 24);
        }
        if (db->is_footnote_def) {
            indent_l += font_scale_px(fc, 24);
        }

        blk_x = content_x + indent_l;
        blk_w = content_w - indent_l - indent_r;
        if (blk_w < font_scale_px(fc, 120)) blk_w = font_scale_px(fc, 120);

        lb->x_left  = blk_x;
        lb->x_right = blk_x + blk_w;

        /* Top margin depending on block type & previous block */
        if (bi > 0) {
            const DocBlock* prev = &doc->blocks[bi - 1];
            int same_quote = (db->quote_depth > 0 && prev->quote_depth == db->quote_depth &&
                              db->admon_type == prev->admon_type);
            if (db->type == BLK_HEADING) {
                y += font_scale_px(fc, (db->heading_level <= 2) ? 24 : 18);
            } else if (db->is_tight_list && prev->list_depth > 0 && db->list_depth > 0) {
                y += font_scale_px(fc, 4);
            } else if (same_quote && !db->admon_is_first) {
                y += font_scale_px(fc, 8);
            } else {
                y += font_scale_px(fc, 12);
            }
        }

        lb->y_top = y;

        /* Admonition title banner on first block of admonition */
        if (db->admon_type != ADMON_NONE && db->admon_is_first) {
            const CachedFont* af = font_cache_get(fc, hdc, 0, 14, 1, 0, 0, 0);
            lb->admon_hdr_h = af->tm_height + font_scale_px(fc, 12);
            y += lb->admon_hdr_h;
        } else if (db->quote_depth > 0 && (bi == 0 || doc->blocks[bi - 1].quote_depth < db->quote_depth)) {
            y += font_scale_px(fc, 6);
        }

        if (db->type == BLK_FRONTMATTER) {
            const CachedFont* kf = font_cache_get(fc, hdc, 0, 13, 1, 0, 0, 0);
            const CachedFont* vf = font_cache_get(fc, hdc, 0, 13, 0, 0, 0, 0);
            int pad = font_scale_px(fc, 12);
            int row_h = kf->tm_height + font_scale_px(fc, 6);
            int max_kw = font_scale_px(fc, 70);
            uint32_t fi;
            HGDIOBJ old = SelectObject(hdc, kf->hfont);
            for (fi = 0; fi < db->extra_len; fi++) {
                const DocFrontItem* item = &doc->fm_items[db->extra_off + fi];
                SIZE sz = {0, 0};
                GetTextExtentPoint32W(hdc, doc->pool.data + item->key_off, (int)item->key_len, &sz);
                if (sz.cx + font_scale_px(fc, 16) > max_kw) max_kw = sz.cx + font_scale_px(fc, 16);
            }
            SelectObject(hdc, old);
            if (max_kw > blk_w / 3) max_kw = blk_w / 3;
            lb->fm_key_w = max_kw;
            (void)vf;
            y += pad + (int)db->extra_len * row_h + pad;
            lb->y_bottom = y;
        } else if (db->type == BLK_HR || db->type == BLK_FOOTNOTE_SEP) {
            y += font_scale_px(fc, (db->type == BLK_FOOTNOTE_SEP) ? 28 : 16);
            lb->y_bottom = y;
        } else if (db->type == BLK_HEADING || db->type == BLK_PARAGRAPH || db->type == BLK_MATH_DISPLAY) {
            WrapCtx wc;
            int pad_v = (db->type == BLK_MATH_DISPLAY) ? font_scale_px(fc, 12) : 0;
            int pad_h = (db->type == BLK_MATH_DISPLAY) ? font_scale_px(fc, 16) : 0;
            memset(&wc, 0, sizeof(wc));
            wc.lo             = lo;
            wc.doc            = doc;
            wc.hdc            = hdc;
            wc.fc             = fc;
            wc.x_left         = blk_x + pad_h;
            wc.max_w          = blk_w - pad_h * 2;
            if (wc.max_w < 60) wc.max_w = 60;
            wc.heading_level  = (db->type == BLK_HEADING) ? db->heading_level : 0;
            wc.align          = (db->type == BLK_MATH_DISPLAY) ? ALIGN_CENTER : ALIGN_LEFT;
            wc.line_spacing   = font_scale_px(fc, (db->type == BLK_HEADING) ? 6 : 7);
            wc.cur_y          = y + pad_v;
            wc.cur_x          = wc.x_left;
            wc.line_seg_start = lo->seg_count;
            wc.first_line_idx = lo->line_count;

            wrap_runs(&wc, db->run_start, db->run_count);

            /* Guarantee empty list item / paragraph takes 1 line */
            if (wc.emitted_lines == 0) {
                wrap_flush_line(&wc, 1);
            }
            xp_wbuf_append_ch(&lo->flat_text, L'\n');

            lb->line_start = wc.first_line_idx;
            lb->line_count = wc.emitted_lines;
            y = wc.cur_y + pad_v;

            if (db->type == BLK_HEADING && db->heading_level <= 2) {
                y += font_scale_px(fc, 8);
            }
            if (db->quote_depth > 0 && (bi + 1 >= doc->block_count ||
                doc->blocks[bi + 1].quote_depth < db->quote_depth ||
                doc->blocks[bi + 1].admon_type != db->admon_type)) {
                y += font_scale_px(fc, 8);
            }
            lb->y_bottom = y;
        } else if (db->type == BLK_CODE) {
            const CachedFont* cf = font_cache_get(fc, hdc, 1, 13, 0, 0, 0, 0);
            const CachedFont* hf = font_cache_get(fc, hdc, 0, 12, 1, 0, 0, 0);
            int hdr_h    = hf->tm_height + font_scale_px(fc, 12);
            int pad_v    = font_scale_px(fc, 10);
            int line_h   = cf->tm_height + font_scale_px(fc, 4);
            int digits   = 2;
            uint32_t tmpn = db->aux_count;
            int gutter_w, btn_w, btn_h;
            uint32_t ln;

            while (tmpn >= 100) { digits++; tmpn /= 10; }
            gutter_w = (digits + 1) * cf->tm_ave_char_w + font_scale_px(fc, 14);
            btn_w    = font_scale_px(fc, 56);
            btn_h    = hdr_h - font_scale_px(fc, 8);

            lb->code_header_h = hdr_h;
            lb->code_gutter_w = gutter_w;
            lb->copy_btn_rc.left   = lb->x_right - btn_w - font_scale_px(fc, 8);
            lb->copy_btn_rc.right  = lb->x_right - font_scale_px(fc, 8);
            lb->copy_btn_rc.top    = y + font_scale_px(fc, 4);
            lb->copy_btn_rc.bottom = lb->copy_btn_rc.top + btn_h;

            y += hdr_h + pad_v;
            lb->line_start = lo->line_count;
            lb->line_count = 0;

            for (ln = 0; ln < db->aux_count; ln++) {
                const DocCodeLine* cl = &doc->code_lines[db->aux_start + ln];
                if (grow_arr((void**)&lo->lines, &lo->line_cap, lo->line_count + 1, sizeof(LayoutLine))) {
                    LayoutLine* ll = &lo->lines[lo->line_count++];
                    ll->y             = y;
                    ll->height        = line_h;
                    ll->baseline      = cf->tm_ascent + font_scale_px(fc, 2);
                    ll->seg_start     = 0;
                    ll->seg_count     = 0;
                    ll->code_line_idx = (int32_t)(db->aux_start + ln);
                    ll->code_line_num = (int32_t)(ln + 1);
                    ll->flat_pos      = (uint32_t)lo->flat_text.len;
                    ll->flat_len      = cl->text_len;
                    if (cl->text_len > 0) {
                        xp_wbuf_append(&lo->flat_text, doc->pool.data + cl->text_off, cl->text_len);
                    }
                    xp_wbuf_append_ch(&lo->flat_text, L'\n');
                    lb->line_count++;
                }
                y += line_h;
            }
            y += pad_v;
            lb->y_bottom = y;
        } else if (db->type == BLK_DIAGRAM) {
            const CachedFont* cf = font_cache_get(fc, hdc, 1, 13, 0, 0, 0, 0);
            const CachedFont* hf = font_cache_get(fc, hdc, 0, 12, 1, 0, 0, 0);
            const WCHAR* lang_s = (db->extra_len > 0) ? (doc->pool.data + db->extra_off) : L"mermaid";
            const WCHAR* src_s  = (db->diag_src_len > 0) ? (doc->pool.data + db->diag_src_off) : L"";
            const DiagScene* sc = diagram_cache_get_metrics(lang_s, db->extra_len, src_s, db->diag_src_len,
                                                            hdc, fc);
            int hdr_h  = hf->tm_height + font_scale_px(fc, 12);
            int pad_v  = font_scale_px(fc, 12);
            int btn_h  = hdr_h - font_scale_px(fc, 8);
            int btn_gap = font_scale_px(fc, 6);
            int btn_y  = y + font_scale_px(fc, 4);
            int rx     = lb->x_right - font_scale_px(fc, 8);
            int w_copy = font_scale_px(fc, 52);
            int w_src  = font_scale_px(fc, 52);
            int w_zoom = font_scale_px(fc, 52);
            int w_svg  = font_scale_px(fc, 44);
            int show_code = 0;

            lb->code_header_h = hdr_h;

            /* Lay out right-aligned diagram toolbar buttons: [Zoom] [SVG] [Source] [Copy] */
            lb->copy_btn_rc.right  = rx;
            lb->copy_btn_rc.left   = rx - w_copy;
            lb->copy_btn_rc.top    = btn_y;
            lb->copy_btn_rc.bottom = btn_y + btn_h;
            rx = lb->copy_btn_rc.left - btn_gap;

            lb->diag_btn_src_rc.right  = rx;
            lb->diag_btn_src_rc.left   = rx - w_src;
            lb->diag_btn_src_rc.top    = btn_y;
            lb->diag_btn_src_rc.bottom = btn_y + btn_h;
            rx = lb->diag_btn_src_rc.left - btn_gap;

            if (sc && !sc->has_error && !sc->unsupported) {
                lb->diag_btn_svg_rc.right  = rx;
                lb->diag_btn_svg_rc.left   = rx - w_svg;
                lb->diag_btn_svg_rc.top    = btn_y;
                lb->diag_btn_svg_rc.bottom = btn_y + btn_h;
                rx = lb->diag_btn_svg_rc.left - btn_gap;

                lb->diag_btn_zoom_rc.right  = rx;
                lb->diag_btn_zoom_rc.left   = rx - w_zoom;
                lb->diag_btn_zoom_rc.top    = btn_y;
                lb->diag_btn_zoom_rc.bottom = btn_y + btn_h;
            }

            y += hdr_h;

            if (!sc || sc->unsupported) {
                lb->diag_mode = 3;
                lb->diag_banner_h = hf->tm_height + font_scale_px(fc, 12);
                y += lb->diag_banner_h;
                show_code = 1;
            } else if (sc->has_error) {
                lb->diag_mode = 2;
                lb->diag_error_line = sc->error_line;
                lb->diag_banner_h = hf->tm_height * 2 + font_scale_px(fc, 16);
                y += lb->diag_banner_h;
                show_code = 1;
            } else if (db->diag_show_source) {
                lb->diag_mode = 1;
                show_code = 1;
            } else {
                int avail_w = blk_w - font_scale_px(fc, 24);
                int nat_w   = font_scale_px(fc, sc->width);
                int nat_h   = font_scale_px(fc, sc->height);
                int draw_w  = nat_w;
                int draw_h  = nat_h;
                if (avail_w < 80) avail_w = 80;
                if (draw_w > avail_w && draw_w > 0) {
                    draw_h = MulDiv(draw_h, avail_w, draw_w);
                    draw_w = avail_w;
                }
                if (draw_w < 40) draw_w = 40;
                if (draw_h < 40) draw_h = 40;

                lb->diag_mode   = 0;
                lb->diag_draw_w = draw_w;
                lb->diag_draw_h = draw_h;
                lb->diag_draw_x = blk_x + (blk_w - draw_w) / 2;
                lb->diag_draw_y = y + pad_v;
                lb->line_start  = lo->line_count;
                lb->line_count  = 0;
                y += pad_v + draw_h + pad_v;
            }

            if (show_code) {
                int digits = 2;
                uint32_t tmpn = db->aux_count;
                int line_h = cf->tm_height + font_scale_px(fc, 4);
                uint32_t ln;
                while (tmpn >= 100) { digits++; tmpn /= 10; }
                lb->code_gutter_w = (digits + 1) * cf->tm_ave_char_w + font_scale_px(fc, 14);
                y += pad_v;
                lb->line_start = lo->line_count;
                lb->line_count = 0;
                for (ln = 0; ln < db->aux_count; ln++) {
                    const DocCodeLine* cl = &doc->code_lines[db->aux_start + ln];
                    if (grow_arr((void**)&lo->lines, &lo->line_cap, lo->line_count + 1, sizeof(LayoutLine))) {
                        LayoutLine* ll = &lo->lines[lo->line_count++];
                        ll->y             = y;
                        ll->height        = line_h;
                        ll->baseline      = cf->tm_ascent + font_scale_px(fc, 2);
                        ll->seg_start     = 0;
                        ll->seg_count     = 0;
                        ll->code_line_idx = (int32_t)(db->aux_start + ln);
                        ll->code_line_num = (int32_t)(ln + 1);
                        ll->flat_pos      = (uint32_t)lo->flat_text.len;
                        ll->flat_len      = cl->text_len;
                        if (cl->text_len > 0) {
                            xp_wbuf_append(&lo->flat_text, doc->pool.data + cl->text_off, cl->text_len);
                        }
                        xp_wbuf_append_ch(&lo->flat_text, L'\n');
                        lb->line_count++;
                    }
                    y += line_h;
                }
                y += pad_v;
            }
            lb->y_bottom = y;
        } else if (db->type == BLK_TABLE) {
            uint32_t cols = db->extra_len;
            uint32_t rows = db->aux_count;
            int col_w[64];
            int nat_w[64];
            uint32_t c, r;
            int cell_pad_x = font_scale_px(fc, 10);
            int cell_pad_y = font_scale_px(fc, 7);
            int min_col_w  = font_scale_px(fc, 48);

            if (cols > 64) cols = 64;
            if (cols == 0 || rows == 0) {
                lb->y_bottom = y;
                continue;
            }

            for (c = 0; c < cols; c++) nat_w[c] = min_col_w;
            for (r = 0; r < rows; r++) {
                const DocTableRow* tr = &doc->table_rows[db->aux_start + r];
                for (c = 0; c < tr->cell_count && c < cols; c++) {
                    const DocTableCell* td = &doc->table_cells[tr->cell_start + c];
                    int nw = measure_runs_natural_w(doc, hdc, fc, td->run_start, td->run_count) + cell_pad_x * 2 + font_scale_px(fc, 4);
                    if (nw > nat_w[c]) nat_w[c] = nw;
                }
            }

            /* Distribute available table width proportionally */
            {
                int sum_nat = 0;
                for (c = 0; c < cols; c++) sum_nat += nat_w[c];
                if (sum_nat <= blk_w) {
                    /* Expand gently if table is near full width, or keep compact & crisp */
                    int target = (sum_nat > blk_w * 2 / 3) ? blk_w : sum_nat;
                    int used = 0;
                    for (c = 0; c < cols; c++) {
                        col_w[c] = (c + 1 == cols) ? (target - used) : MulDiv(nat_w[c], target, sum_nat);
                        used += col_w[c];
                    }
                    lb->x_right = blk_x + target;
                } else {
                    int used = 0;
                    for (c = 0; c < cols; c++) {
                        int w = MulDiv(nat_w[c], blk_w, sum_nat);
                        if (w < min_col_w) w = min_col_w;
                        col_w[c] = w;
                        used += w;
                    }
                    /* Normalize exact fit into blk_w */
                    if (used > 0) {
                        int acc = 0;
                        for (c = 0; c < cols; c++) {
                            col_w[c] = (c + 1 == cols) ? (blk_w - acc) : MulDiv(col_w[c], blk_w, used);
                            if (col_w[c] < 24) col_w[c] = 24;
                            acc += col_w[c];
                        }
                    }
                    lb->x_right = blk_x + blk_w;
                }
            }

            lb->cell_start = lo->cell_count;
            lb->cell_count = 0;
            lb->row_count  = rows;
            lb->col_count  = cols;

            for (r = 0; r < rows; r++) {
                const DocTableRow* tr = &doc->table_rows[db->aux_start + r];
                uint32_t row_cell_start = lo->cell_count;
                int row_h = font_scale_px(fc, 28);
                int cx = blk_x;

                for (c = 0; c < cols; c++) {
                    WrapCtx wc;
                    int cw = col_w[c];
                    uint32_t rs = 0, rc_cnt = 0;
                    uint8_t align = doc->table_aligns[db->extra_off + c];
                    uint8_t is_hdr = tr->is_header;

                    if (c < tr->cell_count) {
                        const DocTableCell* td = &doc->table_cells[tr->cell_start + c];
                        rs     = td->run_start;
                        rc_cnt = td->run_count;
                        align  = td->align;
                        is_hdr = td->is_header;
                    }

                    memset(&wc, 0, sizeof(wc));
                    wc.lo             = lo;
                    wc.doc            = doc;
                    wc.hdc            = hdc;
                    wc.fc             = fc;
                    wc.x_left         = cx + cell_pad_x;
                    wc.max_w          = cw - cell_pad_x * 2;
                    if (wc.max_w < 16) wc.max_w = 16;
                    wc.heading_level  = 0;
                    wc.align          = align;
                    wc.line_spacing   = font_scale_px(fc, 4);
                    wc.cur_y          = y + cell_pad_y;
                    wc.cur_x          = wc.x_left;
                    wc.line_seg_start = lo->seg_count;
                    wc.first_line_idx = lo->line_count;

                    wrap_runs(&wc, rs, rc_cnt);
                    if (wc.emitted_lines == 0) wrap_flush_line(&wc, 1);

                    if (c + 1 < cols) xp_wbuf_append_ch(&lo->flat_text, L'\t');
                    else xp_wbuf_append_ch(&lo->flat_text, L'\n');

                    if (grow_arr((void**)&lo->cells, &lo->cell_cap, lo->cell_count + 1, sizeof(LayoutCellBox))) {
                        LayoutCellBox* cb = &lo->cells[lo->cell_count++];
                        int ch = (wc.cur_y - y) + cell_pad_y;
                        cb->x          = cx;
                        cb->y          = y;
                        cb->w          = cw;
                        cb->h          = ch;
                        cb->line_start = wc.first_line_idx;
                        cb->line_count = wc.emitted_lines;
                        cb->align      = align;
                        cb->is_header  = is_hdr;
                        if (ch > row_h) row_h = ch;
                        lb->cell_count++;
                    }
                    cx += cw;
                }
                /* Normalize all cells in this row to uniform row_h */
                for (c = 0; c < cols && row_cell_start + c < lo->cell_count; c++) {
                    lo->cells[row_cell_start + c].h = row_h;
                }
                y += row_h;
            }
            lb->y_bottom = y;
        }
    }

    lo->total_height = y + font_scale_px(fc, 64);
    lo->layout_us = xp_perf_elapsed_us(&t0);
}

uint32_t layout_first_visible_block(const DocLayout* lo, int scroll_y) {
    uint32_t lo_i = 0, hi_i = lo->block_count;
    while (lo_i < hi_i) {
        uint32_t mid = lo_i + (hi_i - lo_i) / 2;
        if (lo->blocks[mid].y_bottom < scroll_y) lo_i = mid + 1;
        else hi_i = mid;
    }
    return lo_i;
}

int layout_get_block_y(const DocLayout* lo, uint32_t doc_block_idx) {
    uint32_t i;
    if (!lo) return 0;
    if (doc_block_idx < lo->block_count && lo->blocks[doc_block_idx].doc_block_idx == doc_block_idx) {
        return lo->blocks[doc_block_idx].y_top;
    }
    for (i = 0; i < lo->block_count; i++) {
        if (lo->blocks[i].doc_block_idx == doc_block_idx) return lo->blocks[i].y_top;
    }
    return 0;
}

int layout_active_toc_index(const DocLayout* lo, const MdDoc* doc, int scroll_y) {
    uint32_t lo_i = 0, hi_i;
    int probe = scroll_y + 40;
    if (!lo || !doc || doc->toc_count == 0) return -1;
    /* Binary search O(log H) over monotonically increasing heading Y positions */
    hi_i = doc->toc_count;
    while (lo_i < hi_i) {
        uint32_t mid = lo_i + (hi_i - lo_i) / 2;
        if (layout_get_block_y(lo, doc->toc[mid].block_idx) <= probe) lo_i = mid + 1;
        else hi_i = mid;
    }
    return (lo_i > 0) ? (int)(lo_i - 1) : -1;
}

/* Measure character index within text[0..len) closest to local offset dx */
static uint32_t hit_char_offset(HDC hdc, const WCHAR* text, uint32_t len, int dx) {
    int fit = 0;
    SIZE sz = {0, 0};
    if (dx <= 0 || len == 0) return 0;
    if (len > 1024) len = 1024;
    GetTextExtentExPointW(hdc, text, (int)len, dx, &fit, NULL, &sz);
    if (fit < (int)len) {
        SIZE s1 = {0, 0}, s2 = {0, 0};
        GetTextExtentPoint32W(hdc, text, fit, &s1);
        GetTextExtentPoint32W(hdc, text, fit + 1, &s2);
        if (dx - s1.cx > s2.cx - dx) fit++;
    }
    return (uint32_t)fit;
}

static uint32_t find_first_line_at_y(const DocLayout* lo, uint32_t line_start, uint32_t line_count, int doc_y) {
    uint32_t lo_i = 0, hi_i = line_count;
    if (line_count <= 16) return 0;
    while (lo_i < hi_i) {
        uint32_t mid = lo_i + (hi_i - lo_i) / 2;
        const LayoutLine* ln = &lo->lines[line_start + mid];
        if (ln->y + ln->height < doc_y) lo_i = mid + 1;
        else hi_i = mid;
    }
    return lo_i;
}

static uint32_t find_first_cell_at_y(const DocLayout* lo, uint32_t cell_start, uint32_t cell_count, int doc_y) {
    uint32_t lo_i = 0, hi_i = cell_count;
    if (cell_count <= 16) return 0;
    while (lo_i < hi_i) {
        uint32_t mid = lo_i + (hi_i - lo_i) / 2;
        const LayoutCellBox* cb = &lo->cells[cell_start + mid];
        if (cb->y + cb->h < doc_y) lo_i = mid + 1;
        else hi_i = mid;
    }
    return lo_i;
}

static int hit_test_lines(const DocLayout* lo, const MdDoc* doc, HDC hdc, FontCache* fc,
                          uint32_t line_start, uint32_t line_count, int heading_level,
                          int doc_x, int doc_y, HitResult* out) {
    uint32_t i = find_first_line_at_y(lo, line_start, line_count, doc_y);
    for (; i < line_count; i++) {
        const LayoutLine* ln = &lo->lines[line_start + i];
        if (ln->y > doc_y) break;
        if (doc_y >= ln->y && doc_y <= ln->y + ln->height) {
            uint32_t si;
            if (ln->seg_count == 0) {
                out->valid = 1;
                out->flat_pos = ln->flat_pos;
                return 1;
            }
            for (si = 0; si < ln->seg_count; si++) {
                const LayoutSeg* seg = &lo->segs[ln->seg_start + si];
                if (doc_x >= seg->x && doc_x <= seg->x + seg->w) {
                    const CachedFont* cf = font_cache_for_run(fc, hdc, seg->style, heading_level, 0);
                    HGDIOBJ old = SelectObject(hdc, cf->hfont);
                    int pad = (seg->style & (RUN_CODE | RUN_KBD)) ? font_scale_px(fc, 4) : 0;
                    uint32_t off = (seg->style & RUN_IMAGE) ? 0 :
                        ((seg->style & RUN_MATH) ? ((doc_x > seg->x + seg->w / 2) ? seg->text_len : 0) :
                        hit_char_offset(hdc, doc->pool.data + seg->text_off, seg->text_len, doc_x - seg->x - pad));
                    SelectObject(hdc, old);
                    out->valid    = 1;
                    out->flat_pos = seg->flat_pos + off;
                    out->link_idx = (seg->style & RUN_LINK) ? seg->link_idx : -1;
                    out->img_idx  = (seg->style & RUN_IMAGE) ? seg->img_idx : -1;
                    return 1;
                }
            }
            /* Clicked to left or right of line segments */
            {
                const LayoutSeg* first = &lo->segs[ln->seg_start];
                const LayoutSeg* last  = &lo->segs[ln->seg_start + ln->seg_count - 1];
                out->valid = 1;
                out->flat_pos = (doc_x < first->x) ? first->flat_pos : (last->flat_pos + last->text_len);
                return 1;
            }
        }
    }
    return 0;
}

static int pt_in_rc(const RECT* r, int x, int y) {
    return (r->right > r->left && r->bottom > r->top &&
            x >= r->left && x <= r->right && y >= r->top && y <= r->bottom);
}

void layout_hit_test(const DocLayout* lo, const MdDoc* doc, HDC hdc, FontCache* fc,
                     int doc_x, int doc_y, HitResult* out) {
    uint32_t bi;
    out->valid = 0;
    out->flat_pos = 0;
    out->link_idx = -1;
    out->copy_block_idx = -1;
    out->img_idx = -1;
    out->diag_block_idx = -1;
    out->diag_btn = DIAG_BTN_NONE;
    out->layout_blk_idx = -1;

    if (!lo || !doc || lo->block_count == 0) return;

    bi = layout_first_visible_block(lo, doc_y);
    if (bi >= lo->block_count) {
        out->valid = 1;
        out->flat_pos = (uint32_t)lo->flat_text.len;
        return;
    }

    {
        const LayoutBlock* lb = &lo->blocks[bi];
        const DocBlock* db = &doc->blocks[lb->doc_block_idx];
        out->layout_blk_idx = (int32_t)bi;

        if (db->type == BLK_CODE || db->type == BLK_DIAGRAM) {
            if (db->type == BLK_DIAGRAM) {
                out->diag_block_idx = (int32_t)lb->doc_block_idx;
                if (pt_in_rc(&lb->copy_btn_rc, doc_x, doc_y)) {
                    out->copy_block_idx = (int32_t)lb->doc_block_idx;
                    out->diag_btn = DIAG_BTN_COPY;
                    out->valid = 1;
                    return;
                }
                if (pt_in_rc(&lb->diag_btn_src_rc, doc_x, doc_y)) {
                    out->diag_btn = DIAG_BTN_SOURCE;
                    out->valid = 1;
                    return;
                }
                if (pt_in_rc(&lb->diag_btn_zoom_rc, doc_x, doc_y)) {
                    out->diag_btn = DIAG_BTN_ZOOM;
                    out->valid = 1;
                    return;
                }
                if (pt_in_rc(&lb->diag_btn_svg_rc, doc_x, doc_y)) {
                    out->diag_btn = DIAG_BTN_SVG;
                    out->valid = 1;
                    return;
                }
            } else if (pt_in_rc(&lb->copy_btn_rc, doc_x, doc_y)) {
                out->copy_block_idx = (int32_t)lb->doc_block_idx;
                out->valid = 1;
                return;
            }
            if (lb->line_count > 0) {
                const CachedFont* cf = font_cache_get(fc, hdc, 1, 13, 0, 0, 0, 0);
                HGDIOBJ old = SelectObject(hdc, cf->hfont);
                int code_x = lb->x_left + lb->code_gutter_w + font_scale_px(fc, 10);
                uint32_t i = find_first_line_at_y(lo, lb->line_start, lb->line_count, doc_y);
                for (; i < lb->line_count; i++) {
                    const LayoutLine* ln = &lo->lines[lb->line_start + i];
                    if (ln->y > doc_y) break;
                    if (doc_y >= ln->y && doc_y <= ln->y + ln->height && ln->code_line_idx >= 0) {
                        const DocCodeLine* cl = &doc->code_lines[ln->code_line_idx];
                        uint32_t off = hit_char_offset(hdc, doc->pool.data + cl->text_off, cl->text_len, doc_x - code_x);
                        out->valid = 1;
                        out->flat_pos = ln->flat_pos + off;
                        SelectObject(hdc, old);
                        return;
                    }
                }
                SelectObject(hdc, old);
            }
        } else if (db->type == BLK_TABLE) {
            uint32_t ci = find_first_cell_at_y(lo, lb->cell_start, lb->cell_count, doc_y);
            for (; ci < lb->cell_count; ci++) {
                const LayoutCellBox* cb = &lo->cells[lb->cell_start + ci];
                if (cb->y > doc_y) break;
                if (doc_x >= cb->x && doc_x <= cb->x + cb->w &&
                    doc_y >= cb->y && doc_y <= cb->y + cb->h) {
                    if (hit_test_lines(lo, doc, hdc, fc, cb->line_start, cb->line_count, 0, doc_x, doc_y, out)) {
                        return;
                    }
                }
            }
        } else if (lb->line_count > 0) {
            int hlevel = (db->type == BLK_HEADING) ? db->heading_level : 0;
            if (hit_test_lines(lo, doc, hdc, fc, lb->line_start, lb->line_count, hlevel, doc_x, doc_y, out)) {
                return;
            }
            /* Between top/bottom padding of block -> snap to nearest line */
            {
                const LayoutLine* target = (doc_y < lo->lines[lb->line_start].y)
                    ? &lo->lines[lb->line_start]
                    : &lo->lines[lb->line_start + lb->line_count - 1];
                out->valid = 1;
                out->flat_pos = (doc_y < target->y) ? target->flat_pos : (target->flat_pos + target->flat_len);
                return;
            }
        }

        /* Fallback to first/last flat_pos near this block */
        if (lb->line_count > 0) {
            out->valid = 1;
            out->flat_pos = lo->lines[lb->line_start].flat_pos;
        } else if (bi + 1 < lo->block_count && lo->blocks[bi + 1].line_count > 0) {
            out->valid = 1;
            out->flat_pos = lo->lines[lo->blocks[bi + 1].line_start].flat_pos;
        } else {
            out->valid = 1;
            out->flat_pos = (uint32_t)lo->flat_text.len;
        }
    }
}

static int hover_test_lines(const DocLayout* lo, uint32_t line_start, uint32_t line_count,
                            int doc_x, int doc_y, int32_t* out_link_idx) {
    uint32_t i = find_first_line_at_y(lo, line_start, line_count, doc_y);
    for (; i < line_count; i++) {
        const LayoutLine* ln = &lo->lines[line_start + i];
        if (ln->y > doc_y) break;
        if (doc_y >= ln->y && doc_y <= ln->y + ln->height) {
            uint32_t si;
            for (si = 0; si < ln->seg_count; si++) {
                const LayoutSeg* seg = &lo->segs[ln->seg_start + si];
                if (doc_x >= seg->x && doc_x <= seg->x + seg->w) {
                    if ((seg->style & RUN_LINK) && seg->link_idx >= 0) {
                        *out_link_idx = seg->link_idx;
                    }
                    return 1;
                }
            }
            return 1;
        }
    }
    return 0;
}

void layout_hover_test_ex(const DocLayout* lo, const MdDoc* doc,
                          int doc_x, int doc_y,
                          int32_t* out_link_idx, int32_t* out_copy_blk,
                          int32_t* out_diag_blk, int* out_diag_btn) {
    uint32_t bi;
    if (out_link_idx) *out_link_idx = -1;
    if (out_copy_blk) *out_copy_blk = -1;
    if (out_diag_blk) *out_diag_blk = -1;
    if (out_diag_btn) *out_diag_btn = DIAG_BTN_NONE;
    if (!lo || !doc || lo->block_count == 0) return;

    bi = layout_first_visible_block(lo, doc_y);
    if (bi >= lo->block_count) return;

    {
        const LayoutBlock* lb = &lo->blocks[bi];
        const DocBlock* db = &doc->blocks[lb->doc_block_idx];
        if (doc_y < lb->y_top || doc_y > lb->y_bottom) return;

        if (db->type == BLK_CODE) {
            if (pt_in_rc(&lb->copy_btn_rc, doc_x, doc_y)) {
                if (out_copy_blk) *out_copy_blk = (int32_t)lb->doc_block_idx;
            }
        } else if (db->type == BLK_DIAGRAM) {
            if (out_diag_blk) *out_diag_blk = (int32_t)lb->doc_block_idx;
            if (pt_in_rc(&lb->copy_btn_rc, doc_x, doc_y)) {
                if (out_copy_blk) *out_copy_blk = (int32_t)lb->doc_block_idx;
                if (out_diag_btn) *out_diag_btn = DIAG_BTN_COPY;
            } else if (pt_in_rc(&lb->diag_btn_src_rc, doc_x, doc_y)) {
                if (out_diag_btn) *out_diag_btn = DIAG_BTN_SOURCE;
            } else if (pt_in_rc(&lb->diag_btn_zoom_rc, doc_x, doc_y)) {
                if (out_diag_btn) *out_diag_btn = DIAG_BTN_ZOOM;
            } else if (pt_in_rc(&lb->diag_btn_svg_rc, doc_x, doc_y)) {
                if (out_diag_btn) *out_diag_btn = DIAG_BTN_SVG;
            }
        } else if (db->type == BLK_TABLE) {
            uint32_t ci = find_first_cell_at_y(lo, lb->cell_start, lb->cell_count, doc_y);
            for (; ci < lb->cell_count; ci++) {
                const LayoutCellBox* cb = &lo->cells[lb->cell_start + ci];
                if (cb->y > doc_y) break;
                if (doc_x >= cb->x && doc_x <= cb->x + cb->w &&
                    doc_y >= cb->y && doc_y <= cb->y + cb->h) {
                    int32_t lk = -1;
                    hover_test_lines(lo, cb->line_start, cb->line_count, doc_x, doc_y, &lk);
                    if (out_link_idx) *out_link_idx = lk;
                    return;
                }
            }
        } else if (lb->line_count > 0) {
            int32_t lk = -1;
            hover_test_lines(lo, lb->line_start, lb->line_count, doc_x, doc_y, &lk);
            if (out_link_idx) *out_link_idx = lk;
        }
    }
}

void layout_hover_test(const DocLayout* lo, const MdDoc* doc,
                       int doc_x, int doc_y,
                       int32_t* out_link_idx, int32_t* out_copy_blk) {
    layout_hover_test_ex(lo, doc, doc_x, doc_y, out_link_idx, out_copy_blk, NULL, NULL);
}

int layout_find_all(const DocLayout* lo, const WCHAR* query, size_t qlen,
                    FindMatch** out_matches, int* out_count) {
    FindMatch* arr = NULL;
    uint32_t cap = 0, cnt = 0;
    const WCHAR* hay;
    size_t hlen, i, limit;
    WCHAR qlo_buf[256];
    WCHAR* qlo = qlo_buf;
    WCHAR first_lo, last_lo;
    uint32_t line_cur = 0;

    *out_matches = NULL;
    *out_count = 0;
    if (!lo || !query || qlen == 0 || lo->flat_text.len < qlen) return 0;

    if (qlen > 256) {
        qlo = (WCHAR*)xp_malloc(qlen * sizeof(WCHAR));
        if (!qlo) return 0;
    }
    for (i = 0; i < qlen; i++) qlo[i] = xp_towlower(query[i]);

    hay = lo->flat_text.data;
    hlen = lo->flat_text.len;
    limit = hlen - qlen;
    first_lo = qlo[0];
    last_lo  = qlo[qlen - 1];

    for (i = 0; i <= limit; i++) {
        WCHAR c0 = hay[i];
        if ((c0 == first_lo || (c0 >= L'A' && c0 <= L'Z' && (WCHAR)(c0 + 32) == first_lo)) &&
            xp_towlower(hay[i + qlen - 1]) == last_lo) {
            size_t j = 1;
            while (j + 1 < qlen && xp_towlower(hay[i + j]) == qlo[j]) j++;
            if (j + 1 >= qlen) {
                int dy = 0;
                if (lo->line_count > 0) {
                    /* Monotonic forward cursor (amortized O(1) per match vs O(log L) binary search) */
                    while (line_cur + 1 < lo->line_count &&
                           lo->lines[line_cur].flat_pos + lo->lines[line_cur].flat_len < (uint32_t)i) {
                        if (line_cur + 16 < lo->line_count &&
                            lo->lines[line_cur + 16].flat_pos + lo->lines[line_cur + 16].flat_len < (uint32_t)i) {
                            /* Binary jump forward over large gaps */
                            uint32_t l = line_cur + 16, r = lo->line_count;
                            while (l < r) {
                                uint32_t m = l + (r - l) / 2;
                                if (lo->lines[m].flat_pos + lo->lines[m].flat_len < (uint32_t)i) l = m + 1;
                                else r = m;
                            }
                            line_cur = (l < lo->line_count) ? l : (lo->line_count - 1);
                            break;
                        }
                        line_cur++;
                    }
                    dy = lo->lines[line_cur].y;
                }
                if (!grow_arr((void**)&arr, &cap, cnt + 1, sizeof(FindMatch))) break;
                arr[cnt].flat_start = (uint32_t)i;
                arr[cnt].flat_len   = (uint32_t)qlen;
                arr[cnt].doc_y      = dy;
                cnt++;
                i += qlen - 1;
                if (cnt >= 5000) break; /* safety cap */
            }
        }
    }
    if (qlo != qlo_buf) xp_free(qlo);
    *out_matches = arr;
    *out_count = (int)cnt;
    return (int)cnt;
}

WCHAR* layout_copy_selection(const DocLayout* lo, uint32_t a, uint32_t b, size_t* out_len) {
    XpWBuf out;
    uint32_t s, e, i;
    if (out_len) *out_len = 0;
    if (!lo || !lo->flat_text.data) return NULL;
    s = (a < b) ? a : b;
    e = (a < b) ? b : a;
    if (e > (uint32_t)lo->flat_text.len) e = (uint32_t)lo->flat_text.len;
    if (s >= e) return NULL;

    xp_wbuf_init(&out);
    for (i = s; i < e; i++) {
        WCHAR c = lo->flat_text.data[i];
        if (c == L'\n') {
            xp_wbuf_append_ch(&out, L'\r');
            xp_wbuf_append_ch(&out, L'\n');
        } else {
            xp_wbuf_append_ch(&out, c);
        }
    }
    if (out_len) *out_len = out.len;
    return out.data;
}

WCHAR* layout_copy_code_block(const MdDoc* doc, uint32_t doc_block_idx, size_t* out_len) {
    XpWBuf out;
    const DocBlock* db;
    uint32_t i;
    if (out_len) *out_len = 0;
    if (!doc || doc_block_idx >= doc->block_count) return NULL;
    db = &doc->blocks[doc_block_idx];
    if (db->type != BLK_CODE && db->type != BLK_DIAGRAM) return NULL;

    xp_wbuf_init(&out);
    for (i = 0; i < db->aux_count; i++) {
        const DocCodeLine* cl = &doc->code_lines[db->aux_start + i];
        if (cl->text_len > 0) xp_wbuf_append(&out, doc->pool.data + cl->text_off, cl->text_len);
        if (i + 1 < db->aux_count) {
            xp_wbuf_append_ch(&out, L'\r');
            xp_wbuf_append_ch(&out, L'\n');
        }
    }
    if (out_len) *out_len = out.len;
    return out.data;
}
