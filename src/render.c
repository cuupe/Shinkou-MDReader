#include "render.h"
#include "math_render.h"
#include "diagram/diagram.h"

static void render_anno_strokes(HDC hdc, int view_w, int view_h,
                                int clip_top, int clip_bot,
                                const DocLayout* lo, const FontCache* fc,
                                const RenderViewState* st);
static void render_doc_scrollbar(HDC hdc, int view_w, int view_h,
                                 const DocLayout* lo, const Theme* th,
                                 const FontCache* fc, const RenderViewState* st);
static void fill_solid(HDC hdc, int x, int y, int w, int h, COLORREF col);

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
    if (!rs->mem_dc || w > rs->cap_w || h > rs->cap_h ||
        (rs->cap_w > 512 && w + 384 < rs->cap_w) ||
        (rs->cap_h > 512 && h + 384 < rs->cap_h)) {
        int nw = (w + 127) & ~127;
        int nh = (h + 127) & ~127;
        if (nw < 128) nw = 128;
        if (nh < 128) nh = 128;
        render_surface_free(rs);
        rs->mem_dc  = CreateCompatibleDC(target_dc);
        rs->bmp     = CreateCompatibleBitmap(target_dc, nw, nh);
        rs->old_bmp = SelectObject(rs->mem_dc, rs->bmp);
        rs->cap_w = nw;
        rs->cap_h = nh;
    }
    rs->w = w;
    rs->h = h;
    return rs->mem_dc;
}

void render_surface_present(RenderSurface* rs, HDC target_dc, int dst_x, int dst_y, int w, int h) {
    if (rs->mem_dc && w > 0 && h > 0) {
        BitBlt(target_dc, dst_x, dst_y, w, h, rs->mem_dc, 0, 0, SRCCOPY);
    }
}

/* =========================================================================
 * Reading Background Image Cache, Auto-Soften/Veil Processor & 5 Crop Modes
 * ========================================================================= */
void render_bg_cache_init(RenderBgCache* bc) {
    memset(bc, 0, sizeof(*bc));
}

static void bg_cache_free_view(RenderBgCache* bc) {
    if (bc->view_dc) {
        if (bc->view_old) SelectObject(bc->view_dc, bc->view_old);
        if (bc->view_bmp) DeleteObject(bc->view_bmp);
        DeleteDC(bc->view_dc);
        bc->view_dc  = NULL;
        bc->view_bmp = NULL;
        bc->view_old = NULL;
    }
    bc->view_w = bc->view_h = 0;
    bc->view_proc_gen = 0;
}

void render_bg_cache_free(RenderBgCache* bc) {
    bg_cache_free_view(bc);
    if (bc->raw_bmp)  DeleteObject(bc->raw_bmp);
    if (bc->proc_bmp) DeleteObject(bc->proc_bmp);
    memset(bc, 0, sizeof(*bc));
}

/* Cap raw background bitmap to max_dim (1600px) to avoid retaining 64-256MB 4K/8K bitmaps in RAM */
static HBITMAP downscale_raw_bg_if_needed(HDC ref_dc, HBITMAP src, int* io_w, int* io_h, int max_dim) {
    int w, h, nw, nh;
    HDC scr = NULL, sdc, ddc;
    HBITMAP dst;
    if (!src || !io_w || !io_h) return src;
    w = *io_w;
    h = *io_h;
    if (w <= max_dim && h <= max_dim) return src;
    if (w >= h) { nw = max_dim; nh = MulDiv(h, max_dim, w); }
    else        { nh = max_dim; nw = MulDiv(w, max_dim, h); }
    if (nw < 1) nw = 1;
    if (nh < 1) nh = 1;

    if (!ref_dc) { scr = GetDC(NULL); ref_dc = scr; }
    sdc = CreateCompatibleDC(ref_dc);
    ddc = CreateCompatibleDC(ref_dc);
    dst = (sdc && ddc) ? CreateCompatibleBitmap(ref_dc, nw, nh) : NULL;
    if (dst) {
        HGDIOBJ os = SelectObject(sdc, src);
        HGDIOBJ od = SelectObject(ddc, dst);
        SetStretchBltMode(ddc, HALFTONE);
        SetBrushOrgEx(ddc, 0, 0, NULL);
        StretchBlt(ddc, 0, 0, nw, nh, sdc, 0, 0, w, h, SRCCOPY);
        SelectObject(sdc, os);
        SelectObject(ddc, od);
        DeleteObject(src);
        *io_w = nw;
        *io_h = nh;
        src = dst;
    }
    if (sdc) DeleteDC(sdc);
    if (ddc) DeleteDC(ddc);
    if (scr) ReleaseDC(NULL, scr);
    return src;
}

void render_bg_cache_adopt_raw(RenderBgCache* bc, const WCHAR* path, HBITMAP hbmp, int w, int h) {
    if (!bc || !path || !hbmp || w <= 0 || h <= 0) {
        if (hbmp) DeleteObject(hbmp);
        return;
    }
    bg_cache_free_view(bc);
    if (bc->raw_bmp)  { DeleteObject(bc->raw_bmp);  bc->raw_bmp = NULL; }
    if (bc->proc_bmp) { DeleteObject(bc->proc_bmp); bc->proc_bmp = NULL; }
    hbmp = downscale_raw_bg_if_needed(NULL, hbmp, &w, &h, 1600);
    xp_wcscpy_s(bc->raw_path, MAX_PATH, path);
    bc->raw_bmp = hbmp;
    bc->raw_w   = w;
    bc->raw_h   = h;
    bc->proc_w  = bc->proc_h = 0;
}

/* Fast O(W*H) separable sliding-window box blur (zero division per pixel, shared scratch!) */
static void blur_box_pass(const uint32_t* src, uint32_t* dst, uint32_t* tmp, int w, int h, int rad) {
    int y, x, win = rad * 2 + 1;
    uint32_t inv_win = (65536u + (uint32_t)win / 2u) / (uint32_t)win;

    /* Horizontal pass: src -> tmp */
    for (y = 0; y < h; y++) {
        const uint32_t* row = src + (size_t)y * (size_t)w;
        uint32_t* out = tmp + (size_t)y * (size_t)w;
        uint32_t sr = 0, sg = 0, sb = 0;
        int k;
        for (k = -rad; k <= rad; k++) {
            int cx = k < 0 ? 0 : (k >= w ? w - 1 : k);
            uint32_t p = row[cx];
            sb += p & 0xFFu;
            sg += (p >> 8) & 0xFFu;
            sr += (p >> 16) & 0xFFu;
        }
        for (x = 0; x < w; x++) {
            int lx = x - rad;
            int rx = x + rad + 1;
            uint32_t pl, pr;
            out[x] = (((sr * inv_win) >> 16) << 16) |
                     (((sg * inv_win) >> 16) << 8)  |
                     ((sb * inv_win) >> 16);
            if (lx < 0) lx = 0;
            if (rx >= w) rx = w - 1;
            pl = row[lx];
            pr = row[rx];
            sb = sb - (pl & 0xFFu) + (pr & 0xFFu);
            sg = sg - ((pl >> 8) & 0xFFu) + ((pr >> 8) & 0xFFu);
            sr = sr - ((pl >> 16) & 0xFFu) + ((pr >> 16) & 0xFFu);
        }
    }

    /* Vertical pass: tmp -> dst */
    for (x = 0; x < w; x++) {
        uint32_t sr = 0, sg = 0, sb = 0;
        int k;
        for (k = -rad; k <= rad; k++) {
            int cy = k < 0 ? 0 : (k >= h ? h - 1 : k);
            uint32_t p = tmp[(size_t)cy * (size_t)w + (size_t)x];
            sb += p & 0xFFu;
            sg += (p >> 8) & 0xFFu;
            sr += (p >> 16) & 0xFFu;
        }
        for (y = 0; y < h; y++) {
            int ty = y - rad;
            int by = y + rad + 1;
            uint32_t pt, pb;
            dst[(size_t)y * (size_t)w + (size_t)x] =
                (((sr * inv_win) >> 16) << 16) |
                (((sg * inv_win) >> 16) << 8)  |
                ((sb * inv_win) >> 16);
            if (ty < 0) ty = 0;
            if (by >= h) by = h - 1;
            pt = tmp[(size_t)ty * (size_t)w + (size_t)x];
            pb = tmp[(size_t)by * (size_t)w + (size_t)x];
            sb = sb - (pt & 0xFFu) + (pb & 0xFFu);
            sg = sg - ((pt >> 8) & 0xFFu) + ((pb >> 8) & 0xFFu);
            sr = sr - ((pt >> 16) & 0xFFu) + ((pb >> 16) & 0xFFu);
        }
    }
}

