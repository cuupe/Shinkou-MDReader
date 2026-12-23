#include "render.h"
#include "math_render.h"

void render_surface_init(RenderSurface* rs) {
    memset(rs, 0, sizeof(*rs));
}

void render_surface_free(RenderSurface* rs) {
    if (rs->mem_dc) {
        if (rs->old_bmp) SelectObject(rs->mem_dc, rs->old_bmp);
        if (rs->bmp) DeleteObject(rs->bmp);
        DeleteDC(rs->mem_dc);
    }
    memset(rs, 0, sizeof(*rs));
}

HDC render_surface_begin(RenderSurface* rs, HDC target_dc, int w, int h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (!rs->mem_dc || rs->w != w || rs->h != h) {
        render_surface_free(rs);
        rs->mem_dc  = CreateCompatibleDC(target_dc);
        rs->bmp     = CreateCompatibleBitmap(target_dc, w, h);
        rs->old_bmp = SelectObject(rs->mem_dc, rs->bmp);
        rs->w = w;
        rs->h = h;
    }
    return rs->mem_dc;
}

void render_surface_present(RenderSurface* rs, HDC target_dc, int dst_x, int dst_y, int w, int h) {
    if (rs->mem_dc && w > 0 && h > 0) {
        BitBlt(target_dc, dst_x, dst_y, w, h, rs->mem_dc, 0, 0, SRCCOPY);
    }
}

/* =========================================================================
 * GDI Drawing Primitives
 * ========================================================================= */
static void fill_solid(HDC hdc, int x, int y, int w, int h, COLORREF col) {
    RECT rc;
    HBRUSH br;
    if (w <= 0 || h <= 0) return;
    rc.left = x; rc.top = y; rc.right = x + w; rc.bottom = y + h;
    br = CreateSolidBrush(col);
    FillRect(hdc, &rc, br);
    DeleteObject(br);
}

static void draw_round_box(HDC hdc, int x, int y, int w, int h, int rad, COLORREF fill, COLORREF border) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen  = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ ob = SelectObject(hdc, br);
    HGDIOBJ op = SelectObject(hdc, pen);
    RoundRect(hdc, x, y, x + w, y + h, rad, rad);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(br);
    DeleteObject(pen);
}

static void draw_line(HDC hdc, int x1, int y1, int x2, int y2, int width, COLORREF col) {
    HPEN pen = CreatePen(PS_SOLID, width, col);
    HGDIOBJ op = SelectObject(hdc, pen);
    MoveToEx(hdc, x1, y1, NULL);
    LineTo(hdc, x2, y2);
    SelectObject(hdc, op);
    DeleteObject(pen);
}

/* Draw crisp vector chevron (<, >, v) for collapsible sidebar / TOC tree */
static void draw_chevron(HDC hdc, int cx, int cy, int r, int dir, COLORREF col) {
    /* dir: 0 = right (>), 1 = down (v), 2 = left (<) */
    HPEN pen = CreatePen(PS_SOLID, r >= 4 ? 2 : 1, col);
    HGDIOBJ op = SelectObject(hdc, pen);
    POINT pts[3];
    if (dir == 0) {
        pts[0].x = cx - r / 2; pts[0].y = cy - r;
        pts[1].x = cx + r / 2; pts[1].y = cy;
        pts[2].x = cx - r / 2; pts[2].y = cy + r;
    } else if (dir == 1) {
        pts[0].x = cx - r; pts[0].y = cy - r / 2;
        pts[1].x = cx;     pts[1].y = cy + r / 2;
        pts[2].x = cx + r; pts[2].y = cy - r / 2;
    } else {
        pts[0].x = cx + r / 2; pts[0].y = cy - r;
        pts[1].x = cx - r / 2; pts[1].y = cy;
        pts[2].x = cx + r / 2; pts[2].y = cy + r;
    }
    Polyline(hdc, pts, 3);
    SelectObject(hdc, op);
    DeleteObject(pen);
}