static void bg_cache_ensure(RenderBgCache* bc, HDC ref_dc,
                            const WCHAR* path, int auto_proc, int opacity_pct, COLORREF veil_col) {
    if (!bc || !path || !path[0]) return;

    /* 1. Load raw image if path changed */
    if (!bc->raw_bmp || xp_wcsicmp(bc->raw_path, path) != 0) {
        bg_cache_free_view(bc);
        if (bc->raw_bmp)  { DeleteObject(bc->raw_bmp);  bc->raw_bmp = NULL; }
        if (bc->proc_bmp) { DeleteObject(bc->proc_bmp); bc->proc_bmp = NULL; }
        bc->raw_w = bc->raw_h = 0;
        xp_wcscpy_s(bc->raw_path, MAX_PATH, path);
        bc->raw_bmp = xp_img_load_file(path, &bc->raw_w, &bc->raw_h);
        if (!bc->raw_bmp || bc->raw_w <= 0 || bc->raw_h <= 0) return;
        bc->raw_bmp = downscale_raw_bg_if_needed(ref_dc, bc->raw_bmp, &bc->raw_w, &bc->raw_h, 1600);
    }

    if (opacity_pct < 10) opacity_pct = 10;
    if (opacity_pct > 100) opacity_pct = 100;

    /* 2. Reuse processed bitmap if all parameters match */
    if (bc->proc_bmp &&
        bc->cached_auto == auto_proc &&
        bc->cached_opacity == opacity_pct &&
        bc->cached_veil == veil_col) {
        return;
    }

    if (bc->proc_bmp) { DeleteObject(bc->proc_bmp); bc->proc_bmp = NULL; }

    /* 3. Scale working copy (<= 1120px when auto-blurred, <= 1600px when sharp) */
    {
        int pw = bc->raw_w;
        int ph = bc->raw_h;
        int max_dim = auto_proc ? 1120 : 1600;
        BITMAPINFO bmi;
        void* bits = NULL;
        HBITMAP dib;
        HDC sdc, ddc;

        if (pw > max_dim || ph > max_dim) {
            if (pw >= ph) { ph = MulDiv(ph, max_dim, pw); pw = max_dim; }
            else          { pw = MulDiv(pw, max_dim, ph); ph = max_dim; }
            if (pw < 1) pw = 1;
            if (ph < 1) ph = 1;
        }

        memset(&bmi, 0, sizeof(bmi));
        bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth       = pw;
        bmi.bmiHeader.biHeight      = -ph;
        bmi.bmiHeader.biPlanes      = 1;
        bmi.bmiHeader.biBitCount    = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        dib = CreateDIBSection(ref_dc, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
        if (!dib || !bits) {
            if (dib) DeleteObject(dib);
            return;
        }

        sdc = CreateCompatibleDC(ref_dc);
        ddc = CreateCompatibleDC(ref_dc);
        if (sdc && ddc) {
            HGDIOBJ os = SelectObject(sdc, bc->raw_bmp);
            HGDIOBJ od = SelectObject(ddc, dib);
            SetStretchBltMode(ddc, HALFTONE);
            SetBrushOrgEx(ddc, 0, 0, NULL);
            StretchBlt(ddc, 0, 0, pw, ph, sdc, 0, 0, bc->raw_w, bc->raw_h, SRCCOPY);
            SelectObject(sdc, os);
            SelectObject(ddc, od);
        }
        if (sdc) DeleteDC(sdc);
        if (ddc) DeleteDC(ddc);
        GdiFlush();

        /* 4. Fast 2-pass blur (single shared scratch) + 256-entry LUT contrast & theme veil */
        {
            uint32_t* px = (uint32_t*)bits;
            uint32_t total = (uint32_t)pw * (uint32_t)ph;
            uint32_t op = (uint32_t)opacity_pct;
            uint32_t inv = 100u - op;
            uint32_t i;

            if (auto_proc && pw >= 16 && ph >= 16) {
                int rad = (pw > ph ? pw : ph) / 200;
                uint32_t* tmp = (uint32_t*)xp_malloc((size_t)total * sizeof(uint32_t));
                if (rad < 2) rad = 2;
                if (rad > 6) rad = 6;
                if (tmp) {
                    blur_box_pass(px, px, tmp, pw, ph, rad);
                    blur_box_pass(px, px, tmp, pw, ph, rad);
                    xp_free(tmp);
                }
            }

            if (auto_proc || op < 100u) {
                uint32_t lut_r[256], lut_g[256], lut_b[256];
                uint32_t vr = GetRValue(veil_col);
                uint32_t vg = GetGValue(veil_col);
                uint32_t vb = GetBValue(veil_col);
                uint32_t v;
                for (v = 0; v < 256u; v++) {
                    uint32_t c = auto_proc ? ((v * 84u + 128u * 16u) / 100u) : v;
                    lut_r[v] = (((c * op + vr * inv) / 100u) << 16);
                    lut_g[v] = (((c * op + vg * inv) / 100u) << 8);
                    lut_b[v] =  ((c * op + vb * inv) / 100u);
                }
                for (i = 0; i < total; i++) {
                    uint32_t p = px[i];
                    px[i] = lut_r[(p >> 16) & 0xFFu] | lut_g[(p >> 8) & 0xFFu] | lut_b[p & 0xFFu];
                }
            }
        }

        bc->proc_bmp       = dib;
        bc->proc_w         = pw;
        bc->proc_h         = ph;
        bc->cached_auto    = auto_proc;
        bc->cached_opacity = opacity_pct;
        bc->cached_veil    = veil_col;
        bc->proc_gen++;
    }
}

/* Returns 1 if viewport background (solid + image) was painted from fast DDB cache; 0 otherwise */
static int render_bg_image(HDC hdc, int view_w, int view_h,
                           int cx0, int cy0, int cw, int ch,
                           const Theme* th, const RenderViewState* st) {
    RenderBgCache* bc;
    AnnoBgFit fit;

    if (!st->anno || !st->anno->has_bg_img || !st->anno->bg_img_path[0] || !st->bg_cache) return 0;
    if (view_w <= 0 || view_h <= 0) return 0;

    bc = st->bg_cache;
    bg_cache_ensure(bc, hdc, st->anno->bg_img_path,
                    st->anno->bg_img_auto, st->anno->bg_img_opacity, th->bg);
    if (!bc->proc_bmp || bc->proc_w <= 0 || bc->proc_h <= 0) return 0;

    fit = st->anno->bg_img_fit;

    /* Interactive resize/zoom fast path: avoid reallocating view_bmp + HALFTONE on every pixel! */
    if (st->fast_interactive &&
        (!bc->view_dc || !bc->view_bmp ||
         bc->view_w != view_w || bc->view_h != view_h ||
         bc->view_fit != (int)fit || bc->view_bg != th->bg ||
         bc->view_proc_gen != bc->proc_gen)) {
        HDC idc;
        HGDIOBJ ob;
        int iw = bc->proc_w;
        int ih = bc->proc_h;
        if (fit == ANNO_BGFIT_CONTAIN || fit == ANNO_BGFIT_CENTER) {
            fill_solid(hdc, cx0, cy0, cw, ch, th->bg);
        }
        idc = CreateCompatibleDC(hdc);
        if (idc) {
            int old_mode = SetStretchBltMode(hdc, COLORONCOLOR);
            ob = SelectObject(idc, bc->proc_bmp);
            if (fit == ANNO_BGFIT_COVER) {
                if (iw * view_h > view_w * ih) {
                    int sw = MulDiv(ih, view_w, view_h);
                    int sx = (iw - sw) / 2;
                    if (sw < 1) sw = 1;
                    if (sx < 0) sx = 0;
                    StretchBlt(hdc, 0, 0, view_w, view_h, idc, sx, 0, sw, ih, SRCCOPY);
                } else {
                    int sh = MulDiv(iw, view_h, view_w);
                    int sy = (ih - sh) / 2;
                    if (sh < 1) sh = 1;
                    if (sy < 0) sy = 0;
                    StretchBlt(hdc, 0, 0, view_w, view_h, idc, 0, sy, iw, sh, SRCCOPY);
                }
            } else if (fit == ANNO_BGFIT_CONTAIN) {
                int dw, dh, dx, dy;
                if (iw * view_h > view_w * ih) {
                    dw = view_w;
                    dh = MulDiv(view_w, ih, iw);
                } else {
                    dh = view_h;
                    dw = MulDiv(view_h, iw, ih);
                }
                dx = (view_w - dw) / 2;
                dy = (view_h - dh) / 2;
                StretchBlt(hdc, dx, dy, dw, dh, idc, 0, 0, iw, ih, SRCCOPY);
            } else if (fit == ANNO_BGFIT_STRETCH) {
                StretchBlt(hdc, 0, 0, view_w, view_h, idc, 0, 0, iw, ih, SRCCOPY);
            } else if (fit == ANNO_BGFIT_TILE) {
                int tx, ty;
                for (ty = 0; ty < view_h; ty += ih) {
                    for (tx = 0; tx < view_w; tx += iw) {
                        BitBlt(hdc, tx, ty, iw, ih, idc, 0, 0, SRCCOPY);
                    }
                }
            } else {
                int dx = (view_w - iw) / 2;
                int dy = (view_h - ih) / 2;
                BitBlt(hdc, dx, dy, iw, ih, idc, 0, 0, SRCCOPY);
            }
            SetStretchBltMode(hdc, old_mode);
            SelectObject(idc, ob);
            DeleteDC(idc);
        }
        return 1;
    }

    /* Stage-3 Viewport-Ready Native DDB Cache: rebuild ONLY on resize/fit/theme/image change! */
    if (!bc->view_dc || !bc->view_bmp ||
        bc->view_w != view_w || bc->view_h != view_h ||
        bc->view_fit != (int)fit || bc->view_bg != th->bg ||
        bc->view_proc_gen != bc->proc_gen) {
        HDC idc;
        HGDIOBJ ob;
        int iw = bc->proc_w;
        int ih = bc->proc_h;

        if (!bc->view_dc || bc->view_w != view_w || bc->view_h != view_h) {
            bg_cache_free_view(bc);
            bc->view_dc  = CreateCompatibleDC(hdc);
            bc->view_bmp = bc->view_dc ? CreateCompatibleBitmap(hdc, view_w, view_h) : NULL;
            if (!bc->view_dc || !bc->view_bmp) {
                bg_cache_free_view(bc);
                return 0;
            }
            bc->view_old = SelectObject(bc->view_dc, bc->view_bmp);
            bc->view_w   = view_w;
            bc->view_h   = view_h;
        }

        if (fit == ANNO_BGFIT_CONTAIN || fit == ANNO_BGFIT_CENTER) {
            fill_solid(bc->view_dc, 0, 0, view_w, view_h, th->bg);
        }

        idc = CreateCompatibleDC(hdc);
        if (idc) {
            ob = SelectObject(idc, bc->proc_bmp);
            SetStretchBltMode(bc->view_dc, HALFTONE);
            SetBrushOrgEx(bc->view_dc, 0, 0, NULL);

            if (fit == ANNO_BGFIT_COVER) {
                if (iw * view_h > view_w * ih) {
                    int sw = MulDiv(ih, view_w, view_h);
                    int sx = (iw - sw) / 2;
                    if (sw < 1) sw = 1;
                    if (sx < 0) sx = 0;
                    StretchBlt(bc->view_dc, 0, 0, view_w, view_h, idc, sx, 0, sw, ih, SRCCOPY);
                } else {
                    int sh = MulDiv(iw, view_h, view_w);
                    int sy = (ih - sh) / 2;
                    if (sh < 1) sh = 1;
                    if (sy < 0) sy = 0;
                    StretchBlt(bc->view_dc, 0, 0, view_w, view_h, idc, 0, sy, iw, sh, SRCCOPY);
                }
            } else if (fit == ANNO_BGFIT_CONTAIN) {
                int dw, dh, dx, dy;
                if (iw * view_h > view_w * ih) {
                    dw = view_w;
                    dh = MulDiv(view_w, ih, iw);
                } else {
                    dh = view_h;
                    dw = MulDiv(view_h, iw, ih);
                }
                dx = (view_w - dw) / 2;
                dy = (view_h - dh) / 2;
                StretchBlt(bc->view_dc, dx, dy, dw, dh, idc, 0, 0, iw, ih, SRCCOPY);
            } else if (fit == ANNO_BGFIT_STRETCH) {
                StretchBlt(bc->view_dc, 0, 0, view_w, view_h, idc, 0, 0, iw, ih, SRCCOPY);
            } else if (fit == ANNO_BGFIT_TILE) {
                int tx, ty;
                for (ty = 0; ty < view_h; ty += ih) {
                    for (tx = 0; tx < view_w; tx += iw) {
                        BitBlt(bc->view_dc, tx, ty, iw, ih, idc, 0, 0, SRCCOPY);
                    }
                }
            } else {
                int dx = (view_w - iw) / 2;
                int dy = (view_h - ih) / 2;
                BitBlt(bc->view_dc, dx, dy, iw, ih, idc, 0, 0, SRCCOPY);
            }

            SelectObject(idc, ob);
            DeleteDC(idc);
        }

        bc->view_fit      = (int)fit;
        bc->view_bg       = th->bg;
        bc->view_proc_gen = bc->proc_gen;
    }

    /* Ultra-fast 1:1 DDB -> DDB BitBlt for ONLY the dirty clip region (~0.08ms!) */
    BitBlt(hdc, cx0, cy0, cw, ch, bc->view_dc, cx0, cy0, SRCCOPY);
    return 1;
}

/* =========================================================================
 * Zero-Allocation GDI Drawing Primitives (Win2000 / XP 5.01 ~ Win11 Native!)
 * ========================================================================= */
static void fill_solid(HDC hdc, int x, int y, int w, int h, COLORREF col) {
    RECT rc;
    if (w <= 0 || h <= 0) return;
    rc.left = x; rc.top = y; rc.right = x + w; rc.bottom = y + h;
    SetBkColor(hdc, col);
    ExtTextOutW(hdc, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);
}

static void draw_frame_rect(HDC hdc, int x, int y, int w, int h, COLORREF col) {
    if (w <= 0 || h <= 0) return;
    fill_solid(hdc, x, y, w, 1, col);
    fill_solid(hdc, x, y + h - 1, w, 1, col);
    fill_solid(hdc, x, y, 1, h, col);
    fill_solid(hdc, x + w - 1, y, 1, h, col);
}

static void draw_round_box(HDC hdc, int x, int y, int w, int h, int rad, COLORREF fill, COLORREF border) {
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(DC_BRUSH));
    HGDIOBJ op = SelectObject(hdc, GetStockObject(DC_PEN));
    SetDCBrushColor(hdc, fill);
    SetDCPenColor(hdc, border);
    RoundRect(hdc, x, y, x + w, y + h, rad, rad);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
}

static void draw_line(HDC hdc, int x1, int y1, int x2, int y2, int width, COLORREF col) {
    if (width < 1) width = 1;
    if (y1 == y2) {
        int lx = x1 < x2 ? x1 : x2;
        int rx = x1 < x2 ? x2 : x1;
        fill_solid(hdc, lx, y1 - width / 2, rx - lx, width, col);
        return;
    }
    if (x1 == x2) {
        int ty = y1 < y2 ? y1 : y2;
        int by = y1 < y2 ? y2 : y1;
        fill_solid(hdc, x1 - width / 2, ty, width, by - ty, col);
        return;
    }
    if (width == 1) {
        HGDIOBJ op = SelectObject(hdc, GetStockObject(DC_PEN));
        SetDCPenColor(hdc, col);
        MoveToEx(hdc, x1, y1, NULL);
        LineTo(hdc, x2, y2);
        SelectObject(hdc, op);
    } else {
        HPEN pen = CreatePen(PS_SOLID, width, col);
        HGDIOBJ op = SelectObject(hdc, pen);
        MoveToEx(hdc, x1, y1, NULL);
        LineTo(hdc, x2, y2);
        SelectObject(hdc, op);
        DeleteObject(pen);
    }
}

/* Draw crisp vector chevron (<, >, v) for collapsible sidebar / TOC tree */
static void draw_chevron(HDC hdc, int cx, int cy, int r, int dir, COLORREF col) {
    /* dir: 0 = right (>), 1 = down (v), 2 = left (<) */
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
    if (r < 4) {
        HGDIOBJ op = SelectObject(hdc, GetStockObject(DC_PEN));
        SetDCPenColor(hdc, col);
        Polyline(hdc, pts, 3);
        SelectObject(hdc, op);
    } else {
        HPEN pen = CreatePen(PS_SOLID, 2, col);
        HGDIOBJ op = SelectObject(hdc, pen);
        Polyline(hdc, pts, 3);
        SelectObject(hdc, op);
        DeleteObject(pen);
    }
}

/* XP Anti-Tofu Text Drawer with O(1) cached glyph probe (zero per-frame GetGlyphIndicesW!) */
static void draw_text_xp_safe(HDC hdc, FontCache* fc, const CachedFont* cf,
                              int x, int y, const WCHAR* txt, uint32_t len, int logical_px) {
    uint32_t i;
    int has_missing = 0;
    if (len == 0) return;

    if (fonts_has_builtin_math()) {
        for (i = 0; i < len; i++) {
            WCHAR c = txt[i];
            if ((c >= 0x0370 && c <= 0x03FF) || (c >= 0x2010 && c <= 0x2AFF)) {
                if (cached_font_needs_math_fb(cf, hdc, c)) {
                    has_missing = 1;
                    break;
                }
            }
        }
    }
    if (!has_missing) {
        ExtTextOutW(hdc, x, y, 0, NULL, txt, (UINT)len, NULL);
        return;
    }

    /* Substitute embedded XPMath ONLY for characters genuinely missing in this font */
    {
        int cx = x;
        uint32_t run_s = 0;
        const CachedFont* mf = NULL;
        while (run_s < len) {
            WCHAR c = txt[run_s];
            int need_fb = (((c >= 0x0370 && c <= 0x03FF) || (c >= 0x2010 && c <= 0x2AFF)) &&
                           cached_font_needs_math_fb(cf, hdc, c)) ? 1 : 0;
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
                    if (((nc >= 0x0370 && nc <= 0x03FF) || (nc >= 0x2010 && nc <= 0x2AFF)) &&
                        cached_font_needs_math_fb(cf, hdc, nc)) {
                        break;
                    }
                    run_e++;
                }
                ExtTextOutW(hdc, cx, y, 0, NULL, txt + run_s, (UINT)(run_e - run_s), NULL);
                if (run_e < len) {
                    GetTextExtentPoint32W(hdc, txt + run_s, (int)(run_e - run_s), &sz);
                    cx += sz.cx;
                }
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
        draw_frame_rect(hdc, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, border_col);
    }
}

static void draw_wavy_line(HDC hdc, int x1, int x2, int y, COLORREF col) {
    HGDIOBJ op;
    POINT pts[128];
    int n = 0, x = x1, step = 3, up = 1;
    if (x2 <= x1 + 2) return;
    op = SelectObject(hdc, GetStockObject(DC_PEN));
    SetDCPenColor(hdc, col);
    pts[n].x = x; pts[n].y = y; n++;
    while (x < x2) {
        int nx = x + step;
        if (nx > x2) nx = x2;
        pts[n].x = nx;
        pts[n].y = up ? (y - 2) : (y + 1);
        n++;
        x = nx;
        up = !up;
        if (n >= 127) {
            Polyline(hdc, pts, n);
            pts[0] = pts[n - 1];
            n = 1;
        }
    }
    if (n >= 2) Polyline(hdc, pts, n);
    SelectObject(hdc, op);
}

static void draw_range_decoration(HDC hdc, const WCHAR* text, uint32_t text_len,
                                  uint32_t flat_pos, int x, int y, int h,
                                  uint32_t r_start, uint32_t r_end,
                                  uint8_t flags, COLORREF col) {
    uint32_t seg_end = flat_pos + text_len;
    uint32_t a, b;
    SIZE s1 = {0, 0}, s2 = {0, 0};
    int lx, rx;
    if (text_len == 0 || r_end <= flat_pos || r_start >= seg_end) return;
    a = (r_start > flat_pos) ? (r_start - flat_pos) : 0;
    b = (r_end < seg_end) ? (r_end - flat_pos) : text_len;
    if (a >= b) return;
    if (a > 0) GetTextExtentPoint32W(hdc, text, (int)a, &s1);
    GetTextExtentPoint32W(hdc, text, (int)b, &s2);
    lx = x + s1.cx;
    rx = x + s2.cx;
    if (rx <= lx) return;
    if (flags & ANNO_STYLE_UNDERLINE) {
        draw_line(hdc, lx, y + h - 2, rx, y + h - 2, 2, col);
    }
    if (flags & ANNO_STYLE_WAVY) {
        draw_wavy_line(hdc, lx, rx, y + h - 1, col);
    }
    if (flags & ANNO_STYLE_STRIKE) {
        draw_line(hdc, lx, y + h / 2, rx, y + h / 2, 2, col);
    }
}

static void draw_text_with_anno_fg(HDC hdc, FontCache* fc, const CachedFont* cf,
                                   int x, int y, const WCHAR* txt, uint32_t len,
                                   uint32_t flat_pos, int log_px,
                                   COLORREF base_fg, const RenderViewState* st) {
    uint32_t seg_end = flat_pos + len;
    int has_fg_anno = 0;
    uint32_t i;

    if (len == 0) return;
    if (st->anno && st->anno->hl_count > 0) {
        for (i = 0; i < st->anno->hl_count; i++) {
            const AnnoHighlight* hl = &st->anno->highlights[i];
            if ((hl->flags & ANNO_STYLE_FG) && hl->flat_end > flat_pos && hl->flat_start < seg_end) {
                has_fg_anno = 1;
                break;
            }
        }
    }
    if (!has_fg_anno) {
        SetTextColor(hdc, base_fg);
        draw_text_xp_safe(hdc, fc, cf, x, y, txt, len, log_px);
        return;
    }

    /* Split segment cleanly at font-color annotation boundaries (newest wins) */
    {
        uint32_t pos = 0;
        while (pos < len) {
            uint32_t abs_p = flat_pos + pos;
            COLORREF cur_col = base_fg;
            uint32_t next_abs = seg_end;
            SIZE off_sz = {0, 0};

            for (i = 0; i < st->anno->hl_count; i++) {
                const AnnoHighlight* hl = &st->anno->highlights[i];
                if (!(hl->flags & ANNO_STYLE_FG)) continue;
                if (hl->flat_end <= abs_p || hl->flat_start >= seg_end) continue;
                if (hl->flat_start <= abs_p) {
                    cur_col = hl->color;
                    if (hl->flat_end < next_abs) next_abs = hl->flat_end;
                } else {
                    if (hl->flat_start < next_abs) next_abs = hl->flat_start;
                }
            }
            {
                uint32_t sub_len = next_abs - abs_p;
                if (sub_len == 0) sub_len = 1;
                if (pos > 0) GetTextExtentPoint32W(hdc, txt, (int)pos, &off_sz);
                SetTextColor(hdc, cur_col);
                draw_text_xp_safe(hdc, fc, cf, x + off_sz.cx, y, txt + pos, sub_len, log_px);
                pos += sub_len;
            }
        }
    }
}