/* XP Anti-Tofu Text Drawer: falls back to embedded XPMath for symbols missing in XP system fonts! */
static void draw_text_xp_safe(HDC hdc, FontCache* fc, const CachedFont* cf,
                              int x, int y, const WCHAR* txt, uint32_t len, int logical_px) {
    uint32_t i;
    int has_sym = 0;
    if (len == 0) return;

    if (fonts_has_builtin_math()) {
        for (i = 0; i < len; i++) {
            WCHAR c = txt[i];
            if ((c >= 0x0370 && c <= 0x03FF) || (c >= 0x2010 && c <= 0x2AFF)) {
                has_sym = 1;
                break;
            }
        }
    }
    if (!has_sym) {
        ExtTextOutW(hdc, x, y, 0, NULL, txt, (UINT)len, NULL);
        return;
    }

    /* Check per-run glyphs with XP-native GetGlyphIndicesW; substitute XPMath only for missing ones */
    {
        int cx = x;
        uint32_t run_s = 0;
        const CachedFont* mf = NULL;
        while (run_s < len) {
            WCHAR c = txt[run_s];
            int need_fb = 0;
            if ((c >= 0x0370 && c <= 0x03FF) || (c >= 0x2010 && c <= 0x2AFF)) {
                WORD gi = 0xFFFF;
                if (GetGlyphIndicesW(hdc, &c, 1, &gi, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR || gi == 0xFFFF) {
                    need_fb = 1;
                }
            }
            if (need_fb) {
                SIZE sz = {0, 0};
                if (!mf) {
                    mf = font_cache_get(fc, hdc, 2, logical_px, cf->weight >= FW_BOLD ? 1 : 0,
                                        cf->italic ? 1 : 0, cf->underline ? 1 : 0, cf->strike ? 1 : 0);
                }
                {
                    HGDIOBJ prev_f = SelectObject(hdc, mf->hfont);
                    int fy = y + cf->tm_ascent - mf->tm_ascent;
                    ExtTextOutW(hdc, cx, fy, 0, NULL, &c, 1, NULL);
                    GetTextExtentPoint32W(hdc, &c, 1, &sz);
                    SelectObject(hdc, prev_f);
                }
                cx += sz.cx;
                run_s++;
            } else {
                uint32_t run_e = run_s + 1;
                SIZE sz = {0, 0};
                while (run_e < len) {
                    WCHAR nc = txt[run_e];
                    if ((nc >= 0x0370 && nc <= 0x03FF) || (nc >= 0x2010 && nc <= 0x2AFF)) {
                        WORD gi = 0xFFFF;
                        if (GetGlyphIndicesW(hdc, &nc, 1, &gi, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR || gi == 0xFFFF) {
                            break;
                        }
                    }
                    run_e++;
                }
                ExtTextOutW(hdc, cx, y, 0, NULL, txt + run_s, (UINT)(run_e - run_s), NULL);
                GetTextExtentPoint32W(hdc, txt + run_s, (int)(run_e - run_s), &sz);
                cx += sz.cx;
                run_s = run_e;
            }
        }
    }
}

/* Highlight any character range [r_start, r_end) intersecting text[0..len) at (x, y, h) */
static void draw_range_highlight(HDC hdc, const WCHAR* text, uint32_t text_len,
                                 uint32_t flat_pos, int x, int y, int h,
                                 uint32_t r_start, uint32_t r_end,
                                 COLORREF col, BYTE alpha, int draw_border, COLORREF border_col) {
    uint32_t seg_end = flat_pos + text_len;
    uint32_t a, b;
    SIZE s1 = {0, 0}, s2 = {0, 0};
    RECT rc;
    if (text_len == 0 || r_end <= flat_pos || r_start >= seg_end) return;

    a = (r_start > flat_pos) ? (r_start - flat_pos) : 0;
    b = (r_end < seg_end) ? (r_end - flat_pos) : text_len;
    if (a >= b) return;

    if (a > 0) GetTextExtentPoint32W(hdc, text, (int)a, &s1);
    GetTextExtentPoint32W(hdc, text, (int)b, &s2);
    rc.left   = x + s1.cx;
    rc.right  = x + s2.cx;
    rc.top    = y;
    rc.bottom = y + h;
    if (rc.right <= rc.left) rc.right = rc.left + 2;

    if (alpha < 255) {
        xp_alpha_fill_rect(hdc, &rc, col, alpha);
    } else {
        fill_solid(hdc, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, col);
    }
    if (draw_border) {
        HBRUSH br = CreateSolidBrush(border_col);
        FrameRect(hdc, &rc, br);
        DeleteObject(br);
    }
}

static void draw_text_overlays(HDC hdc, const WCHAR* text, uint32_t text_len,
                               uint32_t flat_pos, int x, int y, int h,
                               const Theme* th, const RenderViewState* st, int is_bg_phase) {
    uint32_t seg_end = flat_pos + text_len;
    if (text_len == 0) return;

    if (is_bg_phase && st->matches && st->match_count > 0) {
        int lo = 0, hi = st->match_count;
        int idx;
        while (lo < hi) {
            int mid = lo + (hi - lo) / 2;
            if (st->matches[mid].flat_start + st->matches[mid].flat_len <= flat_pos) lo = mid + 1;
            else hi = mid;
        }
        for (idx = lo; idx < st->match_count; idx++) {
            const FindMatch* m = &st->matches[idx];
            if (m->flat_start >= seg_end) break;
            if (idx == st->cur_match) {
                draw_range_highlight(hdc, text, text_len, flat_pos, x, y, h,
                                     m->flat_start, m->flat_start + m->flat_len,
                                     th->find_cur_bg, 255, 1, th->find_cur_border);
            } else {
                draw_range_highlight(hdc, text, text_len, flat_pos, x, y, h,
                                     m->flat_start, m->flat_start + m->flat_len,
                                     th->find_bg, 255, 0, 0);
            }
        }
    }

    if (!is_bg_phase && st->has_selection && st->sel_start != st->sel_end) {
        uint32_t s0 = (st->sel_start < st->sel_end) ? st->sel_start : st->sel_end;
        uint32_t s1 = (st->sel_start < st->sel_end) ? st->sel_end : st->sel_start;
        if (s1 > flat_pos && s0 < seg_end) {
            draw_range_highlight(hdc, text, text_len, flat_pos, x, y, h,
                                 s0, s1, th->sel_bg, 90, 0, 0);
        }
    }
}

static void draw_checkbox(HDC hdc, int x, int y, int sz, int checked, const Theme* th) {
    if (checked) {
        HPEN pen;
        HGDIOBJ op;
        draw_round_box(hdc, x, y, sz, sz, 4, th->task_check_bg, th->task_check_bg);
        pen = CreatePen(PS_SOLID, sz >= 16 ? 2 : 1, th->task_check_fg);
        op = SelectObject(hdc, pen);
        MoveToEx(hdc, x + sz * 22 / 100, y + sz * 52 / 100, NULL);
        LineTo(hdc, x + sz * 43 / 100, y + sz * 74 / 100);
        LineTo(hdc, x + sz * 80 / 100, y + sz * 28 / 100);
        SelectObject(hdc, op);
        DeleteObject(pen);
    } else {
        draw_round_box(hdc, x, y, sz, sz, 4, th->bg, th->task_box_border);
    }
}

static const WCHAR* admon_label(uint8_t type) {
    switch (type) {
        case ADMON_NOTE:      return i18n_get(STR_ADMON_NOTE);
        case ADMON_TIP:       return i18n_get(STR_ADMON_TIP);
        case ADMON_IMPORTANT: return i18n_get(STR_ADMON_IMPORTANT);
        case ADMON_WARNING:   return i18n_get(STR_ADMON_WARNING);
        case ADMON_CAUTION:   return i18n_get(STR_ADMON_CAUTION);
        default:              return i18n_get(STR_ADMON_NOTE);
    }
}

static void render_rich_lines(HDC hdc, const MdDoc* doc, const DocLayout* lo,
                              uint32_t line_start, uint32_t line_count,
                              int heading_level, int in_quote, int in_table_hdr,
                              const Theme* th, FontCache* fc, const RenderViewState* st,
                              int view_h) {
    static const int H_SIZES[7] = { 16, 30, 24, 20, 17, 15, 14 };
    uint32_t li;
    int code_pad = font_scale_px(fc, 4);
    int log_px = H_SIZES[(heading_level >= 1 && heading_level <= 6) ? heading_level : 0];

    for (li = 0; li < line_count; li++) {
        const LayoutLine* ln = &lo->lines[line_start + li];
        int ly = ln->y - st->scroll_y;
        uint32_t si;

        if (ly + ln->height < -8) continue;
        if (ly > view_h + 8) break;

        for (si = 0; si < ln->seg_count; si++) {
            const LayoutSeg* seg = &lo->segs[ln->seg_start + si];
            int sx = seg->x;

            if ((seg->style & RUN_IMAGE) && seg->img_idx >= 0) {
                const DocImage* im = &doc->images[seg->img_idx];
                int iy = ly + ln->baseline - seg->h;
                if (iy < ly) iy = ly;
                if (im->hbmp && im->width > 0 && im->height > 0) {
                    HDC idc = CreateCompatibleDC(hdc);
                    HGDIOBJ ob = SelectObject(idc, im->hbmp);
                    SetStretchBltMode(hdc, HALFTONE);
                    SetBrushOrgEx(hdc, 0, 0, NULL);
                    StretchBlt(hdc, sx, iy, seg->w, seg->h, idc, 0, 0, im->width, im->height, SRCCOPY);
                    SelectObject(idc, ob);
                    DeleteDC(idc);
                    {
                        RECT frc = { sx, iy, sx + seg->w, iy + seg->h };
                        HBRUSH br = CreateSolidBrush(th->tbl_border);
                        FrameRect(hdc, &frc, br);
                        DeleteObject(br);
                    }
                } else {
                    const CachedFont* cf = font_cache_for_run(fc, hdc, RUN_ITALIC, 0, 1);
                    HGDIOBJ of = SelectObject(hdc, cf->hfont);
                    RECT trc = { sx + font_scale_px(fc, 8), iy, sx + seg->w - font_scale_px(fc, 6), iy + seg->h };
                    WCHAR label[128];
                    draw_round_box(hdc, sx, iy, seg->w, seg->h, 5, th->code_bg, th->code_border);
                    SetTextColor(hdc, th->fg_muted);
                    xp_wcscpy_s(label, 128, L"[IMG] ");
                    xp_wcscat_s(label, 128, doc->pool.data + im->alt_off);
                    DrawTextW(hdc, label, -1, &trc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                    SelectObject(hdc, of);
                }
                continue;
            }

            if (seg->text_len == 0) continue;

            if (seg->style & RUN_MATH) {
                const WCHAR* txt = doc->pool.data + seg->text_off;
                int is_disp = (seg->style & RUN_MATH_DISPLAY) ? 1 : 0;
                int math_px = (seg->img_idx > 0) ? seg->img_idx : (is_disp ? 19 : 16);
                int pad_x   = font_scale_px(fc, 3);
                int top_y   = ly + ln->baseline - seg->ascent;
                COLORREF fg = (seg->style & RUN_LINK) ? th->link : th->math_fg;

                if (st->matches && st->match_count > 0) {
                    int m;
                    uint32_t seg_end = seg->flat_pos + seg->text_len;
                    for (m = 0; m < st->match_count; m++) {
                        if (st->matches[m].flat_start + st->matches[m].flat_len > seg->flat_pos &&
                            st->matches[m].flat_start < seg_end) {
                            fill_solid(hdc, sx, top_y, seg->w, seg->h,
                                       (m == st->cur_match) ? th->find_cur_bg : th->find_bg);
                            break;
                        }
                    }
                }

                math_draw(hdc, fc, txt, seg->text_len, sx + pad_x, ly + ln->baseline, math_px, is_disp, fg);

                if (st->has_selection && st->sel_start != st->sel_end) {
                    uint32_t s0 = (st->sel_start < st->sel_end) ? st->sel_start : st->sel_end;
                    uint32_t s1 = (st->sel_start < st->sel_end) ? st->sel_end : st->sel_start;
                    if (s1 > seg->flat_pos && s0 < seg->flat_pos + seg->text_len) {
                        RECT src = { sx, top_y, sx + seg->w, top_y + seg->h };
                        xp_alpha_fill_rect(hdc, &src, th->sel_bg, 90);
                    }
                }
                continue;
            }

            {
                uint32_t eff_style = seg->style | (in_table_hdr ? RUN_BOLD : 0);
                int hover_link = ((seg->style & RUN_LINK) && seg->link_idx >= 0 && seg->link_idx == st->hover_link_idx);
                const CachedFont* cf = font_cache_for_run(fc, hdc,
                                                          eff_style | (hover_link ? RUN_UNDERLINE : 0),
                                                          heading_level, 0);
                HGDIOBJ of = SelectObject(hdc, cf->hfont);
                int pad = (seg->style & (RUN_CODE | RUN_KBD)) ? code_pad : 0;
                int ty = ly + ln->baseline - cf->tm_ascent;
                const WCHAR* txt = doc->pool.data + seg->text_off;
                COLORREF fg = th->fg;

                if (seg->style & RUN_SUP) ty -= cf->tm_height / 3;
                else if (seg->style & RUN_SUB) ty += cf->tm_height / 4;

                if (seg->style & RUN_KBD) {
                    draw_round_box(hdc, sx + 1, ty - 1, seg->w - 2, cf->tm_height + 2, 4, th->kbd_bg, th->kbd_border);
                    draw_line(hdc, sx + 2, ty + cf->tm_height + 1, sx + seg->w - 3, ty + cf->tm_height + 1, 1, th->kbd_border);
                } else if (seg->style & RUN_CODE) {
                    draw_round_box(hdc, sx + 1, ty - 1, seg->w - 2, cf->tm_height + 2, 4, th->inline_code_bg, th->inline_code_border);
                } else if (seg->style & RUN_HIGHLIGHT) {
                    fill_solid(hdc, sx, ty, seg->w, cf->tm_height, th->mark_bg);
                } else if (seg->style & RUN_SPOILER) {
                    fill_solid(hdc, sx, ty, seg->w, cf->tm_height, th->spoiler_bg);
                }

                draw_text_overlays(hdc, txt, seg->text_len, seg->flat_pos,
                                   sx + pad, ty, cf->tm_height, th, st, 1);

                if (seg->style & RUN_LINK) fg = hover_link ? th->link_hover : th->link;
                else if (seg->style & RUN_CODE) fg = th->inline_code_fg;
                else if (seg->style & RUN_KBD) fg = th->kbd_fg;
                else if (seg->style & RUN_HIGHLIGHT) fg = th->mark_fg;
                else if (heading_level > 0) fg = th->heading;
                else if (in_quote) fg = th->quote_fg;

                SetTextColor(hdc, fg);
                draw_text_xp_safe(hdc, fc, cf, sx + pad, ty, txt, seg->text_len, log_px);

                if ((seg->style & RUN_LINK) && !hover_link && !(seg->style & RUN_FOOTNOTE_REF)) {
                    int uy = ty + cf->tm_ascent + 2;
                    draw_line(hdc, sx + pad, uy, sx + seg->w - pad, uy, 1, th->link);
                }

                draw_text_overlays(hdc, txt, seg->text_len, seg->flat_pos,
                                   sx + pad, ty, cf->tm_height, th, st, 0);

                SelectObject(hdc, of);
            }
        }
    }
}

void render_document(HDC hdc, int view_w, int view_h,
                     const MdDoc* doc, const DocLayout* lo,
                     const Theme* th, FontCache* fc,
                     const RenderViewState* st) {
    uint32_t bi;

    SetBkMode(hdc, TRANSPARENT);
    fill_solid(hdc, 0, 0, view_w, view_h, th->bg);

    if (!doc || !lo || lo->block_count == 0) return;

    bi = layout_first_visible_block(lo, st->scroll_y);

    for (; bi < lo->block_count; bi++) {
        const LayoutBlock* lb = &lo->blocks[bi];
        const DocBlock* db = &doc->blocks[lb->doc_block_idx];
        int top = lb->y_top - st->scroll_y;
        int bot = lb->y_bottom - st->scroll_y;

        if (top > view_h + 16) break;

        if (db->quote_depth > 0) {
            int qd;
            int q_bot = bot;
            for (qd = 0; qd < (int)db->quote_depth; qd++) {
                int qx = lo->content_x + qd * font_scale_px(fc, 20);
                int qw = lo->content_w - qd * font_scale_px(fc, 20);
                int layer_top = top;
                COLORREF bg_c = (qd == (int)db->quote_depth - 1 && db->admon_type != ADMON_NONE)
                    ? th->admon_bg[db->admon_type] : th->quote_bg;
                COLORREF bar_c = (qd == (int)db->quote_depth - 1 && db->admon_type != ADMON_NONE)
                    ? th->admon_bar[db->admon_type] : th->quote_bar;
                int bar_w = font_scale_px(fc, 4);
                if (bi > 0) {
                    const DocBlock* prev = &doc->blocks[lo->blocks[bi - 1].doc_block_idx];
                    if ((int)prev->quote_depth > qd && prev->admon_type == db->admon_type && !db->admon_is_first) {
                        layer_top = lo->blocks[bi - 1].y_bottom - st->scroll_y;
                    }
                }
                fill_solid(hdc, qx, layer_top, qw, q_bot - layer_top, bg_c);
                fill_solid(hdc, qx, layer_top, bar_w, q_bot - layer_top, bar_c);
            }
            if (db->admon_type != ADMON_NONE && db->admon_is_first) {
                const CachedFont* af = font_cache_get(fc, hdc, 0, 14, 1, 0, 0, 0);
                HGDIOBJ of = SelectObject(hdc, af->hfont);
                const WCHAR* lbl = admon_label(db->admon_type);
                SetTextColor(hdc, th->admon_title[db->admon_type]);
                ExtTextOutW(hdc, lb->x_left, top + font_scale_px(fc, 6), 0, NULL, lbl, (UINT)xp_wcslen(lbl), NULL);
                SelectObject(hdc, of);
            }
        }

        if (db->list_marker != MARKER_NONE && lb->line_count > 0) {
            const LayoutLine* fl = &lo->lines[lb->line_start];
            int fy = fl->y - st->scroll_y;
            const CachedFont* bf = font_cache_for_run(fc, hdc, 0, 0, 0);
            int marker_x = lb->x_left - font_scale_px(fc, 18);

            if (db->list_marker == MARKER_UL) {
                int r = font_scale_px(fc, 3);
                int cy = fy + fl->baseline - bf->tm_ascent / 2 + 1;
                if (db->list_depth % 3 == 1) {
                    HBRUSH br = CreateSolidBrush(th->fg_muted);
                    HPEN pen = CreatePen(PS_SOLID, 1, th->fg_muted);
                    HGDIOBJ ob = SelectObject(hdc, br);
                    HGDIOBJ op = SelectObject(hdc, pen);
                    Ellipse(hdc, marker_x - r, cy - r, marker_x + r + 1, cy + r + 1);
                    SelectObject(hdc, ob); SelectObject(hdc, op);
                    DeleteObject(br); DeleteObject(pen);
                } else if (db->list_depth % 3 == 2) {
                    HPEN pen = CreatePen(PS_SOLID, 1, th->fg_muted);
                    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                    HGDIOBJ op = SelectObject(hdc, pen);
                    Ellipse(hdc, marker_x - r, cy - r, marker_x + r + 1, cy + r + 1);
                    SelectObject(hdc, ob); SelectObject(hdc, op);
                    DeleteObject(pen);
                } else {
                    fill_solid(hdc, marker_x - r, cy - r, r * 2, r * 2, th->fg_muted);
                }
            } else if (db->list_marker == MARKER_OL) {
                WCHAR num[24];
                SIZE sz = {0, 0};
                HGDIOBJ of = SelectObject(hdc, bf->hfont);
                xp_int_to_wstr((int)db->list_number, num, 20);
                xp_wcscat_s(num, 24, L".");
                GetTextExtentPoint32W(hdc, num, (int)xp_wcslen(num), &sz);
                SetTextColor(hdc, th->fg_muted);
                ExtTextOutW(hdc, lb->x_left - sz.cx - font_scale_px(fc, 6),
                            fy + fl->baseline - bf->tm_ascent, 0, NULL, num, (UINT)xp_wcslen(num), NULL);
                SelectObject(hdc, of);
            } else if (db->list_marker == MARKER_TASK_UNCHECKED || db->list_marker == MARKER_TASK_CHECKED) {
                int csz = font_scale_px(fc, 15);
                int cy = fy + fl->baseline - csz + 2;
                draw_checkbox(hdc, lb->x_left - csz - font_scale_px(fc, 6), cy, csz,
                              db->list_marker == MARKER_TASK_CHECKED, th);
            }
        }

        if (db->is_footnote_def && db->footnote_id > 0 && lb->line_count > 0) {
            const LayoutLine* fl = &lo->lines[lb->line_start];
            const CachedFont* bf = font_cache_for_run(fc, hdc, RUN_BOLD, 0, 1);
            WCHAR num[24];
            WCHAR lbl[28];
            HGDIOBJ of = SelectObject(hdc, bf->hfont);
            xp_int_to_wstr((int)db->footnote_id, num, 20);
            xp_wcscpy_s(lbl, 28, L"[");
            xp_wcscat_s(lbl, 28, num);
            xp_wcscat_s(lbl, 28, L"]");
            SetTextColor(hdc, th->link);
            ExtTextOutW(hdc, lo->content_x, fl->y - st->scroll_y + fl->baseline - bf->tm_ascent,
                        0, NULL, lbl, (UINT)xp_wcslen(lbl), NULL);
            SelectObject(hdc, of);
        }

        if (db->type == BLK_FRONTMATTER) {
            const CachedFont* kf = font_cache_get(fc, hdc, 0, 13, 1, 0, 0, 0);
            const CachedFont* vf = font_cache_get(fc, hdc, 0, 13, 0, 0, 0, 0);
            int pad = font_scale_px(fc, 12);
            int row_h = kf->tm_height + font_scale_px(fc, 6);
            uint32_t fi;
            draw_round_box(hdc, lb->x_left, top, lb->x_right - lb->x_left, bot - top, 6, th->fm_bg, th->fm_border);
            for (fi = 0; fi < db->extra_len; fi++) {
                const DocFrontItem* item = &doc->fm_items[db->extra_off + fi];
                int ry = top + pad + (int)fi * row_h;
                HGDIOBJ of = SelectObject(hdc, kf->hfont);
                SetTextColor(hdc, th->fm_key);
                ExtTextOutW(hdc, lb->x_left + pad, ry, 0, NULL,
                            doc->pool.data + item->key_off, (UINT)item->key_len, NULL);
                SelectObject(hdc, vf->hfont);
                SetTextColor(hdc, th->fg);
                {
                    RECT vrc = { lb->x_left + pad + lb->fm_key_w, ry, lb->x_right - pad, ry + row_h };
                    DrawTextW(hdc, doc->pool.data + item->val_off, (int)item->val_len, &vrc,
                              DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                }
                SelectObject(hdc, of);
            }
        } else if (db->type == BLK_HR) {
            int hy = top + (bot - top) / 2;
            draw_line(hdc, lb->x_left, hy, lb->x_right, hy, 1, th->hr);
        } else if (db->type == BLK_FOOTNOTE_SEP) {
            const CachedFont* hf = font_cache_get(fc, hdc, 0, 13, 1, 0, 0, 0);
            const WCHAR* flbl = i18n_get(STR_FOOTNOTES_HDR);
            HGDIOBJ of = SelectObject(hdc, hf->hfont);
            draw_line(hdc, lb->x_left, top + font_scale_px(fc, 4), lb->x_left + font_scale_px(fc, 180), top + font_scale_px(fc, 4), 1, th->hr);
            SetTextColor(hdc, th->fg_muted);
            ExtTextOutW(hdc, lb->x_left, top + font_scale_px(fc, 10), 0, NULL, flbl, (UINT)xp_wcslen(flbl), NULL);
            SelectObject(hdc, of);
        } else if (db->type == BLK_HEADING || db->type == BLK_PARAGRAPH || db->type == BLK_MATH_DISPLAY) {
            if (db->type == BLK_MATH_DISPLAY) {
                draw_round_box(hdc, lb->x_left, top, lb->x_right - lb->x_left, bot - top, 6, th->math_bg, th->math_border);
            }
            render_rich_lines(hdc, doc, lo, lb->line_start, lb->line_count,
                              (db->type == BLK_HEADING) ? db->heading_level : 0,
                              db->quote_depth > 0, 0, th, fc, st, view_h);
            if (db->type == BLK_HEADING && db->heading_level <= 2) {
                draw_line(hdc, lb->x_left, bot - font_scale_px(fc, 3), lb->x_right, bot - font_scale_px(fc, 3), 1, th->hr);
            }
        } else if (db->type == BLK_CODE) {
            const CachedFont* cf = font_cache_get(fc, hdc, 1, 13, 0, 0, 0, 0);
            const CachedFont* hf = font_cache_get(fc, hdc, 0, 12, 1, 0, 0, 0);
            int bw = lb->x_right - lb->x_left;
            int bh = bot - top;
            int hdr_h = lb->code_header_h;
            int code_x = lb->x_left + lb->code_gutter_w + font_scale_px(fc, 10);
            int saved = SaveDC(hdc);
            uint32_t li;

            draw_round_box(hdc, lb->x_left, top, bw, bh, 6, th->code_bg, th->code_border);
            fill_solid(hdc, lb->x_left + 1, top + 1, bw - 2, hdr_h - 1, th->code_hdr_bg);
            draw_line(hdc, lb->x_left, top + hdr_h, lb->x_right, top + hdr_h, 1, th->code_border);
            draw_line(hdc, lb->x_left + lb->code_gutter_w, top + hdr_h,
                      lb->x_left + lb->code_gutter_w, bot - 1, 1, th->code_border);

            {
                HGDIOBJ of = SelectObject(hdc, hf->hfont);
                const WCHAR* lang = (db->extra_len > 0) ? (doc->pool.data + db->extra_off) : L"text";
                int llen = (db->extra_len > 0) ? (int)db->extra_len : 4;
                SetTextColor(hdc, th->fg_muted);
                ExtTextOutW(hdc, lb->x_left + font_scale_px(fc, 12),
                            top + (hdr_h - hf->tm_height) / 2, 0, NULL, lang, (UINT)llen, NULL);

                {
                    RECT brc = lb->copy_btn_rc;
                    int is_hover  = (st->hover_copy_blk == (int32_t)lb->doc_block_idx);
                    int is_copied = (st->copied_blk == (int32_t)lb->doc_block_idx);
                    const WCHAR* blbl = is_copied ? i18n_get(STR_CODE_COPIED) : i18n_get(STR_CODE_COPY);
                    brc.top    -= st->scroll_y;
                    brc.bottom -= st->scroll_y;
                    draw_round_box(hdc, brc.left, brc.top, brc.right - brc.left, brc.bottom - brc.top, 4,
                                   is_hover ? th->code_btn_hover : th->code_btn_bg, th->code_border);
                    SetTextColor(hdc, is_copied ? th->admon_title[ADMON_TIP] : th->fg);
                    DrawTextW(hdc, blbl, -1, &brc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                }
                SelectObject(hdc, of);
            }

            IntersectClipRect(hdc, lb->x_left + 1, top + hdr_h + 1, lb->x_right - 1, bot - 1);
            SelectObject(hdc, cf->hfont);

            for (li = 0; li < lb->line_count; li++) {
                const LayoutLine* ln = &lo->lines[lb->line_start + li];
                int ly = ln->y - st->scroll_y;
                if (ly + ln->height < -4) continue;
                if (ly > view_h + 4) break;
                if (ln->code_line_idx < 0) continue;

                {
                    const DocCodeLine* cl = &doc->code_lines[ln->code_line_idx];
                    const WCHAR* txt = doc->pool.data + cl->text_off;
                    int ty = ly + ln->baseline - cf->tm_ascent;
                    WCHAR lnum[16];
                    SIZE nsz = {0, 0};

                    xp_int_to_wstr(ln->code_line_num, lnum, 16);
                    GetTextExtentPoint32W(hdc, lnum, (int)xp_wcslen(lnum), &nsz);
                    SetTextColor(hdc, th->code_gutter_fg);
                    ExtTextOutW(hdc, lb->x_left + lb->code_gutter_w - nsz.cx - font_scale_px(fc, 8),
                                ty, 0, NULL, lnum, (UINT)xp_wcslen(lnum), NULL);

                    draw_text_overlays(hdc, txt, cl->text_len, ln->flat_pos,
                                       code_x, ty, cf->tm_height, th, st, 1);

                    if (cl->text_len > 0) {
                        if (db->syn_lang != SYN_LANG_NONE) {
                            SynSpan spans[128];
                            uint8_t st_copy = cl->start_state;
                            int sc = syn_tokenize_line((SynLang)db->syn_lang, txt, cl->text_len, &st_copy, spans, 128);
                            int cx = code_x;
                            int k;
                            for (k = 0; k < sc; k++) {
                                SIZE ssz = {0, 0};
                                uint8_t tt = spans[k].type;
                                if (tt >= 12) tt = SYN_NORMAL;
                                SetTextColor(hdc, th->syn_colors[tt]);
                                ExtTextOutW(hdc, cx, ty, 0, NULL, txt + spans[k].start, (UINT)spans[k].len, NULL);
                                GetTextExtentPoint32W(hdc, txt + spans[k].start, (int)spans[k].len, &ssz);
                                cx += ssz.cx;
                                if (cx > lb->x_right) break;
                            }
                        } else {
                            SetTextColor(hdc, th->fg);
                            ExtTextOutW(hdc, code_x, ty, 0, NULL, txt, (UINT)cl->text_len, NULL);
                        }
                    }

                    draw_text_overlays(hdc, txt, cl->text_len, ln->flat_pos,
                                       code_x, ty, cf->tm_height, th, st, 0);
                }
            }
            RestoreDC(hdc, saved);
        } else if (db->type == BLK_TABLE) {
            uint32_t ci;
            for (ci = 0; ci < lb->cell_count; ci++) {
                const LayoutCellBox* cb = &lo->cells[lb->cell_start + ci];
                int cy = cb->y - st->scroll_y;
                uint32_t row_idx = (lb->col_count > 0) ? (ci / lb->col_count) : 0;
                COLORREF cell_bg;
                RECT crc;
                HBRUSH bbr;

                if (cy + cb->h < -4) continue;
                if (cy > view_h + 4) break;

                if (cb->is_header) cell_bg = th->tbl_hdr_bg;
                else if (row_idx % 2 == 0) cell_bg = th->tbl_zebra_bg;
                else cell_bg = th->bg;

                fill_solid(hdc, cb->x, cy, cb->w, cb->h, cell_bg);
                crc.left = cb->x; crc.top = cy; crc.right = cb->x + cb->w + 1; crc.bottom = cy + cb->h + 1;
                bbr = CreateSolidBrush(th->tbl_border);
                FrameRect(hdc, &crc, bbr);
                DeleteObject(bbr);

                render_rich_lines(hdc, doc, lo, cb->line_start, cb->line_count,
                                  0, 0, cb->is_header, th, fc, st, view_h);
            }
        }
    }
}

/* =========================================================================
 * Collapsible TOC Outline Sidebar & Collapsed Rail
 * ========================================================================= */
int sidebar_collect_visible(const MdDoc* doc, const uint8_t* collapsed, uint32_t collapsed_cap,
                            int* out_toc_idx, uint8_t* out_has_child, int max_out) {
    int cnt = 0;
    uint32_t i;
    uint8_t hidden_above_level = 255;

    if (!doc || doc->toc_count == 0) return 0;
    for (i = 0; i < doc->toc_count && cnt < max_out; i++) {
        uint8_t lvl = doc->toc[i].level;
        if (lvl > hidden_above_level) continue;
        hidden_above_level = 255;

        {
            uint8_t has_ch = (i + 1 < doc->toc_count && doc->toc[i + 1].level > lvl) ? 1 : 0;
            if (out_toc_idx) out_toc_idx[cnt] = (int)i;
            if (out_has_child) out_has_child[cnt] = has_ch;
            cnt++;
            if (has_ch && collapsed && i < collapsed_cap && collapsed[i]) {
                hidden_above_level = lvl;
            }
        }
    }
    return cnt;
}

void sidebar_get_collapse_btn_rect(const FontCache* fc, int w, RECT* out) {
    int hdr_h = font_scale_px(fc, 34);
    int bsz = font_scale_px(fc, 22);
    out->right  = w - font_scale_px(fc, 6);
    out->left   = out->right - bsz;
    out->top    = (hdr_h - bsz) / 2;
    out->bottom = out->top + bsz;
}

void render_sidebar(HDC hdc, int w, int h,
                    const MdDoc* doc, const Theme* th, FontCache* fc,
                    const RenderSidebarState* st) {
    const CachedFont* hdr_f = font_cache_get(fc, hdc, 0, 12, 1, 0, 0, 0);
    const CachedFont* it_f  = font_cache_get(fc, hdc, 0, 13, 0, 0, 0, 0);
    const CachedFont* it_b  = font_cache_get(fc, hdc, 0, 13, 1, 0, 0, 0);
    int hdr_h = font_scale_px(fc, 34);
    int item_h = st->item_height > 0 ? st->item_height : font_scale_px(fc, 28);
    RECT btn_rc;

    SetBkMode(hdc, TRANSPARENT);
    fill_solid(hdc, 0, 0, w, h, th->sidebar_bg);
    draw_line(hdc, w - 1, 0, w - 1, h, 1, th->sidebar_border);

    /* Sidebar Header + Collapse button («) */
    sidebar_get_collapse_btn_rect(fc, w, &btn_rc);
    {
        HGDIOBJ of = SelectObject(hdc, hdr_f->hfont);
        RECT hrc = { font_scale_px(fc, 12), 0, btn_rc.left - font_scale_px(fc, 4), hdr_h };
        const WCHAR* hlbl = i18n_get(STR_SIDEBAR_OUTLINE);
        SetTextColor(hdc, th->sidebar_fg_muted);
        DrawTextW(hdc, hlbl, -1, &hrc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        draw_line(hdc, 0, hdr_h - 1, w - 1, hdr_h - 1, 1, th->sidebar_border);
        SelectObject(hdc, of);

        if (st->hover_collapse_btn) {
            draw_round_box(hdc, btn_rc.left, btn_rc.top,
                           btn_rc.right - btn_rc.left, btn_rc.bottom - btn_rc.top,
                           4, th->sidebar_hover_bg, th->sidebar_border);
        }
        {
            int cx = (btn_rc.left + btn_rc.right) / 2;
            int cy = (btn_rc.top + btn_rc.bottom) / 2;
            int r  = font_scale_px(fc, 3);
            draw_chevron(hdc, cx - r / 2 - 1, cy, r, 2, th->sidebar_fg_muted);
            draw_chevron(hdc, cx + r / 2 + 1, cy, r, 2, th->sidebar_fg_muted);
        }
    }

    if (!doc || doc->toc_count == 0) {
        HGDIOBJ of = SelectObject(hdc, it_f->hfont);
        RECT erc = { font_scale_px(fc, 12), hdr_h + font_scale_px(fc, 14), w - font_scale_px(fc, 12), h };
        SetTextColor(hdc, th->sidebar_fg_muted);
        DrawTextW(hdc, i18n_get(STR_SIDEBAR_NO_HEADINGS), -1, &erc, DT_LEFT | DT_TOP | DT_NOPREFIX);
        SelectObject(hdc, of);
        return;
    }

    {
        int* vis_idx = (int*)xp_malloc(doc->toc_count * sizeof(int));
        uint8_t* has_ch = (uint8_t*)xp_malloc(doc->toc_count * sizeof(uint8_t));
        int vis_cnt = 0;
        int r;
        int saved = SaveDC(hdc);

        if (vis_idx && has_ch) {
            vis_cnt = sidebar_collect_visible(doc, st->toc_collapsed, st->toc_collapsed_cap,
                                              vis_idx, has_ch, (int)doc->toc_count);
        }

        IntersectClipRect(hdc, 0, hdr_h, w - 1, h);

        for (r = 0; r < vis_cnt; r++) {
            int ti_i = vis_idx[r];
            const DocTocItem* ti = &doc->toc[ti_i];
            int iy = hdr_h + font_scale_px(fc, 6) + r * item_h - st->scroll_y;
            int chev_w = font_scale_px(fc, 14);
            int indent = ((ti->level > 1 ? (int)ti->level - 1 : 0) * font_scale_px(fc, 11)) + font_scale_px(fc, 10);
            int is_active = (ti_i == st->active_toc);
            int is_hover  = (r == st->hover_vis_row);
            int is_folded = (st->toc_collapsed && (uint32_t)ti_i < st->toc_collapsed_cap && st->toc_collapsed[ti_i]);
            RECT trc;
            HGDIOBJ of;

            if (iy + item_h < hdr_h) continue;
            if (iy > h) break;

            if (is_active) {
                draw_round_box(hdc, font_scale_px(fc, 6), iy + 1, w - font_scale_px(fc, 13), item_h - 2,
                               4, th->sidebar_active_bg, th->sidebar_active_bg);
            } else if (is_hover) {
                draw_round_box(hdc, font_scale_px(fc, 6), iy + 1, w - font_scale_px(fc, 13), item_h - 2,
                               4, th->sidebar_hover_bg, th->sidebar_hover_bg);
            }

            /* Tree fold/unfold chevron */
            if (has_ch[r]) {
                int cx = indent + chev_w / 2 - 1;
                int cy = iy + item_h / 2;
                draw_chevron(hdc, cx, cy, font_scale_px(fc, 3), is_folded ? 0 : 1,
                             is_active ? th->sidebar_active_fg : th->sidebar_fg_muted);
            }

            of = SelectObject(hdc, (is_active || ti->level == 1) ? it_b->hfont : it_f->hfont);
            SetTextColor(hdc, is_active ? th->sidebar_active_fg : (ti->level >= 4 ? th->sidebar_fg_muted : th->sidebar_fg));
            trc.left   = indent + chev_w;
            trc.top    = iy;
            trc.right  = w - font_scale_px(fc, 10);
            trc.bottom = iy + item_h;
            DrawTextW(hdc, doc->pool.data + ti->text_off, (int)ti->text_len, &trc,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            SelectObject(hdc, of);
        }

        RestoreDC(hdc, saved);
        xp_free(vis_idx);
        xp_free(has_ch);
    }
}

void render_sidebar_rail(HDC hdc, int w, int h,
                         const Theme* th, FontCache* fc, int hover_expand) {
    int hdr_h = font_scale_px(fc, 34);
    int bsz = font_scale_px(fc, 22);
    int bx = (w - bsz) / 2;
    int by = (hdr_h - bsz) / 2;
    int cx = bx + bsz / 2;
    int cy = by + bsz / 2;
    int r  = font_scale_px(fc, 3);

    SetBkMode(hdc, TRANSPARENT);
    fill_solid(hdc, 0, 0, w, h, th->sidebar_bg);
    draw_line(hdc, w - 1, 0, w - 1, h, 1, th->sidebar_border);

    if (hover_expand) {
        draw_round_box(hdc, bx, by, bsz, bsz, 4, th->sidebar_hover_bg, th->sidebar_border);
    }
    draw_chevron(hdc, cx - r / 2 - 1, cy, r, 0, hover_expand ? th->link : th->sidebar_fg_muted);
    draw_chevron(hdc, cx + r / 2 + 1, cy, r, 0, hover_expand ? th->link : th->sidebar_fg_muted);
}

void render_statusbar(HDC hdc, int w, int h,
                      const Theme* th, FontCache* fc,
                      const WCHAR* left_text, const WCHAR* right_text) {
    const CachedFont* sf = font_cache_get(fc, hdc, 0, 12, 0, 0, 0, 0);
    HGDIOBJ of = SelectObject(hdc, sf->hfont);
    int pad = font_scale_px(fc, 10);
    SIZE rsz = {0, 0};
    RECT lrc, rrc;

    SetBkMode(hdc, TRANSPARENT);
    fill_solid(hdc, 0, 0, w, h, th->status_bg);
    draw_line(hdc, 0, 0, w, 0, 1, th->status_border);
    SetTextColor(hdc, th->status_fg);

    if (right_text && right_text[0]) {
        GetTextExtentPoint32W(hdc, right_text, (int)xp_wcslen(right_text), &rsz);
    }
    rrc.left   = w - rsz.cx - pad;
    rrc.top    = 1;
    rrc.right  = w - pad;
    rrc.bottom = h;
    if (right_text && right_text[0]) {
        DrawTextW(hdc, right_text, -1, &rrc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    lrc.left   = pad;
    lrc.top    = 1;
    lrc.right  = rrc.left - pad;
    lrc.bottom = h;
    if (left_text && left_text[0] && lrc.right > lrc.left) {
        DrawTextW(hdc, left_text, -1, &lrc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }

    SelectObject(hdc, of);
}