static void draw_text_overlays(HDC hdc, const WCHAR* text, uint32_t text_len,
                               uint32_t flat_pos, int x, int y, int h,
                               const Theme* th, const RenderViewState* st, int is_bg_phase) {
    uint32_t seg_end = flat_pos + text_len;
    if (text_len == 0) return;

    /* Ephemeral reading text background highlights (never written into .md) */
    if (is_bg_phase && st->anno && st->anno->hl_count > 0) {
        uint32_t i;
        BYTE hl_alpha = th->is_dark ? 110 : 235;
        for (i = 0; i < st->anno->hl_count; i++) {
            const AnnoHighlight* hl = &st->anno->highlights[i];
            if (!(hl->flags & ANNO_STYLE_BG)) continue;
            if (hl->flat_end <= flat_pos || hl->flat_start >= seg_end) continue;
            draw_range_highlight(hdc, text, text_len, flat_pos, x, y, h,
                                 hl->flat_start, hl->flat_end,
                                 hl->color, hl_alpha, 0, 0);
        }
    }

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

    /* Foreground text decorations (underline / wavy / strikethrough) */
    if (!is_bg_phase && st->anno && st->anno->hl_count > 0) {
        uint32_t i;
        for (i = 0; i < st->anno->hl_count; i++) {
            const AnnoHighlight* hl = &st->anno->highlights[i];
            if (!(hl->flags & (ANNO_STYLE_UNDERLINE | ANNO_STYLE_WAVY | ANNO_STYLE_STRIKE))) continue;
            if (hl->flat_end <= flat_pos || hl->flat_start >= seg_end) continue;
            draw_range_decoration(hdc, text, text_len, flat_pos, x, y, h,
                                  hl->flat_start, hl->flat_end, hl->flags, hl->color);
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

/* =========================================================================
 * Bounded LRU Scaled-Image DDB Cache (On-demand decode, <= 24 MB budget,
 * 1:1 clipped BitBlt during scrolling, zero per-frame HALFTONE StretchBlt!)
 * ========================================================================= */

#define IMG_CACHE_SLOTS     48
#define IMG_CACHE_MAX_BYTES (24 * 1024 * 1024)

typedef struct ImgCacheSlot {
    int          used;
    uint32_t     stamp;
    const MdDoc* doc;
    int32_t      img_idx;
    int          w;
    int          h;
    uint32_t     bytes;
    HDC          mem_dc;
    HBITMAP      bmp;
    HGDIOBJ      old_bmp;
} ImgCacheSlot;

static ImgCacheSlot g_img_slots[IMG_CACHE_SLOTS];
static uint32_t     g_img_stamp = 1;
static uint32_t     g_img_total_bytes = 0;

static void img_cache_slot_free(ImgCacheSlot* sl) {
    if (sl->mem_dc) {
        if (sl->old_bmp) SelectObject(sl->mem_dc, sl->old_bmp);
        if (sl->bmp) DeleteObject(sl->bmp);
        DeleteDC(sl->mem_dc);
    }
    if (g_img_total_bytes >= sl->bytes) g_img_total_bytes -= sl->bytes;
    else g_img_total_bytes = 0;
    memset(sl, 0, sizeof(ImgCacheSlot));
}

void render_img_cache_clear(void) {
    int i;
    for (i = 0; i < IMG_CACHE_SLOTS; i++) {
        img_cache_slot_free(&g_img_slots[i]);
    }
    g_img_total_bytes = 0;
    g_img_stamp = 1;
}

static int render_draw_cached_image(HDC hdc, const MdDoc* doc, int32_t img_idx,
                                    int sx, int iy, int dst_w, int dst_h,
                                    int clip_top, int clip_bot, int fast_scale, int is_print) {
    int i, victim = 0, fallback_slot = -1;
    uint32_t best_st = 0xFFFFFFFFu;
    uint32_t best_fb_st = 0;
    int by0, by1;

    if (!hdc || !doc || img_idx < 0 || (uint32_t)img_idx >= doc->image_count) return 0;
    if (dst_w <= 0 || dst_h <= 0) return 0;

    /* Print/PDF path: never pollute screen DDB cache with printer-DC bitmaps! */
    if (is_print) {
        const DocImage* im = &doc->images[img_idx];
        HBITMAP src_bmp = im->hbmp;
        int owns_src = 0;
        int src_w = im->width, src_h = im->height;
        HDC scr, idc;
        if (!src_bmp) {
            src_bmp = md_doc_load_image_full(doc, img_idx, &src_w, &src_h);
            if (!src_bmp || src_w <= 0 || src_h <= 0) {
                if (src_bmp) DeleteObject(src_bmp);
                return 0;
            }
            owns_src = 1;
        }
        scr = GetDC(NULL);
        idc = CreateCompatibleDC(scr);
        if (idc) {
            HGDIOBJ ob = SelectObject(idc, src_bmp);
            SetStretchBltMode(hdc, HALFTONE);
            SetBrushOrgEx(hdc, 0, 0, NULL);
            StretchBlt(hdc, sx, iy, dst_w, dst_h, idc, 0, 0, src_w, src_h, SRCCOPY);
            SelectObject(idc, ob);
            DeleteDC(idc);
        }
        if (scr) ReleaseDC(NULL, scr);
        if (owns_src) DeleteObject(src_bmp);
        return 1;
    }

    by0 = iy;
    by1 = iy + dst_h;
    if (by0 < clip_top) by0 = clip_top;
    if (by1 > clip_bot) by1 = clip_bot;

    for (i = 0; i < IMG_CACHE_SLOTS; i++) {
        ImgCacheSlot* sl = &g_img_slots[i];
        if (sl->used && sl->doc == doc && sl->img_idx == img_idx && sl->mem_dc) {
            if (sl->w == dst_w && sl->h == dst_h) {
                sl->stamp = ++g_img_stamp;
                if (by1 > by0) {
                    BitBlt(hdc, sx, by0, dst_w, by1 - by0, sl->mem_dc, 0, by0 - iy, SRCCOPY);
                }
                return 1;
            }
            if (fast_scale && sl->w > 0 && sl->h > 0 && sl->stamp >= best_fb_st) {
                best_fb_st = sl->stamp;
                fallback_slot = i;
            }
        }
        if (!sl->used) { victim = i; best_st = 0; }
        else if (sl->stamp < best_st) { best_st = sl->stamp; victim = i; }
    }

    /* During live resize/zoom, stretch any existing cached resolution instantaneously */
    if (fast_scale && fallback_slot >= 0) {
        ImgCacheSlot* sl = &g_img_slots[fallback_slot];
        int old_mode = SetStretchBltMode(hdc, COLORONCOLOR);
        StretchBlt(hdc, sx, iy, dst_w, dst_h, sl->mem_dc, 0, 0, sl->w, sl->h, SRCCOPY);
        SetStretchBltMode(hdc, old_mode);
        return 1;
    }

    /* Cache miss: decode on demand, scale into native DDB once, immediately free full-res HBITMAP */
    {
        const DocImage* im = &doc->images[img_idx];
        HBITMAP src_bmp = im->hbmp;
        int owns_src = 0;
        int src_w = im->width;
        int src_h = im->height;
        uint32_t need_bytes;

        if (!src_bmp) {
            src_bmp = md_doc_load_image_full(doc, img_idx, &src_w, &src_h);
            if (!src_bmp || src_w <= 0 || src_h <= 0) {
                if (src_bmp) DeleteObject(src_bmp);
                return 0;
            }
            owns_src = 1;
        }

        /* Skip caching absurdly huge target sizes (> 2400px); draw directly & free */
        if (dst_w > 2400 || dst_h > 2400) {
            HDC idc = CreateCompatibleDC(hdc);
            if (idc) {
                HGDIOBJ ob = SelectObject(idc, src_bmp);
                SetStretchBltMode(hdc, fast_scale ? COLORONCOLOR : HALFTONE);
                if (!fast_scale) SetBrushOrgEx(hdc, 0, 0, NULL);
                StretchBlt(hdc, sx, iy, dst_w, dst_h, idc, 0, 0, src_w, src_h, SRCCOPY);
                SelectObject(idc, ob);
                DeleteDC(idc);
            }
            if (owns_src) DeleteObject(src_bmp);
            return 1;
        }

        need_bytes = (uint32_t)dst_w * (uint32_t)dst_h * 4u;
        img_cache_slot_free(&g_img_slots[victim]);

        while (g_img_total_bytes + need_bytes > IMG_CACHE_MAX_BYTES) {
            int ev = -1;
            uint32_t ev_st = 0xFFFFFFFFu;
            for (i = 0; i < IMG_CACHE_SLOTS; i++) {
                if (g_img_slots[i].used && g_img_slots[i].stamp < ev_st) {
                    ev_st = g_img_slots[i].stamp;
                    ev = i;
                }
            }
            if (ev < 0) break;
            img_cache_slot_free(&g_img_slots[ev]);
        }

        {
            ImgCacheSlot* sl = &g_img_slots[victim];
            HDC sdc = CreateCompatibleDC(hdc);
            sl->mem_dc = CreateCompatibleDC(hdc);
            sl->bmp    = (sl->mem_dc && sdc) ? CreateCompatibleBitmap(hdc, dst_w, dst_h) : NULL;
            if (sl->mem_dc && sl->bmp && sdc) {
                HGDIOBJ os = SelectObject(sdc, src_bmp);
                sl->old_bmp = SelectObject(sl->mem_dc, sl->bmp);
                if (src_w == dst_w && src_h == dst_h) {
                    BitBlt(sl->mem_dc, 0, 0, dst_w, dst_h, sdc, 0, 0, SRCCOPY);
                } else {
                    SetStretchBltMode(sl->mem_dc, HALFTONE);
                    SetBrushOrgEx(sl->mem_dc, 0, 0, NULL);
                    StretchBlt(sl->mem_dc, 0, 0, dst_w, dst_h, sdc, 0, 0, src_w, src_h, SRCCOPY);
                }
                SelectObject(sdc, os);
                DeleteDC(sdc);
                if (owns_src) DeleteObject(src_bmp);

                sl->used    = 1;
                sl->stamp   = ++g_img_stamp;
                sl->doc     = doc;
                sl->img_idx = img_idx;
                sl->w       = dst_w;
                sl->h       = dst_h;
                sl->bytes   = need_bytes;
                g_img_total_bytes += need_bytes;

                if (by1 > by0) {
                    BitBlt(hdc, sx, by0, dst_w, by1 - by0, sl->mem_dc, 0, by0 - iy, SRCCOPY);
                }
                return 1;
            }
            if (sdc) DeleteDC(sdc);
            if (sl->bmp) DeleteObject(sl->bmp);
            if (sl->mem_dc) DeleteDC(sl->mem_dc);
            memset(sl, 0, sizeof(*sl));
            if (owns_src) DeleteObject(src_bmp);
        }
    }
    return 0;
}

static void render_rich_lines(HDC hdc, const MdDoc* doc, const DocLayout* lo,
                              uint32_t line_start, uint32_t line_count,
                              int heading_level, int in_quote, int in_table_hdr,
                              const Theme* th, FontCache* fc, const RenderViewState* st,
                              int clip_top, int clip_bot) {
    static const int H_SIZES[7] = { 16, 30, 24, 20, 17, 15, 14 };
    uint32_t li = 0;
    int code_pad = font_scale_px(fc, 4);
    int log_px = H_SIZES[(heading_level >= 1 && heading_level <= 6) ? heading_level : 0];
    HFONT cur_hf = NULL;
    HGDIOBJ saved_hf = NULL;

    /* Binary search first visible line O(log N) for huge paragraphs / lists */
    if (line_count > 16) {
        uint32_t lo_i = 0, hi_i = line_count;
        int min_y = st->scroll_y + clip_top - 8;
        while (lo_i < hi_i) {
            uint32_t mid = lo_i + (hi_i - lo_i) / 2;
            const LayoutLine* mln = &lo->lines[line_start + mid];
            if (mln->y + mln->height < min_y) lo_i = mid + 1;
            else hi_i = mid;
        }
        li = lo_i;
    }

    for (; li < line_count; li++) {
        const LayoutLine* ln = &lo->lines[line_start + li];
        int ly = ln->y - st->scroll_y;
        uint32_t si;

        if (ly + ln->height < clip_top - 8) continue;
        if (ly > clip_bot + 8) break;

        for (si = 0; si < ln->seg_count; si++) {
            const LayoutSeg* seg = &lo->segs[ln->seg_start + si];
            int sx = seg->x;

            if ((seg->style & RUN_IMAGE) && seg->img_idx >= 0) {
                const DocImage* im = &doc->images[seg->img_idx];
                int iy = ly + ln->baseline - seg->h;
                if (iy < ly) iy = ly;
                if (!im->load_failed && im->width > 0 && im->height > 0 &&
                    render_draw_cached_image(hdc, doc, seg->img_idx, sx, iy, seg->w, seg->h,
                                             clip_top, clip_bot, st->fast_interactive, st->is_print)) {
                    draw_frame_rect(hdc, sx, iy, seg->w, seg->h, th->tbl_border);
                } else {
                    const CachedFont* cf = font_cache_for_run(fc, hdc, RUN_ITALIC, 0, 1);
                    RECT trc = { sx + font_scale_px(fc, 8), iy, sx + seg->w - font_scale_px(fc, 6), iy + seg->h };
                    WCHAR label[128];
                    if (cur_hf != cf->hfont) {
                        HGDIOBJ prev = SelectObject(hdc, cf->hfont);
                        if (!saved_hf) saved_hf = prev;
                        cur_hf = cf->hfont;
                    }
                    draw_round_box(hdc, sx, iy, seg->w, seg->h, 5, th->code_bg, th->code_border);
                    SetTextColor(hdc, th->fg_muted);
                    xp_wcscpy_s(label, 128, L"[IMG] ");
                    xp_wcscat_s(label, 128, doc->pool.data + im->alt_off);
                    DrawTextW(hdc, label, -1, &trc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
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

                /* Binary search O(log M) for find matches intersecting math segment */
                if (st->matches && st->match_count > 0) {
                    int lo_m = 0, hi_m = st->match_count, m;
                    uint32_t seg_end = seg->flat_pos + seg->text_len;
                    while (lo_m < hi_m) {
                        int mid = lo_m + (hi_m - lo_m) / 2;
                        if (st->matches[mid].flat_start + st->matches[mid].flat_len <= seg->flat_pos) lo_m = mid + 1;
                        else hi_m = mid;
                    }
                    for (m = lo_m; m < st->match_count && st->matches[m].flat_start < seg_end; m++) {
                        fill_solid(hdc, sx, top_y, seg->w, seg->h,
                                   (m == st->cur_match) ? th->find_cur_bg : th->find_bg);
                        break;
                    }
                }

                if (st->anno && st->anno->hl_count > 0) {
                    uint32_t ai;
                    uint32_t seg_end = seg->flat_pos + seg->text_len;
                    for (ai = 0; ai < st->anno->hl_count; ai++) {
                        const AnnoHighlight* hl = &st->anno->highlights[ai];
                        if (hl->flat_end <= seg->flat_pos || hl->flat_start >= seg_end) continue;
                        if (hl->flags & ANNO_STYLE_BG) {
                            RECT brc = { sx, top_y, sx + seg->w, top_y + seg->h };
                            xp_alpha_fill_rect(hdc, &brc, hl->color, th->is_dark ? 110 : 235);
                        }
                        if (hl->flags & ANNO_STYLE_FG) fg = hl->color;
                    }
                }

                if (saved_hf) {
                    SelectObject(hdc, saved_hf);
                    saved_hf = NULL;
                    cur_hf = NULL;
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
                int pad = (seg->style & (RUN_CODE | RUN_KBD)) ? code_pad : 0;
                int ty = ly + ln->baseline - cf->tm_ascent;
                const WCHAR* txt = doc->pool.data + seg->text_off;
                COLORREF fg = th->fg;

                if (cur_hf != cf->hfont) {
                    HGDIOBJ prev = SelectObject(hdc, cf->hfont);
                    if (!saved_hf) saved_hf = prev;
                    cur_hf = cf->hfont;
                }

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

                draw_text_with_anno_fg(hdc, fc, cf, sx + pad, ty, txt, seg->text_len,
                                       seg->flat_pos, log_px, fg, st);

                if ((seg->style & RUN_LINK) && !hover_link && !(seg->style & RUN_FOOTNOTE_REF)) {
                    int uy = ty + cf->tm_ascent + 2;
                    draw_line(hdc, sx + pad, uy, sx + seg->w - pad, uy, 1, th->link);
                }

                draw_text_overlays(hdc, txt, seg->text_len, seg->flat_pos,
                                   sx + pad, ty, cf->tm_height, th, st, 0);
            }
        }
    }
    if (saved_hf) SelectObject(hdc, saved_hf);
}

void render_eyedropper_rect(int view_w, int view_h, int scroll_w,
                            const FontCache* fc, int ex, int ey, RECT* out_rc) {
    int bw = font_scale_px(fc, 108);
    int bh = font_scale_px(fc, 30);
    int bx = ex + font_scale_px(fc, 16);
    int by = ey + font_scale_px(fc, 16);
    if (bx + bw > view_w - scroll_w - 6) bx = ex - bw - font_scale_px(fc, 12);
    if (by + bh > view_h - 6) by = ey - bh - font_scale_px(fc, 12);
    if (bx < 4) bx = 4;
    if (by < 4) by = 4;
    out_rc->left   = bx;
    out_rc->top    = by;
    out_rc->right  = bx + bw;
    out_rc->bottom = by + bh;
}

void render_eyedropper_badge(HDC hdc, int view_w, int view_h, int scroll_w,
                             const Theme* th, FontCache* fc,
                             int ex, int ey, COLORREF col) {
    static const WCHAR HEXW[] = L"0123456789ABCDEF";
    BYTE r = GetRValue(col), g = GetGValue(col), b = GetBValue(col);
    WCHAR hex[10];
    RECT brc, trc;
    int bw, bh, sw;
    const CachedFont* cf = font_cache_get(fc, hdc, 1, 12, 1, 0, 0, 0);
    HGDIOBJ of;

    render_eyedropper_rect(view_w, view_h, scroll_w, fc, ex, ey, &brc);
    bw = brc.right - brc.left;
    bh = brc.bottom - brc.top;
    sw = font_scale_px(fc, 18);

    hex[0] = L'#';
    hex[1] = HEXW[r >> 4]; hex[2] = HEXW[r & 15];
    hex[3] = HEXW[g >> 4]; hex[4] = HEXW[g & 15];
    hex[5] = HEXW[b >> 4]; hex[6] = HEXW[b & 15];
    hex[7] = 0;

    SetBkMode(hdc, TRANSPARENT);
    draw_round_box(hdc, brc.left, brc.top, bw, bh, 6, th->status_bg, th->status_border);
    draw_round_box(hdc, brc.left + font_scale_px(fc, 6), brc.top + (bh - sw) / 2, sw, sw, 4, col, th->fg_muted);
    of = SelectObject(hdc, cf->hfont);
    SetTextColor(hdc, th->fg);
    trc.left   = brc.left + font_scale_px(fc, 10) + sw;
    trc.top    = brc.top;
    trc.right  = brc.right - font_scale_px(fc, 4);
    trc.bottom = brc.bottom;
    DrawTextW(hdc, hex, 7, &trc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(hdc, of);
}

/* Color-batched syntax line painter using ExtTextOutW(..., lpDx):
 * groups all tokens sharing the same syntax color into a single Win32 GDI call (~4-5/line vs ~28!). */
static void render_code_line_highlighted(HDC hdc, const CachedFont* cf, const Theme* th,
                                         SynLang lang, const WCHAR* txt, uint32_t text_len,
                                         uint8_t start_state, int code_x, int ty, int x_right) {
    SynSpan spans[128];
    int span_x[128], span_w[128];
    uint8_t st_copy = start_state;
    int sc = syn_tokenize_line(lang, txt, text_len, &st_copy, spans, 128);
    uint32_t col_mask = 0;
    int cx = code_x;
    int vis_sc = 0;
    int all_fast = cf->has_widths ? 1 : 0;
    int k;

    for (k = 0; k < sc; k++) {
        const WCHAR* tok = txt + spans[k].start;
        int tlen = (int)spans[k].len;
        int tw = all_fast ? cached_font_measure_fast(cf, tok, tlen) : -1;
        uint8_t tt = spans[k].type;
        if (tt >= 12) tt = SYN_NORMAL;
        if (tw < 0) {
            SIZE ssz = { 0, 0 };
            all_fast = 0;
            GetTextExtentPoint32W(hdc, tok, tlen, &ssz);
            tw = ssz.cx;
        }
        span_x[k] = cx;
        span_w[k] = tw;
        if (tlen > 0) {
            int j, has_vis = 0;
            for (j = 0; j < tlen; j++) {
                if (tok[j] != L' ') { has_vis = 1; break; }
            }
            if (has_vis) col_mask |= (1u << tt);
        }
        cx += tw;
        vis_sc = k + 1;
        if (cx > x_right) break;
    }

    if (all_fast && text_len <= 256) {
        WCHAR bch[256];
        INT   bdx[256];
        int tt;
        for (tt = 0; tt < 12; tt++) {
            int out_n = 0, bx = 0, cur_x = 0;
            if (!(col_mask & (1u << tt))) continue;
            for (k = 0; k < vis_sc; k++) {
                uint8_t stt = spans[k].type;
                const WCHAR* tok;
                int tlen, j, has_vis = 0;
                if (stt >= 12) stt = SYN_NORMAL;
                if ((int)stt != tt) continue;
                tok = txt + spans[k].start;
                tlen = (int)spans[k].len;
                for (j = 0; j < tlen; j++) {
                    if (tok[j] != L' ') { has_vis = 1; break; }
                }
                if (!has_vis) continue;
                if (out_n + tlen > 256) break;
                if (out_n == 0) {
                    bx = span_x[k];
                    cur_x = bx;
                } else {
                    bdx[out_n - 1] += (span_x[k] - cur_x);
                    cur_x = span_x[k];
                }
                for (j = 0; j < tlen; j++) {
                    WCHAR ch = tok[j];
                    int cw = (ch >= 0x20 && ch <= 0x7E) ? (int)cf->ascii_w[ch - 0x20] : (int)cf->cjk_w;
                    bch[out_n] = ch;
                    bdx[out_n] = cw;
                    out_n++;
                }
                cur_x += span_w[k];
            }
            if (out_n > 0) {
                SetTextColor(hdc, th->syn_colors[tt]);
                ExtTextOutW(hdc, bx, ty, 0, NULL, bch, (UINT)out_n, bdx);
            }
        }
    } else {
        for (k = 0; k < vis_sc; k++) {
            uint8_t tt = spans[k].type;
            const WCHAR* tok = txt + spans[k].start;
            int tlen = (int)spans[k].len;
            if (tt >= 12) tt = SYN_NORMAL;
            if (tt != SYN_NORMAL || tlen > 1 || tok[0] != L' ') {
                SetTextColor(hdc, th->syn_colors[tt]);
                ExtTextOutW(hdc, span_x[k], ty, 0, NULL, tok, (UINT)tlen, NULL);
            }
        }
    }
}

void render_document(HDC hdc, int view_w, int view_h,
                     const MdDoc* doc, const DocLayout* lo,
                     const Theme* th, FontCache* fc,
                     const RenderViewState* st) {
    uint32_t bi;
    int cx0 = 0, cy0 = 0, cx1 = view_w, cy1 = view_h;
    int saved_clip = 0;

    if (st->has_clip) {
        cx0 = st->clip_rc.left;
        cy0 = st->clip_rc.top;
        cx1 = st->clip_rc.right;
        cy1 = st->clip_rc.bottom;
        if (cx0 < 0) cx0 = 0;
        if (cy0 < 0) cy0 = 0;
        if (cx1 > view_w) cx1 = view_w;
        if (cy1 > view_h) cy1 = view_h;
        if (cx1 <= cx0 || cy1 <= cy0) return;
        saved_clip = SaveDC(hdc);
        IntersectClipRect(hdc, cx0, cy0, cx1, cy1);
    }

    SetBkMode(hdc, TRANSPARENT);
    {
        int is_sb_only = (st->has_clip && st->scroll_w > 0 && cx0 >= view_w - st->scroll_w);
        if (!(is_sb_only && lo && lo->total_height > view_h)) {
            if (!render_bg_image(hdc, view_w, view_h, cx0, cy0, cx1 - cx0, cy1 - cy0, th, st)) {
                fill_solid(hdc, cx0, cy0, cx1 - cx0, cy1 - cy0, th->bg);
            }
        }
    }

    if (!doc || !lo || lo->block_count == 0) {
        if (saved_clip) RestoreDC(hdc, saved_clip);
        return;
    }

    /* Skip document content entirely if only repainting the right scrollbar strip! */
    if (!(st->has_clip && st->scroll_w > 0 && cx0 >= view_w - st->scroll_w)) {
        int q_scroll = st->scroll_y + cy0 - 16;
        if (q_scroll < 0) q_scroll = 0;
        bi = layout_first_visible_block(lo, q_scroll);

        for (; bi < lo->block_count; bi++) {
            const LayoutBlock* lb = &lo->blocks[bi];
            const DocBlock* db = &doc->blocks[lb->doc_block_idx];
            int top = lb->y_top - st->scroll_y;
            int bot = lb->y_bottom - st->scroll_y;

            if (top > cy1 + 16) break;
            if (bot < cy0 - 16) continue;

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
                        HGDIOBJ ob = SelectObject(hdc, GetStockObject(DC_BRUSH));
                        HGDIOBJ op = SelectObject(hdc, GetStockObject(DC_PEN));
                        SetDCBrushColor(hdc, th->fg_muted);
                        SetDCPenColor(hdc, th->fg_muted);
                        Ellipse(hdc, marker_x - r, cy - r, marker_x + r + 1, cy + r + 1);
                        SelectObject(hdc, ob); SelectObject(hdc, op);
                    } else if (db->list_depth % 3 == 2) {
                        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                        HGDIOBJ op = SelectObject(hdc, GetStockObject(DC_PEN));
                        SetDCPenColor(hdc, th->fg_muted);
                        Ellipse(hdc, marker_x - r, cy - r, marker_x + r + 1, cy + r + 1);
                        SelectObject(hdc, ob); SelectObject(hdc, op);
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
                                  db->quote_depth > 0, 0, th, fc, st, cy0, cy1);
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

                    if (!st->is_print) {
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

                li = 0;
                if (lb->line_count > 16) {
                    uint32_t lo_i = 0, hi_i = lb->line_count;
                    int min_y = st->scroll_y + cy0 - 4;
                    while (lo_i < hi_i) {
                        uint32_t mid = lo_i + (hi_i - lo_i) / 2;
                        const LayoutLine* mln = &lo->lines[lb->line_start + mid];
                        if (mln->y + mln->height < min_y) lo_i = mid + 1;
                        else hi_i = mid;
                    }
                    li = lo_i;
                }
                for (; li < lb->line_count; li++) {
                    const LayoutLine* ln = &lo->lines[lb->line_start + li];
                    int ly = ln->y - st->scroll_y;
                    if (ly + ln->height < cy0 - 4) continue;
                    if (ly > cy1 + 4) break;
                    if (ln->code_line_idx < 0) continue;

                    {
                        const DocCodeLine* cl = &doc->code_lines[ln->code_line_idx];
                        const WCHAR* txt = doc->pool.data + cl->text_off;
                        int ty = ly + ln->baseline - cf->tm_ascent;
                        WCHAR lnum[16];
                        int lnum_len = xp_int_to_wstr(ln->code_line_num, lnum, 16);
                        int lnum_w = cached_font_measure_fast(cf, lnum, lnum_len);
                        if (lnum_w < 0) {
                            SIZE nsz = {0, 0};
                            GetTextExtentPoint32W(hdc, lnum, lnum_len, &nsz);
                            lnum_w = nsz.cx;
                        }
                        SetTextColor(hdc, th->code_gutter_fg);
                        ExtTextOutW(hdc, lb->x_left + lb->code_gutter_w - lnum_w - font_scale_px(fc, 8),
                                    ty, 0, NULL, lnum, (UINT)lnum_len, NULL);

                        draw_text_overlays(hdc, txt, cl->text_len, ln->flat_pos,
                                           code_x, ty, cf->tm_height, th, st, 1);

                        if (cl->text_len > 0) {
                            if (db->syn_lang != SYN_LANG_NONE) {
                                render_code_line_highlighted(hdc, cf, th, (SynLang)db->syn_lang,
                                                             txt, cl->text_len, cl->start_state,
                                                             code_x, ty, lb->x_right);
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
            } else if (db->type == BLK_DIAGRAM) {
                const CachedFont* cf = font_cache_get(fc, hdc, 1, 13, 0, 0, 0, 0);
                const CachedFont* hf = font_cache_get(fc, hdc, 0, 12, 1, 0, 0, 0);
                const WCHAR* lang_s  = (db->extra_len > 0) ? (doc->pool.data + db->extra_off) : L"mermaid";
                const WCHAR* src_s   = (db->diag_src_len > 0) ? (doc->pool.data + db->diag_src_off) : L"";
                const DiagScene* sc  = diagram_cache_get(lang_s, db->extra_len, src_s, db->diag_src_len, th, hdc, fc);
                DiagTheme dth;
                int bw = lb->x_right - lb->x_left;
                int bh = bot - top;
                int hdr_h = lb->code_header_h;
                int saved = SaveDC(hdc);

                diagram_theme_from_app(&dth, th);
                draw_round_box(hdc, lb->x_left, top, bw, bh, 6, th->code_bg, th->code_border);
                fill_solid(hdc, lb->x_left + 1, top + 1, bw - 2, hdr_h - 1, th->code_hdr_bg);
                draw_line(hdc, lb->x_left, top + hdr_h, lb->x_right, top + hdr_h, 1, th->code_border);

                /* Header title + toolbar buttons ([Zoom] [SVG] [Source/Graph] [Copy]) */
                {
                    HGDIOBJ of = SelectObject(hdc, hf->hfont);
                    const WCHAR* title = diagram_type_name((DiagramType)db->diag_type);
                    int is_blk_hover = (st->hover_diag_blk == (int32_t)lb->doc_block_idx);
                    SetTextColor(hdc, th->link);
                    ExtTextOutW(hdc, lb->x_left + font_scale_px(fc, 12),
                                top + (hdr_h - hf->tm_height) / 2, 0, NULL, title, (UINT)xp_wcslen(title), NULL);

                    /* [Copy] button */
                    if (!st->is_print) {
                        RECT brc = lb->copy_btn_rc;
                        int is_h = (st->hover_copy_blk == (int32_t)lb->doc_block_idx);
                        int is_c = (st->copied_blk == (int32_t)lb->doc_block_idx);
                        const WCHAR* blbl = is_c ? i18n_get(STR_CODE_COPIED) : i18n_get(STR_CODE_COPY);
                        brc.top -= st->scroll_y; brc.bottom -= st->scroll_y;
                        draw_round_box(hdc, brc.left, brc.top, brc.right - brc.left, brc.bottom - brc.top, 4,
                                       is_h ? th->code_btn_hover : th->code_btn_bg, th->code_border);
                        SetTextColor(hdc, is_c ? th->admon_title[ADMON_TIP] : th->fg);
                        DrawTextW(hdc, blbl, -1, &brc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                    }
                    /* [Source / Graph] toggle button */
                    if (!st->is_print && lb->diag_btn_src_rc.right > lb->diag_btn_src_rc.left) {
                        RECT brc = lb->diag_btn_src_rc;
                        int is_h = is_blk_hover && (st->hover_diag_btn == DIAG_BTN_SOURCE);
                        const WCHAR* blbl = db->diag_show_source ? i18n_get(STR_DIAG_VIEW_GRAPH) : i18n_get(STR_DIAG_VIEW_SOURCE);
                        brc.top -= st->scroll_y; brc.bottom -= st->scroll_y;
                        draw_round_box(hdc, brc.left, brc.top, brc.right - brc.left, brc.bottom - brc.top, 4,
                                       is_h ? th->code_btn_hover : th->code_btn_bg, th->code_border);
                        SetTextColor(hdc, th->fg);
                        DrawTextW(hdc, blbl, -1, &brc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                    }
                    /* [SVG] button */
                    if (!st->is_print && lb->diag_btn_svg_rc.right > lb->diag_btn_svg_rc.left) {
                        RECT brc = lb->diag_btn_svg_rc;
                        int is_h = is_blk_hover && (st->hover_diag_btn == DIAG_BTN_SVG);
                        const WCHAR* blbl = i18n_get(STR_DIAG_EXPORT_SVG);
                        brc.top -= st->scroll_y; brc.bottom -= st->scroll_y;
                        draw_round_box(hdc, brc.left, brc.top, brc.right - brc.left, brc.bottom - brc.top, 4,
                                       is_h ? th->code_btn_hover : th->code_btn_bg, th->code_border);
                        SetTextColor(hdc, th->fg);
                        DrawTextW(hdc, blbl, -1, &brc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                    }
                    /* [Zoom] viewer button */
                    if (!st->is_print && lb->diag_btn_zoom_rc.right > lb->diag_btn_zoom_rc.left) {
                        RECT brc = lb->diag_btn_zoom_rc;
                        int is_h = is_blk_hover && (st->hover_diag_btn == DIAG_BTN_ZOOM);
                        const WCHAR* blbl = i18n_get(STR_DIAG_ZOOM_VIEWER);
                        brc.top -= st->scroll_y; brc.bottom -= st->scroll_y;
                        draw_round_box(hdc, brc.left, brc.top, brc.right - brc.left, brc.bottom - brc.top, 4,
                                       is_h ? th->code_btn_hover : th->code_btn_bg, th->code_border);
                        SetTextColor(hdc, th->link);
                        DrawTextW(hdc, blbl, -1, &brc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                    }
                    SelectObject(hdc, of);
                }

                IntersectClipRect(hdc, lb->x_left + 1, top + hdr_h + 1, lb->x_right - 1, bot - 1);

                if (lb->diag_mode == 0 && sc && !sc->has_error && !sc->unsupported) {
                    if (st->is_print) {
                        diagram_render_hdc(hdc, sc, &dth, fc,
                                           lb->diag_draw_x, lb->diag_draw_y - st->scroll_y,
                                           lb->diag_draw_w, lb->diag_draw_h, 1);
                    } else {
                        diagram_render_cached_hdc_ex(hdc, sc, &dth, fc,
                                                     lb->diag_draw_x, lb->diag_draw_y - st->scroll_y,
                                                     lb->diag_draw_w, lb->diag_draw_h,
                                                     st->fast_interactive);
                    }
                } else {
                    int body_top = top + hdr_h;
                    if (lb->diag_banner_h > 0) {
                        HGDIOBJ of = SelectObject(hdc, hf->hfont);
                        int adm = (lb->diag_mode == 2) ? ADMON_CAUTION : ADMON_WARNING;
                        fill_solid(hdc, lb->x_left + 1, body_top, bw - 2, lb->diag_banner_h, th->admon_bg[adm]);
                        draw_line(hdc, lb->x_left + 1, body_top + lb->diag_banner_h - 1,
                                  lb->x_right - 1, body_top + lb->diag_banner_h - 1, 1, th->admon_bar[adm]);
                        SetTextColor(hdc, th->admon_title[adm]);
                        if (lb->diag_mode == 2 && sc) {
                            WCHAR hdr[128], n1[16], n2[16];
                            xp_int_to_wstr(sc->error_line, n1, 16);
                            xp_int_to_wstr(sc->error_col, n2, 16);
                            xp_wcscpy_s(hdr, 128, i18n_get(STR_DIAG_PARSE_ERR));
                            xp_wcscat_s(hdr, 128, L" (L");
                            xp_wcscat_s(hdr, 128, n1);
                            xp_wcscat_s(hdr, 128, L":C");
                            xp_wcscat_s(hdr, 128, n2);
                            xp_wcscat_s(hdr, 128, L")");
                            ExtTextOutW(hdc, lb->x_left + font_scale_px(fc, 12), body_top + font_scale_px(fc, 6),
                                        0, NULL, hdr, (UINT)xp_wcslen(hdr), NULL);
                            SetTextColor(hdc, th->fg);
                            ExtTextOutW(hdc, lb->x_left + font_scale_px(fc, 12),
                                        body_top + hf->tm_height + font_scale_px(fc, 8),
                                        0, NULL, sc->error_msg, (UINT)xp_wcslen(sc->error_msg), NULL);
                        } else {
                            const WCHAR* umsg = i18n_get(STR_DIAG_UNSUPPORTED);
                            ExtTextOutW(hdc, lb->x_left + font_scale_px(fc, 12),
                                        body_top + (lb->diag_banner_h - hf->tm_height) / 2,
                                        0, NULL, umsg, (UINT)xp_wcslen(umsg), NULL);
                        }
                        SelectObject(hdc, of);
                        body_top += lb->diag_banner_h;
                    }

                    /* Render raw source lines (with line numbers + optional error line tint) */
                    draw_line(hdc, lb->x_left + lb->code_gutter_w, body_top,
                              lb->x_left + lb->code_gutter_w, bot - 1, 1, th->code_border);
                    SelectObject(hdc, cf->hfont);
                    {
                        int code_x = lb->x_left + lb->code_gutter_w + font_scale_px(fc, 10);
                        uint32_t li = 0;
                        if (lb->line_count > 16) {
                            uint32_t lo_i = 0, hi_i = lb->line_count;
                            int min_y = st->scroll_y + cy0 - 4;
                            while (lo_i < hi_i) {
                                uint32_t mid = lo_i + (hi_i - lo_i) / 2;
                                const LayoutLine* mln = &lo->lines[lb->line_start + mid];
                                if (mln->y + mln->height < min_y) lo_i = mid + 1;
                                else hi_i = mid;
                            }
                            li = lo_i;
                        }
                        for (; li < lb->line_count; li++) {
                            const LayoutLine* ln = &lo->lines[lb->line_start + li];
                            int ly = ln->y - st->scroll_y;
                            if (ly + ln->height < cy0 - 4) continue;
                            if (ly > cy1 + 4) break;
                            if (ln->code_line_idx < 0) continue;
                            if (lb->diag_mode == 2 && ln->code_line_num == lb->diag_error_line) {
                                fill_solid(hdc, lb->x_left + 1, ly, bw - 2, ln->height, th->admon_bg[ADMON_CAUTION]);
                            }
                            {
                                const DocCodeLine* cl = &doc->code_lines[ln->code_line_idx];
                                const WCHAR* txt = doc->pool.data + cl->text_off;
                                int ty = ly + ln->baseline - cf->tm_ascent;
                                WCHAR lnum[16];
                                int lnum_len = xp_int_to_wstr(ln->code_line_num, lnum, 16);
                                int lnum_w = cached_font_measure_fast(cf, lnum, lnum_len);
                                if (lnum_w < 0) {
                                    SIZE nsz = { 0, 0 };
                                    GetTextExtentPoint32W(hdc, lnum, lnum_len, &nsz);
                                    lnum_w = nsz.cx;
                                }
                                SetTextColor(hdc, th->code_gutter_fg);
                                ExtTextOutW(hdc, lb->x_left + lb->code_gutter_w - lnum_w - font_scale_px(fc, 8),
                                            ty, 0, NULL, lnum, (UINT)lnum_len, NULL);
                                draw_text_overlays(hdc, txt, cl->text_len, ln->flat_pos,
                                                   code_x, ty, cf->tm_height, th, st, 1);
                                if (cl->text_len > 0) {
                                    SetTextColor(hdc, th->fg);
                                    ExtTextOutW(hdc, code_x, ty, 0, NULL, txt, (UINT)cl->text_len, NULL);
                                }
                                draw_text_overlays(hdc, txt, cl->text_len, ln->flat_pos,
                                                   code_x, ty, cf->tm_height, th, st, 0);
                            }
                        }
                    }
                }
                RestoreDC(hdc, saved);
            } else if (db->type == BLK_TABLE) {
                uint32_t ci = 0;
                if (lb->cell_count > 16) {
                    uint32_t lo_i = 0, hi_i = lb->cell_count;
                    int min_y = st->scroll_y + cy0 - 4;
                    while (lo_i < hi_i) {
                        uint32_t mid = lo_i + (hi_i - lo_i) / 2;
                        const LayoutCellBox* mcb = &lo->cells[lb->cell_start + mid];
                        if (mcb->y + mcb->h < min_y) lo_i = mid + 1;
                        else hi_i = mid;
                    }
                    ci = lo_i;
                }
                for (; ci < lb->cell_count; ci++) {
                    const LayoutCellBox* cb = &lo->cells[lb->cell_start + ci];
                    int cy = cb->y - st->scroll_y;
                    uint32_t row_idx = (lb->col_count > 0) ? (ci / lb->col_count) : 0;
                    COLORREF cell_bg;

                    if (cy + cb->h < cy0 - 4) continue;
                    if (cy > cy1 + 4) break;

                    if (cb->is_header) cell_bg = th->tbl_hdr_bg;
                    else if (row_idx % 2 == 0) cell_bg = th->tbl_zebra_bg;
                    else cell_bg = th->bg;

                    fill_solid(hdc, cb->x, cy, cb->w, cb->h, cell_bg);
                    draw_frame_rect(hdc, cb->x, cy, cb->w + 1, cb->h + 1, th->tbl_border);

                    render_rich_lines(hdc, doc, lo, cb->line_start, cb->line_count,
                                      0, 0, cb->is_header, th, fc, st, cy0, cy1);
                }
            }
        }
        render_anno_strokes(hdc, view_w, view_h, cy0, cy1, lo, fc, st);
    }

    if (!st->has_clip || st->scroll_w <= 0 || cx1 > view_w - st->scroll_w) {
        render_doc_scrollbar(hdc, view_w, view_h, lo, th, fc, st);
    }

    if (st->eyedrop_active) {
        render_eyedropper_badge(hdc, view_w, view_h, st->scroll_w, th, fc,
                                st->eyedrop_x, st->eyedrop_y, st->eyedrop_color);
    }
    if (saved_clip) RestoreDC(hdc, saved_clip);
}

int render_doc_scrollbar_metrics(int view_h, int total_h, int scroll_y, int dpi,
                                 int* out_thumb_y, int* out_thumb_h) {
    int pad = 2;
    int min_th, th, max_scroll, travel, ty;
    if (total_h <= view_h || view_h <= pad * 2 + 8) return 0;
    min_th = MulDiv(32, dpi > 0 ? dpi : 96, 96);
    if (min_th > view_h / 2) min_th = view_h / 2;
    th = MulDiv(view_h - pad * 2, view_h, total_h);
    if (th < min_th) th = min_th;
    if (th > view_h - pad * 2) th = view_h - pad * 2;
    max_scroll = total_h - view_h;
    travel = (view_h - pad * 2) - th;
    if (travel < 0) travel = 0;
    if (scroll_y < 0) scroll_y = 0;
    if (scroll_y > max_scroll) scroll_y = max_scroll;
    ty = pad + (max_scroll > 0 ? MulDiv(scroll_y, travel, max_scroll) : 0);
    if (out_thumb_y) *out_thumb_y = ty;
    if (out_thumb_h) *out_thumb_h = th;
    return 1;
}

static COLORREF sb_blend(COLORREF a, COLORREF b, int pct_b) {
    int pa = 100 - pct_b;
    int r = (GetRValue(a) * pa + GetRValue(b) * pct_b) / 100;
    int g = (GetGValue(a) * pa + GetGValue(b) * pct_b) / 100;
    int bl = (GetBValue(a) * pa + GetBValue(b) * pct_b) / 100;
    return RGB(r, g, bl);
}

static void render_doc_scrollbar(HDC hdc, int view_w, int view_h,
                                 const DocLayout* lo, const Theme* th,
                                 const FontCache* fc, const RenderViewState* st) {
    int sb_w = st->scroll_w;
    int ty = 0, th_px = 0;
    int tx, tw, rad;
    COLORREF track_col, thumb_col;

    if (sb_w <= 0 || !lo) return;
    if (!render_doc_scrollbar_metrics(view_h, lo->total_height, st->scroll_y, fc->dpi, &ty, &th_px)) {
        return;
    }

    /* Subtle themed track seamlessly matching Light / Dark / Sepia / Custom Reading Background */
    track_col = sb_blend(th->bg, th->is_dark ? RGB(255, 255, 255) : RGB(0, 0, 0), th->is_dark ? 5 : 4);
    fill_solid(hdc, view_w - sb_w, 0, sb_w, view_h, track_col);
    draw_line(hdc, view_w - sb_w, 0, view_w - sb_w, view_h, 1,
              sb_blend(th->bg, th->hr, 65));

    if (st->sb_dragging) {
        thumb_col = th->link;
    } else if (st->sb_hover) {
        thumb_col = sb_blend(th->bg, th->fg_muted, 82);
    } else {
        thumb_col = sb_blend(th->bg, th->fg_muted, th->is_dark ? 48 : 42);
    }

    tx = view_w - sb_w + 3;
    tw = sb_w - 5;
    if (tw < 4) { tx = view_w - sb_w + 1; tw = sb_w - 2; }
    rad = tw;
    draw_round_box(hdc, tx, ty, tw, th_px, rad, thumb_col, thumb_col);
}

/* Reusable persistent 32-bit scratch DIB for curved translucent marker strokes (zero per-frame alloc!) */
typedef struct StrokeScratch {
    HDC       dc;
    HBITMAP   bmp;
    HGDIOBJ   old_bmp;
    uint32_t* bits;
    int       w;
    int       h;
} StrokeScratch;

static StrokeScratch g_stroke_scratch = { 0 };

static void free_stroke_scratch(void) {
    if (g_stroke_scratch.dc) {
        if (g_stroke_scratch.old_bmp) SelectObject(g_stroke_scratch.dc, g_stroke_scratch.old_bmp);
        if (g_stroke_scratch.bmp) DeleteObject(g_stroke_scratch.bmp);
        DeleteDC(g_stroke_scratch.dc);
    }
    memset(&g_stroke_scratch, 0, sizeof(g_stroke_scratch));
}

void render_cleanup_resources(void) {
    free_stroke_scratch();
    render_img_cache_clear();
    diagram_bmp_cache_clear();
    diagram_cache_clear();
}

static int ensure_stroke_scratch(HDC ref_dc, int need_w, int need_h) {
    int nw, nh;
    BITMAPINFO bmi;
    void* bits = NULL;
    HBITMAP sbmp;
    HDC sdc;

    if (g_stroke_scratch.dc && g_stroke_scratch.bits &&
        g_stroke_scratch.w >= need_w && g_stroke_scratch.h >= need_h) {
        return 1;
    }
    nw = need_w > g_stroke_scratch.w ? ((need_w + 127) & ~127) : g_stroke_scratch.w;
    nh = need_h > g_stroke_scratch.h ? ((need_h + 127) & ~127) : g_stroke_scratch.h;
    if (nw < 256) nw = 256;
    if (nh < 128) nh = 128;

    free_stroke_scratch();
    sdc = CreateCompatibleDC(ref_dc);
    if (!sdc) return 0;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = nw;
    bmi.bmiHeader.biHeight      = -nh;
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    sbmp = CreateDIBSection(ref_dc, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!sbmp || !bits) {
        if (sbmp) DeleteObject(sbmp);
        DeleteDC(sdc);
        return 0;
    }
    g_stroke_scratch.dc      = sdc;
    g_stroke_scratch.bmp     = sbmp;
    g_stroke_scratch.old_bmp = SelectObject(sdc, sbmp);
    g_stroke_scratch.bits    = (uint32_t*)bits;
    g_stroke_scratch.w       = nw;
    g_stroke_scratch.h       = nh;
    return 1;
}

/* Overlay freehand reading brush & translucent marker strokes */
static void render_anno_strokes(HDC hdc, int view_w, int view_h,
                                int clip_top, int clip_bot,
                                const DocLayout* lo, const FontCache* fc,
                                const RenderViewState* st) {
    uint32_t si;
    int dpi = fc->dpi > 0 ? fc->dpi : 96;
    int zoom = fc->zoom_pct > 0 ? fc->zoom_pct : 100;

    if (!st->anno || st->anno->stroke_count == 0) return;

    for (si = 0; si < st->anno->stroke_count; si++) {
        const AnnoStroke* s = &st->anno->strokes[si];
        int sw, min_sy, max_sy;
        POINT stack_pts[128];
        POINT* pts = stack_pts;
        uint32_t k;
        LOGBRUSH lb;
        HPEN pen;

        if (s->pt_count == 0) continue;
        sw = font_scale_px(fc, s->width_px);
        if (sw < 1) sw = 1;

        min_sy = anno_from_logical10(s->min_y, dpi, zoom) - st->scroll_y;
        max_sy = anno_from_logical10(s->max_y, dpi, zoom) - st->scroll_y;
        if (max_sy + sw < clip_top - 4 || min_sy - sw > clip_bot + 4) continue;

        if (s->pt_count > 128) {
            pts = (POINT*)xp_malloc(s->pt_count * sizeof(POINT));
            if (!pts) continue;
        }
        for (k = 0; k < s->pt_count; k++) {
            pts[k].x = lo->content_x + anno_from_logical10(s->pts[k].x, dpi, zoom);
            pts[k].y = anno_from_logical10(s->pts[k].y, dpi, zoom) - st->scroll_y;
        }

        if (s->alpha >= 250) {
            HGDIOBJ op;
            lb.lbStyle = BS_SOLID;
            lb.lbColor = s->color;
            lb.lbHatch = 0;
            pen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND,
                               (DWORD)sw, &lb, 0, NULL);
            if (pen) {
                op = SelectObject(hdc, pen);
                if (s->pt_count == 1) {
                    HGDIOBJ ob = SelectObject(hdc, GetStockObject(DC_BRUSH));
                    int r = sw / 2;
                    if (r < 1) r = 1;
                    SetDCBrushColor(hdc, s->color);
                    Ellipse(hdc, pts[0].x - r, pts[0].y - r, pts[0].x + r + 1, pts[0].y + r + 1);
                    SelectObject(hdc, ob);
                } else {
                    Polyline(hdc, pts, (int)s->pt_count);
                }
                SelectObject(hdc, op);
                DeleteObject(pen);
            }
        } else if (s->pt_count == 2 && (pts[0].y == pts[1].y || pts[0].x == pts[1].x)) {
            /* Ultra-fast path for straight horizontal/vertical translucent markers (zero DIB!) */
            int r = sw / 2;
            RECT mrc;
            if (r < 1) r = 1;
            if (pts[0].y == pts[1].y) {
                int lx = pts[0].x < pts[1].x ? pts[0].x : pts[1].x;
                int rx = pts[0].x < pts[1].x ? pts[1].x : pts[0].x;
                mrc.left = lx - r; mrc.right = rx + r;
                mrc.top = pts[0].y - r; mrc.bottom = pts[0].y + sw - r;
            } else {
                int ty = pts[0].y < pts[1].y ? pts[0].y : pts[1].y;
                int by = pts[0].y < pts[1].y ? pts[1].y : pts[0].y;
                mrc.left = pts[0].x - r; mrc.right = pts[0].x + sw - r;
                mrc.top = ty - r; mrc.bottom = by + r;
            }
            if (mrc.left < 0) mrc.left = 0;
            if (mrc.top < clip_top) mrc.top = clip_top;
            if (mrc.right > view_w) mrc.right = view_w;
            if (mrc.bottom > clip_bot) mrc.bottom = clip_bot;
            if (mrc.right > mrc.left && mrc.bottom > mrc.top) {
                xp_alpha_fill_rect(hdc, &mrc, s->color, s->alpha);
            }
        } else {
            int pad = sw / 2 + 2;
            int bx0 = lo->content_x + anno_from_logical10(s->min_x, dpi, zoom) - pad;
            int bx1 = lo->content_x + anno_from_logical10(s->max_x, dpi, zoom) + pad + 1;
            int by0 = min_sy - pad;
            int by1 = max_sy + pad + 1;
            if (bx0 < 0) bx0 = 0;
            if (by0 < clip_top) by0 = clip_top;
            if (bx1 > view_w) bx1 = view_w;
            if (by1 > clip_bot) by1 = clip_bot;
            if (bx1 > bx0 && by1 > by0) {
                int bw = bx1 - bx0;
                int bh = by1 - by0;
                if (ensure_stroke_scratch(hdc, bw, bh)) {
                    HDC sdc = g_stroke_scratch.dc;
                    int stride = g_stroke_scratch.w;
                    int ry;
                    for (ry = 0; ry < bh; ry++) {
                        memset(g_stroke_scratch.bits + (size_t)ry * (size_t)stride, 0, (size_t)bw * 4);
                    }
                    for (k = 0; k < s->pt_count; k++) {
                        pts[k].x -= bx0;
                        pts[k].y -= by0;
                    }
                    lb.lbStyle = BS_SOLID;
                    lb.lbColor = RGB(255, 255, 255);
                    lb.lbHatch = 0;
                    pen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND,
                                       (DWORD)sw, &lb, 0, NULL);
                    if (pen) {
                        HGDIOBJ op = SelectObject(sdc, pen);
                        if (s->pt_count == 1) {
                            HGDIOBJ ob = SelectObject(sdc, GetStockObject(DC_BRUSH));
                            int r = sw / 2;
                            if (r < 1) r = 1;
                            SetDCBrushColor(sdc, RGB(255, 255, 255));
                            Ellipse(sdc, pts[0].x - r, pts[0].y - r, pts[0].x + r + 1, pts[0].y + r + 1);
                            SelectObject(sdc, ob);
                        } else {
                            Polyline(sdc, pts, (int)s->pt_count);
                        }
                        SelectObject(sdc, op);
                        DeleteObject(pen);
                    }
                    GdiFlush();
                    {
                        uint32_t a = s->alpha;
                        uint32_t pr = ((uint32_t)GetRValue(s->color) * a) / 255u;
                        uint32_t pg = ((uint32_t)GetGValue(s->color) * a) / 255u;
                        uint32_t pb = ((uint32_t)GetBValue(s->color) * a) / 255u;
                        uint32_t premul = (a << 24) | (pr << 16) | (pg << 8) | pb;
                        for (ry = 0; ry < bh; ry++) {
                            uint32_t* row = g_stroke_scratch.bits + (size_t)ry * (size_t)stride;
                            int rx;
                            for (rx = 0; rx < bw; rx++) {
                                if ((row[rx] & 0x00FFFFFFu) != 0) row[rx] = premul;
                            }
                        }
                    }
                    xp_alpha_blit_premul(hdc, bx0, by0, bw, bh, sdc, 0, 0);
                }
            }
        }

        if (pts != stack_pts) xp_free(pts);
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
        /* Zero-allocation streaming TOC pass: avoids per-frame heap malloc/free & DrawTextW overhead */
        uint32_t ti_i;
        int vis_cnt = 0;
        uint8_t hidden_above_level = 255;
        int saved = SaveDC(hdc);
        int pad6  = font_scale_px(fc, 6);
        int pad10 = font_scale_px(fc, 10);
        int pad13 = font_scale_px(fc, 13);
        int chev_w = font_scale_px(fc, 14);
        int chev_r = font_scale_px(fc, 3);
        int ind_step = font_scale_px(fc, 11);
        int base_y = hdr_h + pad6 - st->scroll_y;
        HFONT cur_hf = NULL;
        HGDIOBJ saved_hf = NULL;

        IntersectClipRect(hdc, 0, hdr_h, w - 1, h);

        for (ti_i = 0; ti_i < doc->toc_count; ti_i++) {
            const DocTocItem* ti = &doc->toc[ti_i];
            uint8_t lvl = ti->level;
            uint8_t has_ch;
            int r, iy;

            if (lvl > hidden_above_level) continue;
            hidden_above_level = 255;
            has_ch = (ti_i + 1 < doc->toc_count && doc->toc[ti_i + 1].level > lvl) ? 1 : 0;
            r = vis_cnt++;
            if (has_ch && st->toc_collapsed && ti_i < st->toc_collapsed_cap && st->toc_collapsed[ti_i]) {
                hidden_above_level = lvl;
            }

            iy = base_y + r * item_h;
            if (iy + item_h < hdr_h || iy > h) continue;

            {
                int indent = ((lvl > 1 ? (int)lvl - 1 : 0) * ind_step) + pad10;
                int is_active = ((int)ti_i == st->active_toc);
                int is_hover  = (r == st->hover_vis_row);
                int is_folded = (st->toc_collapsed && ti_i < st->toc_collapsed_cap && st->toc_collapsed[ti_i]);
                const CachedFont* af = (is_active || lvl == 1) ? it_b : it_f;
                const WCHAR* txt = doc->pool.data + ti->text_off;
                int tlen = (int)ti->text_len;
                int tx = indent + chev_w;
                int max_tw = (w - pad10) - tx;
                int fast_w;

                if (is_active) {
                    draw_round_box(hdc, pad6, iy + 1, w - pad13, item_h - 2,
                                   4, th->sidebar_active_bg, th->sidebar_active_bg);
                } else if (is_hover) {
                    draw_round_box(hdc, pad6, iy + 1, w - pad13, item_h - 2,
                                   4, th->sidebar_hover_bg, th->sidebar_hover_bg);
                }

                if (has_ch) {
                    int cx = indent + chev_w / 2 - 1;
                    int cy = iy + item_h / 2;
                    draw_chevron(hdc, cx, cy, chev_r, is_folded ? 0 : 1,
                                 is_active ? th->sidebar_active_fg : th->sidebar_fg_muted);
                }

                if (cur_hf != af->hfont) {
                    HGDIOBJ prev = SelectObject(hdc, af->hfont);
                    if (!saved_hf) saved_hf = prev;
                    cur_hf = af->hfont;
                }
                SetTextColor(hdc, is_active ? th->sidebar_active_fg : (lvl >= 4 ? th->sidebar_fg_muted : th->sidebar_fg));

                fast_w = cached_font_measure_fast(af, txt, tlen);
                if (fast_w >= 0 && fast_w <= max_tw) {
                    ExtTextOutW(hdc, tx, iy + (item_h - af->tm_height) / 2, 0, NULL, txt, (UINT)tlen, NULL);
                } else {
                    RECT trc;
                    trc.left   = tx;
                    trc.top    = iy;
                    trc.right  = w - pad10;
                    trc.bottom = iy + item_h;
                    DrawTextW(hdc, txt, tlen, &trc,
                              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                }
            }
        }

        if (saved_hf) SelectObject(hdc, saved_hf);
        RestoreDC(hdc, saved);

        /* Subtle themed scrollbar thumb for long TOC sidebar */
        {
            int content_h = vis_cnt * item_h + font_scale_px(fc, 16);
            int avail_h = h - hdr_h;
            int ty = 0, th_px = 0;
            if (avail_h > 20 && render_doc_scrollbar_metrics(avail_h, content_h, st->scroll_y, fc->dpi, &ty, &th_px)) {
                int sw = font_scale_px(fc, 5);
                COLORREF scol = sb_blend(th->sidebar_bg, th->sidebar_fg_muted, th->is_dark ? 52 : 42);
                if (sw < 4) sw = 4;
                draw_round_box(hdc, w - sw - 2, hdr_h + ty, sw, th_px, sw, scol, scol);
            }
        }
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
