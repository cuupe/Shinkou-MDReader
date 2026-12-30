#include "diagram.h"

/* =========================================================================
 * Unified Draw Command List Execution Backends:
 *  1. Dynamic GDI+ Anti-Aliased Vector Backend (XP SP0+ WinSxS ~ Win11)
 *     with GdipGetDC ClearType GDI Text Interop (full CJK + XPMath!)
 *  2. 100% Pure Win32 GDI Fallback Backend (bare XP & Vector Print/PDF)
 *  3. Offscreen HBITMAP Renderer (Copy Image & PNG/BMP Export)
 *  4. Standalone SVG 1.1 Vector Exporter (File Export & Inline HTML Embed)
 * ========================================================================= */

typedef int (WINAPI *PFN_GdipCreateFromHDC)(HDC, void**);
typedef int (WINAPI *PFN_GdipDeleteGraphics)(void*);
typedef int (WINAPI *PFN_GdipSetSmoothingMode)(void*, int);
typedef int (WINAPI *PFN_GdipSetPixelOffsetMode)(void*, int);
typedef int (WINAPI *PFN_GdipGetDC)(void*, HDC*);
typedef int (WINAPI *PFN_GdipReleaseDC)(void*, HDC);
typedef int (WINAPI *PFN_GdipSetClipRectI)(void*, int, int, int, int, int);
typedef int (WINAPI *PFN_GdipResetClip)(void*);
typedef int (WINAPI *PFN_GdipCreatePen1)(uint32_t, float, int, void**);
typedef int (WINAPI *PFN_GdipSetPenDashStyle)(void*, int);
typedef int (WINAPI *PFN_GdipSetPenLineJoin)(void*, int);
typedef int (WINAPI *PFN_GdipDeletePen)(void*);
typedef int (WINAPI *PFN_GdipCreateSolidFill)(uint32_t, void**);
typedef int (WINAPI *PFN_GdipDeleteBrush)(void*);
typedef int (WINAPI *PFN_GdipDrawLineI)(void*, void*, int, int, int, int);
typedef int (WINAPI *PFN_GdipDrawLinesI)(void*, void*, const POINT*, int);
typedef int (WINAPI *PFN_GdipDrawBezierI)(void*, void*, int, int, int, int, int, int, int, int);
typedef int (WINAPI *PFN_GdipFillRectangleI)(void*, void*, int, int, int, int);
typedef int (WINAPI *PFN_GdipDrawRectangleI)(void*, void*, int, int, int, int);
typedef int (WINAPI *PFN_GdipFillEllipseI)(void*, void*, int, int, int, int);
typedef int (WINAPI *PFN_GdipDrawEllipseI)(void*, void*, int, int, int, int);
typedef int (WINAPI *PFN_GdipFillPolygonI)(void*, void*, const POINT*, int, int);
typedef int (WINAPI *PFN_GdipDrawPolygonI)(void*, void*, const POINT*, int);
typedef int (WINAPI *PFN_GdipFillPieI)(void*, void*, int, int, int, int, float, float);
typedef int (WINAPI *PFN_GdipDrawPieI)(void*, void*, int, int, int, int, float, float);
typedef int (WINAPI *PFN_GdipCreatePath)(int, void**);
typedef int (WINAPI *PFN_GdipDeletePath)(void*);
typedef int (WINAPI *PFN_GdipAddArcI)(void*, int, int, int, int, float, float);
typedef int (WINAPI *PFN_GdipClosePathFigure)(void*);
typedef int (WINAPI *PFN_GdipFillPath)(void*, void*, void*);
typedef int (WINAPI *PFN_GdipDrawPath)(void*, void*, void*);

typedef struct GdipVecApi {
    int loaded;
    int avail;
    PFN_GdipCreateFromHDC      CreateFromHDC;
    PFN_GdipDeleteGraphics     DeleteGraphics;
    PFN_GdipSetSmoothingMode   SetSmoothingMode;
    PFN_GdipSetPixelOffsetMode SetPixelOffsetMode;
    PFN_GdipGetDC              GetDC;
    PFN_GdipReleaseDC          ReleaseDC;
    PFN_GdipSetClipRectI       SetClipRectI;
    PFN_GdipResetClip          ResetClip;
    PFN_GdipCreatePen1         CreatePen1;
    PFN_GdipSetPenDashStyle    SetPenDashStyle;
    PFN_GdipSetPenLineJoin     SetPenLineJoin;
    PFN_GdipDeletePen          DeletePen;
    PFN_GdipCreateSolidFill    CreateSolidFill;
    PFN_GdipDeleteBrush        DeleteBrush;
    PFN_GdipDrawLineI          DrawLineI;
    PFN_GdipDrawLinesI         DrawLinesI;
    PFN_GdipDrawBezierI        DrawBezierI;
    PFN_GdipFillRectangleI     FillRectangleI;
    PFN_GdipDrawRectangleI     DrawRectangleI;
    PFN_GdipFillEllipseI       FillEllipseI;
    PFN_GdipDrawEllipseI       DrawEllipseI;
    PFN_GdipFillPolygonI       FillPolygonI;
    PFN_GdipDrawPolygonI       DrawPolygonI;
    PFN_GdipFillPieI           FillPieI;
    PFN_GdipDrawPieI           DrawPieI;
    PFN_GdipCreatePath         CreatePath;
    PFN_GdipDeletePath         DeletePath;
    PFN_GdipAddArcI            AddArcI;
    PFN_GdipClosePathFigure    ClosePathFigure;
    PFN_GdipFillPath           FillPath;
    PFN_GdipDrawPath           DrawPath;
} GdipVecApi;

static GdipVecApi g_gp;

static int ensure_gdip_vec(void) {
    HMODULE hm;
    if (g_gp.loaded) return g_gp.avail;
    g_gp.loaded = 1;
    hm = xp_img_gdip_module();
    if (!hm) return 0;

    g_gp.CreateFromHDC      = (PFN_GdipCreateFromHDC)GetProcAddress(hm, "GdipCreateFromHDC");
    g_gp.DeleteGraphics     = (PFN_GdipDeleteGraphics)GetProcAddress(hm, "GdipDeleteGraphics");
    g_gp.SetSmoothingMode   = (PFN_GdipSetSmoothingMode)GetProcAddress(hm, "GdipSetSmoothingMode");
    g_gp.SetPixelOffsetMode = (PFN_GdipSetPixelOffsetMode)GetProcAddress(hm, "GdipSetPixelOffsetMode");
    g_gp.GetDC              = (PFN_GdipGetDC)GetProcAddress(hm, "GdipGetDC");
    g_gp.ReleaseDC          = (PFN_GdipReleaseDC)GetProcAddress(hm, "GdipReleaseDC");
    g_gp.SetClipRectI       = (PFN_GdipSetClipRectI)GetProcAddress(hm, "GdipSetClipRectI");
    g_gp.ResetClip          = (PFN_GdipResetClip)GetProcAddress(hm, "GdipResetClip");
    g_gp.CreatePen1         = (PFN_GdipCreatePen1)GetProcAddress(hm, "GdipCreatePen1");
    g_gp.SetPenDashStyle    = (PFN_GdipSetPenDashStyle)GetProcAddress(hm, "GdipSetPenDashStyle");
    g_gp.SetPenLineJoin     = (PFN_GdipSetPenLineJoin)GetProcAddress(hm, "GdipSetPenLineJoin");
    g_gp.DeletePen          = (PFN_GdipDeletePen)GetProcAddress(hm, "GdipDeletePen");
    g_gp.CreateSolidFill    = (PFN_GdipCreateSolidFill)GetProcAddress(hm, "GdipCreateSolidFill");
    g_gp.DeleteBrush        = (PFN_GdipDeleteBrush)GetProcAddress(hm, "GdipDeleteBrush");
    g_gp.DrawLineI          = (PFN_GdipDrawLineI)GetProcAddress(hm, "GdipDrawLineI");
    g_gp.DrawLinesI         = (PFN_GdipDrawLinesI)GetProcAddress(hm, "GdipDrawLinesI");
    g_gp.DrawBezierI        = (PFN_GdipDrawBezierI)GetProcAddress(hm, "GdipDrawBezierI");
    g_gp.FillRectangleI     = (PFN_GdipFillRectangleI)GetProcAddress(hm, "GdipFillRectangleI");
    g_gp.DrawRectangleI     = (PFN_GdipDrawRectangleI)GetProcAddress(hm, "GdipDrawRectangleI");
    g_gp.FillEllipseI       = (PFN_GdipFillEllipseI)GetProcAddress(hm, "GdipFillEllipseI");
    g_gp.DrawEllipseI       = (PFN_GdipDrawEllipseI)GetProcAddress(hm, "GdipDrawEllipseI");
    g_gp.FillPolygonI       = (PFN_GdipFillPolygonI)GetProcAddress(hm, "GdipFillPolygonI");
    g_gp.DrawPolygonI       = (PFN_GdipDrawPolygonI)GetProcAddress(hm, "GdipDrawPolygonI");
    g_gp.FillPieI           = (PFN_GdipFillPieI)GetProcAddress(hm, "GdipFillPieI");
    g_gp.DrawPieI           = (PFN_GdipDrawPieI)GetProcAddress(hm, "GdipDrawPieI");
    g_gp.CreatePath         = (PFN_GdipCreatePath)GetProcAddress(hm, "GdipCreatePath");
    g_gp.DeletePath         = (PFN_GdipDeletePath)GetProcAddress(hm, "GdipDeletePath");
    g_gp.AddArcI            = (PFN_GdipAddArcI)GetProcAddress(hm, "GdipAddArcI");
    g_gp.ClosePathFigure    = (PFN_GdipClosePathFigure)GetProcAddress(hm, "GdipClosePathFigure");
    g_gp.FillPath           = (PFN_GdipFillPath)GetProcAddress(hm, "GdipFillPath");
    g_gp.DrawPath           = (PFN_GdipDrawPath)GetProcAddress(hm, "GdipDrawPath");

    g_gp.avail = (g_gp.CreateFromHDC && g_gp.DeleteGraphics && g_gp.SetSmoothingMode &&
                  g_gp.CreatePen1 && g_gp.DeletePen && g_gp.CreateSolidFill && g_gp.DeleteBrush &&
                  g_gp.DrawLineI && g_gp.DrawLinesI && g_gp.DrawBezierI &&
                  g_gp.FillRectangleI && g_gp.DrawRectangleI &&
                  g_gp.FillEllipseI && g_gp.DrawEllipseI &&
                  g_gp.FillPolygonI && g_gp.DrawPolygonI &&
                  g_gp.FillPieI && g_gp.DrawPieI &&
                  g_gp.CreatePath && g_gp.DeletePath && g_gp.AddArcI &&
                  g_gp.ClosePathFigure && g_gp.FillPath && g_gp.DrawPath) ? 1 : 0;
    return g_gp.avail;
}

static uint32_t col_to_argb(COLORREF c) {
    return 0xFF000000u | ((uint32_t)GetRValue(c) << 16) |
           ((uint32_t)GetGValue(c) << 8) | (uint32_t)GetBValue(c);
}

static int sx(int v, int ox, int sw, int dw) { return ox + MulDiv(v, dw, sw); }
static int sy(int v, int oy, int sh, int dh) { return oy + MulDiv(v, dh, sh); }
static int ss(int v, int sw, int dw)         { int r = MulDiv(v, dw, sw); return r < 1 ? 1 : r; }

static void draw_text_cmd_gdi(HDC hdc, const DiagScene* sc, const DiagDrawCmd* c,
                              FontCache* fc, int ox, int oy, int sw, int sh, int dw, int dh) {
    const WCHAR* txt = sc->text_pool.data + c->text_off;
    int tx = sx(c->x, ox, sw, dw);
    int ty = sy(c->y, oy, sh, dh);
    int tw = MulDiv(c->w, dw, sw);
    int th = MulDiv(c->h, dh, sh);
    int font_dev_px = MulDiv(c->p1 > 0 ? c->p1 : 13, dh, sh);
    HFONT hfont = NULL;
    int own_font = 0;
    HGDIOBJ old_f;
    RECT rc;
    UINT dt = DT_SINGLELINE | DT_NOPREFIX;

    if (font_dev_px < 7) font_dev_px = 7;
    if (fc) {
        /* Compute logical px for current FontCache so cached font matches exact target pixel height */
        int cur_scale = MulDiv(fc->dpi, fc->zoom_pct, 96);
        int req_log = (cur_scale > 0) ? MulDiv(font_dev_px, 100, cur_scale) : font_dev_px;
        const CachedFont* cf;
        if (req_log < 6) req_log = 6;
        cf = font_cache_get(fc, hdc, 0, req_log, c->bold, c->italic, 0, 0);
        if (cf && cf->hfont) hfont = cf->hfont;
    }
    if (!hfont) {
        hfont = CreateFontW(-font_dev_px, 0, 0, 0, c->bold ? FW_BOLD : FW_NORMAL,
                            c->italic ? TRUE : FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
        own_font = 1;
    }

    old_f = SelectObject(hdc, hfont);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, c->stroke_col);

    rc.left = tx; rc.top = ty; rc.right = tx + (tw > 0 ? tw : 400); rc.bottom = ty + (th > 0 ? th : font_dev_px + 8);
    if (c->align_h == DALIGN_CENTER) dt |= DT_CENTER;
    else if (c->align_h == DALIGN_RIGHT) dt |= DT_RIGHT;
    else dt |= DT_LEFT;

    if (c->align_v == DVALIGN_MIDDLE) dt |= DT_VCENTER;
    else if (c->align_v == DVALIGN_BOTTOM) dt |= DT_BOTTOM;
    else dt |= DT_TOP;

    DrawTextW(hdc, txt, (int)c->text_len, &rc, dt);
    SelectObject(hdc, old_f);
    if (own_font && hfont) DeleteObject(hfont);
}

static void* gdip_make_round_path(int x, int y, int w, int h, int rx) {
    void* path = NULL;
    int d;
    if (w < 2) w = 2;
    if (h < 2) h = 2;
    if (rx * 2 > w) rx = w / 2;
    if (rx * 2 > h) rx = h / 2;
    if (rx < 1) rx = 1;
    d = rx * 2;
    if (g_gp.CreatePath(0, &path) != 0 || !path) return NULL;
    g_gp.AddArcI(path, x, y, d, d, 180.0f, 90.0f);
    g_gp.AddArcI(path, x + w - d, y, d, d, 270.0f, 90.0f);
    g_gp.AddArcI(path, x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    g_gp.AddArcI(path, x, y + h - d, d, d, 90.0f, 90.0f);
    g_gp.ClosePathFigure(path);
    return path;
}

static void render_gdi_pure(HDC hdc, const DiagScene* sc, FontCache* fc,
                            int ox, int oy, int sw, int sh, int dw, int dh) {
    uint32_t i;
    int clip_stack[8];
    int clip_sp = 0;

    for (i = 0; i < sc->cmd_count; i++) {
        const DiagDrawCmd* c = &sc->cmds[i];
        int pen_style = PS_SOLID;
        int pw = ss(c->stroke_w > 0 ? c->stroke_w : 1, sw, dw);
        HPEN pen = NULL;
        HBRUSH br = NULL;
        HGDIOBJ op = NULL, ob = NULL;

        if (c->type == DCMD_CLIP_PUSH) {
            if (clip_sp < 8) clip_stack[clip_sp++] = SaveDC(hdc);
            IntersectClipRect(hdc, sx(c->x, ox, sw, dw), sy(c->y, oy, sh, dh),
                              sx(c->x + c->w, ox, sw, dw), sy(c->y + c->h, oy, sh, dh));
            continue;
        }
        if (c->type == DCMD_CLIP_POP) {
            if (clip_sp > 0) RestoreDC(hdc, clip_stack[--clip_sp]);
            continue;
        }
        if (c->type == DCMD_TEXT) {
            draw_text_cmd_gdi(hdc, sc, c, fc, ox, oy, sw, sh, dw, dh);
            continue;
        }

        if (c->dash == DDASH_DASHED) pen_style = PS_DASH;
        else if (c->dash == DDASH_DOTTED) pen_style = PS_DOT;
        if (pen_style != PS_SOLID && pw > 1) {
            LOGBRUSH lb;
            lb.lbStyle = BS_SOLID; lb.lbColor = c->stroke_col; lb.lbHatch = 0;
            pen = ExtCreatePen(PS_GEOMETRIC | pen_style | PS_ENDCAP_ROUND | PS_JOIN_ROUND, (DWORD)pw, &lb, 0, NULL);
        } else if (c->has_stroke) {
            pen = CreatePen(pen_style, pw, c->stroke_col);
        }
        if (c->has_fill) br = CreateSolidBrush(c->fill_col);

        op = SelectObject(hdc, pen ? (HGDIOBJ)pen : GetStockObject(NULL_PEN));
        ob = SelectObject(hdc, br ? (HGDIOBJ)br : GetStockObject(NULL_BRUSH));
        SetBkMode(hdc, TRANSPARENT);

        switch (c->type) {
            case DCMD_LINE:
                MoveToEx(hdc, sx(c->x, ox, sw, dw), sy(c->y, oy, sh, dh), NULL);
                LineTo(hdc, sx(c->p1, ox, sw, dw), sy(c->p2, oy, sh, dh));
                break;

            case DCMD_POLYLINE:
            case DCMD_POLYGON: {
                POINT buf[64];
                POINT* p = buf;
                uint32_t k;
                if (c->pts_count > 64) p = (POINT*)xp_malloc((size_t)c->pts_count * sizeof(POINT));
                if (p) {
                    for (k = 0; k < c->pts_count; k++) {
                        p[k].x = sx(sc->pts[c->pts_start + k].x, ox, sw, dw);
                        p[k].y = sy(sc->pts[c->pts_start + k].y, oy, sh, dh);
                    }
                    if (c->type == DCMD_POLYGON) Polygon(hdc, p, (int)c->pts_count);
                    else Polyline(hdc, p, (int)c->pts_count);
                    if (p != buf) xp_free(p);
                }
                break;
            }

            case DCMD_BEZIER: {
                POINT bp[4];
                bp[0].x = sx(c->x,  ox, sw, dw); bp[0].y = sy(c->y,  oy, sh, dh);
                bp[1].x = sx(c->p3, ox, sw, dw); bp[1].y = sy(c->p4, oy, sh, dh);
                bp[2].x = sx(c->p5, ox, sw, dw); bp[2].y = sy(c->p6, oy, sh, dh);
                bp[3].x = sx(c->p1, ox, sw, dw); bp[3].y = sy(c->p2, oy, sh, dh);
                PolyBezier(hdc, bp, 4);
                break;
            }

            case DCMD_RECT:
                Rectangle(hdc, sx(c->x, ox, sw, dw), sy(c->y, oy, sh, dh),
                          sx(c->x + c->w, ox, sw, dw) + 1, sy(c->y + c->h, oy, sh, dh) + 1);
                break;

            case DCMD_ROUND_RECT: {
                int rx = ss(c->p1 > 0 ? c->p1 : 6, sw, dw) * 2;
                RoundRect(hdc, sx(c->x, ox, sw, dw), sy(c->y, oy, sh, dh),
                          sx(c->x + c->w, ox, sw, dw) + 1, sy(c->y + c->h, oy, sh, dh) + 1,
                          rx, rx);
                break;
            }

            case DCMD_ELLIPSE:
                Ellipse(hdc, sx(c->x, ox, sw, dw), sy(c->y, oy, sh, dh),
                        sx(c->x + c->w, ox, sw, dw) + 1, sy(c->y + c->h, oy, sh, dh) + 1);
                break;

            case DCMD_PIE_SLICE: {
                int cx = sx(c->x, ox, sw, dw), cy = sy(c->y, oy, sh, dh);
                int r  = ss(c->w, sw, dw);
                int a0 = c->h, swp = c->p1;
                if (swp >= 3599) {
                    Ellipse(hdc, cx - r, cy - r, cx + r + 1, cy + r + 1);
                } else {
                    int steps = swp / 60 + 2;
                    POINT poly[72];
                    int k;
                    if (steps > 68) steps = 68;
                    poly[0].x = cx; poly[0].y = cy;
                    for (k = 0; k <= steps; k++) {
                        int ang = a0 + MulDiv(swp, k, steps);
                        poly[k + 1].x = cx + MulDiv(r, xp_cos_q12(ang), 4096);
                        poly[k + 1].y = cy + MulDiv(r, xp_sin_q12(ang), 4096);
                    }
                    Polygon(hdc, poly, steps + 2);
                }
                break;
            }
        }

        SelectObject(hdc, op);
        SelectObject(hdc, ob);
        if (pen) DeleteObject(pen);
        if (br)  DeleteObject(br);
    }

    while (clip_sp > 0) RestoreDC(hdc, clip_stack[--clip_sp]);
}

void diagram_render_hdc(HDC hdc, const DiagScene* sc, const DiagTheme* dth,
                        FontCache* fc, int ox, int oy, int dst_w, int dst_h,
                        int use_gdi_only) {
    int sw, sh;
    if (!hdc || !sc || sc->width <= 0 || sc->height <= 0 || dst_w <= 0 || dst_h <= 0) return;
    sw = sc->width;
    sh = sc->height;
    (void)dth;

    if (!use_gdi_only && ensure_gdip_vec()) {
        void* gp = NULL;
        if (g_gp.CreateFromHDC(hdc, &gp) == 0 && gp) {
            uint32_t i;
            int has_clip = 0;
            int any_clip = 0;
            int any_text = 0;
            int two_pass;
            RECT clip_rc = { 0, 0, 0, 0 };
            /* Reuse GDI+ Pen & SolidBrush across consecutive commands to eliminate handle churn */
            void*    c_pen      = NULL;
            uint32_t c_pen_argb = 0;
            int      c_pen_w    = -1;
            uint8_t  c_pen_dash = 255;
            void*    c_br       = NULL;
            uint32_t c_br_argb  = 0;

            for (i = 0; i < sc->cmd_count; i++) {
                if (sc->cmds[i].type == DCMD_CLIP_PUSH) any_clip = 1;
                else if (sc->cmds[i].type == DCMD_TEXT) any_text = 1;
            }
            /* For all Mermaid chart types without clip layers, shapes never occlude earlier text:
             * execute ALL GDI+ shapes in 1 single pass, then ALL ClearType GDI text in 1 single pass!
             * Eliminates 30-50x GDI+/GDI context bounces per diagram! */
            two_pass = (sc->type != DIAGRAM_UNKNOWN && !any_clip) ? 1 : 0;

            g_gp.SetSmoothingMode(gp, 4);   /* SmoothingModeAntiAlias */
            g_gp.SetPixelOffsetMode(gp, 2); /* PixelOffsetModeHighQuality */

            for (i = 0; i < sc->cmd_count; i++) {
                const DiagDrawCmd* c = &sc->cmds[i];

                if (c->type == DCMD_CLIP_PUSH) {
                    clip_rc.left   = sx(c->x, ox, sw, dst_w);
                    clip_rc.top    = sy(c->y, oy, sh, dst_h);
                    clip_rc.right  = sx(c->x + c->w, ox, sw, dst_w);
                    clip_rc.bottom = sy(c->y + c->h, oy, sh, dst_h);
                    has_clip = 1;
                    if (g_gp.SetClipRectI) {
                        g_gp.SetClipRectI(gp, clip_rc.left, clip_rc.top,
                                          clip_rc.right - clip_rc.left, clip_rc.bottom - clip_rc.top, 0);
                    }
                    continue;
                }
                if (c->type == DCMD_CLIP_POP) {
                    has_clip = 0;
                    if (g_gp.ResetClip) g_gp.ResetClip(gp);
                    continue;
                }
                if (c->type == DCMD_TEXT) {
                    if (two_pass) continue; /* Deferred to single batched Pass-2 GDI text pass */
                    g_gp.DeleteGraphics(gp);
                    gp = NULL;
                    {
                        int saved = 0;
                        if (has_clip) {
                            saved = SaveDC(hdc);
                            IntersectClipRect(hdc, clip_rc.left, clip_rc.top, clip_rc.right, clip_rc.bottom);
                        }
                        draw_text_cmd_gdi(hdc, sc, c, fc, ox, oy, sw, sh, dst_w, dst_h);
                        while (i + 1 < sc->cmd_count && sc->cmds[i + 1].type == DCMD_TEXT) {
                            i++;
                            draw_text_cmd_gdi(hdc, sc, &sc->cmds[i], fc, ox, oy, sw, sh, dst_w, dst_h);
                        }
                        if (has_clip && saved) RestoreDC(hdc, saved);
                    }
                    if (i + 1 < sc->cmd_count) {
                        if (g_gp.CreateFromHDC(hdc, &gp) != 0 || !gp) {
                            if (c_pen) g_gp.DeletePen(c_pen);
                            if (c_br)  g_gp.DeleteBrush(c_br);
                            return;
                        }
                        g_gp.SetSmoothingMode(gp, 4);
                        g_gp.SetPixelOffsetMode(gp, 2);
                        if (has_clip && g_gp.SetClipRectI) {
                            g_gp.SetClipRectI(gp, clip_rc.left, clip_rc.top,
                                              clip_rc.right - clip_rc.left, clip_rc.bottom - clip_rc.top, 0);
                        }
                    }
                    continue;
                }

                {
                    void* pen = NULL;
                    void* br  = NULL;
                    int pw = ss(c->stroke_w > 0 ? c->stroke_w : 1, sw, dst_w);

                    if (c->has_stroke) {
                        uint32_t pargb = col_to_argb(c->stroke_col);
                        if (!c_pen || c_pen_argb != pargb || c_pen_w != pw || c_pen_dash != c->dash) {
                            if (c_pen) { g_gp.DeletePen(c_pen); c_pen = NULL; }
                            if (g_gp.CreatePen1(pargb, (float)pw, 2 /* UnitPixel */, &c_pen) == 0 && c_pen) {
                                if (g_gp.SetPenLineJoin) g_gp.SetPenLineJoin(c_pen, 2 /* Round */);
                                if (g_gp.SetPenDashStyle) {
                                    if (c->dash == DDASH_DASHED) g_gp.SetPenDashStyle(c_pen, 1);
                                    else if (c->dash == DDASH_DOTTED) g_gp.SetPenDashStyle(c_pen, 2);
                                }
                                c_pen_argb = pargb;
                                c_pen_w    = pw;
                                c_pen_dash = c->dash;
                            }
                        }
                        pen = c_pen;
                    }
                    if (c->has_fill) {
                        uint32_t bargb = col_to_argb(c->fill_col);
                        if (!c_br || c_br_argb != bargb) {
                            if (c_br) { g_gp.DeleteBrush(c_br); c_br = NULL; }
                            if (g_gp.CreateSolidFill(bargb, &c_br) == 0 && c_br) {
                                c_br_argb = bargb;
                            }
                        }
                        br = c_br;
                    }

                    switch (c->type) {
                        case DCMD_LINE:
                            if (pen) {
                                g_gp.DrawLineI(gp, pen, sx(c->x, ox, sw, dst_w), sy(c->y, oy, sh, dst_h),
                                               sx(c->p1, ox, sw, dst_w), sy(c->p2, oy, sh, dst_h));
                            }
                            break;

                        case DCMD_POLYLINE:
                        case DCMD_POLYGON: {
                            POINT buf[64];
                            POINT* p = buf;
                            uint32_t k;
                            if (c->pts_count > 64) p = (POINT*)xp_malloc((size_t)c->pts_count * sizeof(POINT));
                            if (p) {
                                for (k = 0; k < c->pts_count; k++) {
                                    p[k].x = sx(sc->pts[c->pts_start + k].x, ox, sw, dst_w);
                                    p[k].y = sy(sc->pts[c->pts_start + k].y, oy, sh, dst_h);
                                }
                                if (c->type == DCMD_POLYGON) {
                                    if (br)  g_gp.FillPolygonI(gp, br, p, (int)c->pts_count, 0);
                                    if (pen) g_gp.DrawPolygonI(gp, pen, p, (int)c->pts_count);
                                } else {
                                    if (pen) g_gp.DrawLinesI(gp, pen, p, (int)c->pts_count);
                                }
                                if (p != buf) xp_free(p);
                            }
                            break;
                        }

                        case DCMD_BEZIER:
                            if (pen) {
                                g_gp.DrawBezierI(gp, pen,
                                                 sx(c->x,  ox, sw, dst_w), sy(c->y,  oy, sh, dst_h),
                                                 sx(c->p3, ox, sw, dst_w), sy(c->p4, oy, sh, dst_h),
                                                 sx(c->p5, ox, sw, dst_w), sy(c->p6, oy, sh, dst_h),
                                                 sx(c->p1, ox, sw, dst_w), sy(c->p2, oy, sh, dst_h));
                            }
                            break;

                        case DCMD_RECT: {
                            int rx = sx(c->x, ox, sw, dst_w), ry = sy(c->y, oy, sh, dst_h);
                            int rw = MulDiv(c->w, dst_w, sw), rh = MulDiv(c->h, dst_h, sh);
                            if (br)  g_gp.FillRectangleI(gp, br, rx, ry, rw, rh);
                            if (pen) g_gp.DrawRectangleI(gp, pen, rx, ry, rw, rh);
                            break;
                        }

                        case DCMD_ROUND_RECT: {
                            int rx = sx(c->x, ox, sw, dst_w), ry = sy(c->y, oy, sh, dst_h);
                            int rw = MulDiv(c->w, dst_w, sw), rh = MulDiv(c->h, dst_h, sh);
                            int rad = ss(c->p1 > 0 ? c->p1 : 6, sw, dst_w);
                            void* path = gdip_make_round_path(rx, ry, rw, rh, rad);
                            if (path) {
                                if (br)  g_gp.FillPath(gp, br, path);
                                if (pen) g_gp.DrawPath(gp, pen, path);
                                g_gp.DeletePath(path);
                            }
                            break;
                        }

                        case DCMD_ELLIPSE: {
                            int rx = sx(c->x, ox, sw, dst_w), ry = sy(c->y, oy, sh, dst_h);
                            int rw = MulDiv(c->w, dst_w, sw), rh = MulDiv(c->h, dst_h, sh);
                            if (br)  g_gp.FillEllipseI(gp, br, rx, ry, rw, rh);
                            if (pen) g_gp.DrawEllipseI(gp, pen, rx, ry, rw, rh);
                            break;
                        }

                        case DCMD_PIE_SLICE: {
                            int cx = sx(c->x, ox, sw, dst_w), cy = sy(c->y, oy, sh, dst_h);
                            int r  = ss(c->w, sw, dst_w);
                            float a0 = (float)c->h * 0.1f;
                            float swp = (float)c->p1 * 0.1f;
                            if (c->p1 >= 3599) {
                                if (br)  g_gp.FillEllipseI(gp, br, cx - r, cy - r, r * 2, r * 2);
                                if (pen) g_gp.DrawEllipseI(gp, pen, cx - r, cy - r, r * 2, r * 2);
                            } else {
                                if (br)  g_gp.FillPieI(gp, br, cx - r, cy - r, r * 2, r * 2, a0, swp);
                                if (pen) g_gp.DrawPieI(gp, pen, cx - r, cy - r, r * 2, r * 2, a0, swp);
                            }
                            break;
                        }
                    }
                }
            }

            if (c_pen) g_gp.DeletePen(c_pen);
            if (c_br)  g_gp.DeleteBrush(c_br);
            if (gp) g_gp.DeleteGraphics(gp);

            /* Pass 2: Execute all ClearType GDI text commands in ONE clean sweep (zero GDI+ bounces!) */
            if (two_pass && any_text) {
                for (i = 0; i < sc->cmd_count; i++) {
                    if (sc->cmds[i].type == DCMD_TEXT) {
                        draw_text_cmd_gdi(hdc, sc, &sc->cmds[i], fc, ox, oy, sw, sh, dst_w, dst_h);
                    }
                }
            }
            return;
        }
    }

    render_gdi_pure(hdc, sc, fc, ox, oy, sw, sh, dst_w, dst_h);
}

/* =========================================================================
 * 16-Slot Offscreen Bitmap Render Cache (< 0.05 ms BitBlt during scrolling!)
 * ========================================================================= */

#define DIAG_BMP_SLOTS     16
#define DIAG_BMP_MAX_BYTES (24 * 1024 * 1024)

typedef struct DiagBmpSlot {
    int             used;
    uint32_t        stamp;
    const DiagScene* sc;
    uint32_t        cmd_count;
    COLORREF        bg;
    COLORREF        node_fill;
    int             w;
    int             h;
    uint32_t        bytes;
    HDC             mem_dc;
    HBITMAP         bmp;
    HGDIOBJ         old_bmp;
} DiagBmpSlot;

static DiagBmpSlot g_bmp_slots[DIAG_BMP_SLOTS];
static uint32_t    g_bmp_stamp = 1;
static uint32_t    g_bmp_total_bytes = 0;

static void diag_bmp_slot_free(DiagBmpSlot* sl) {
    if (sl->mem_dc) {
        if (sl->old_bmp) SelectObject(sl->mem_dc, sl->old_bmp);
        if (sl->bmp) DeleteObject(sl->bmp);
        DeleteDC(sl->mem_dc);
    }
    if (g_bmp_total_bytes >= sl->bytes) g_bmp_total_bytes -= sl->bytes;
    else g_bmp_total_bytes = 0;
    memset(sl, 0, sizeof(DiagBmpSlot));
}

static void diag_blit_clipped(HDC hdc, int x, int y, int w, int h, HDC src_dc) {
    RECT cb;
    int bx0 = x, by0 = y, bx1 = x + w, by1 = y + h;
    if (GetClipBox(hdc, &cb) != ERROR) {
        if (bx0 < cb.left)   bx0 = cb.left;
        if (by0 < cb.top)    by0 = cb.top;
        if (bx1 > cb.right)  bx1 = cb.right;
        if (by1 > cb.bottom) by1 = cb.bottom;
        if (bx1 <= bx0 || by1 <= by0) return;
    }
    BitBlt(hdc, bx0, by0, bx1 - bx0, by1 - by0, src_dc, bx0 - x, by0 - y, SRCCOPY);
}

void diagram_bmp_cache_clear(void) {
    int i;
    for (i = 0; i < DIAG_BMP_SLOTS; i++) {
        diag_bmp_slot_free(&g_bmp_slots[i]);
    }
    g_bmp_total_bytes = 0;
    g_bmp_stamp = 1;
}

void diagram_render_cached_hdc_ex(HDC hdc, const DiagScene* sc, const DiagTheme* dth,
                                  FontCache* fc, int x, int y, int dst_w, int dst_h,
                                  int fast_scale) {
    int i, victim = 0, fallback_slot = -1;
    uint32_t best_st = 0xFFFFFFFFu;
    uint32_t best_fb_st = 0;
    COLORREF bg = dth ? dth->bg : RGB(255, 255, 255);
    COLORREF nf = dth ? dth->node_fill : 0;

    if (!hdc || !sc || dst_w <= 0 || dst_h <= 0) return;
    if (dst_w > 2400 || dst_h > 2400) {
        diagram_render_hdc(hdc, sc, dth, fc, x, y, dst_w, dst_h, 0);
        return;
    }

    for (i = 0; i < DIAG_BMP_SLOTS; i++) {
        DiagBmpSlot* sl = &g_bmp_slots[i];
        if (sl->used && sl->sc == sc && sl->cmd_count == sc->cmd_count &&
            sl->bg == bg && sl->node_fill == nf && sl->mem_dc) {
            if (sl->w == dst_w && sl->h == dst_h) {
                sl->stamp = ++g_bmp_stamp;
                diag_blit_clipped(hdc, x, y, dst_w, dst_h, sl->mem_dc);
                return;
            }
            if (fast_scale && sl->w > 0 && sl->h > 0 && sl->stamp >= best_fb_st) {
                best_fb_st = sl->stamp;
                fallback_slot = i;
            }
        }
        if (!sl->used) { victim = i; best_st = 0; }
        else if (sl->stamp < best_st) { best_st = sl->stamp; victim = i; }
    }

    /* Interactive resize/zoom fast path: stretch existing cached bitmap (< 0.1 ms, zero GDI+ stall!) */
    if (fast_scale && fallback_slot >= 0) {
        DiagBmpSlot* sl = &g_bmp_slots[fallback_slot];
        int old_mode = SetStretchBltMode(hdc, COLORONCOLOR);
        StretchBlt(hdc, x, y, dst_w, dst_h, sl->mem_dc, 0, 0, sl->w, sl->h, SRCCOPY);
        SetStretchBltMode(hdc, old_mode);
        return;
    }

    {
        DiagBmpSlot* sl = &g_bmp_slots[victim];
        RECT rc = { 0, 0, dst_w, dst_h };
        uint32_t need_bytes = (uint32_t)dst_w * (uint32_t)dst_h * 4u;
        diag_bmp_slot_free(sl);

        /* Enforce total pixel memory budget (<= 24 MB) by evicting LRU slots */
        while (g_bmp_total_bytes + need_bytes > DIAG_BMP_MAX_BYTES) {
            int ev = -1;
            uint32_t ev_st = 0xFFFFFFFFu;
            for (i = 0; i < DIAG_BMP_SLOTS; i++) {
                if (g_bmp_slots[i].used && g_bmp_slots[i].stamp < ev_st) {
                    ev_st = g_bmp_slots[i].stamp;
                    ev = i;
                }
            }
            if (ev < 0) break;
            diag_bmp_slot_free(&g_bmp_slots[ev]);
        }

        sl->mem_dc = CreateCompatibleDC(hdc);
        sl->bmp    = sl->mem_dc ? CreateCompatibleBitmap(hdc, dst_w, dst_h) : NULL;
        if (!sl->mem_dc || !sl->bmp) {
            if (sl->bmp) DeleteObject(sl->bmp);
            if (sl->mem_dc) DeleteDC(sl->mem_dc);
            memset(sl, 0, sizeof(*sl));
            diagram_render_hdc(hdc, sc, dth, fc, x, y, dst_w, dst_h, 0);
            return;
        }
        sl->old_bmp = SelectObject(sl->mem_dc, sl->bmp);
        SetBkColor(sl->mem_dc, bg);
        ExtTextOutW(sl->mem_dc, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);
        diagram_render_hdc(sl->mem_dc, sc, dth, fc, 0, 0, dst_w, dst_h, 0);

        sl->used      = 1;
        sl->stamp     = ++g_bmp_stamp;
        sl->sc        = sc;
        sl->cmd_count = sc->cmd_count;
        sl->bg        = bg;
        sl->node_fill = nf;
        sl->w         = dst_w;
        sl->h         = dst_h;
        sl->bytes     = need_bytes;
        g_bmp_total_bytes += need_bytes;
        diag_blit_clipped(hdc, x, y, dst_w, dst_h, sl->mem_dc);
    }
}

void diagram_render_cached_hdc(HDC hdc, const DiagScene* sc, const DiagTheme* dth,
                               FontCache* fc, int x, int y, int dst_w, int dst_h) {
    diagram_render_cached_hdc_ex(hdc, sc, dth, fc, x, y, dst_w, dst_h, 0);
}

/* =========================================================================
 * Offscreen Bitmap Renderer (Copy Image & PNG/BMP Export)
 * ========================================================================= */

HBITMAP diagram_render_bitmap(HDC ref_dc, const DiagScene* sc, const DiagTheme* dth,
                              FontCache* fc, int scale_pct, int* out_w, int* out_h) {
    HDC scr = ref_dc ? ref_dc : GetDC(NULL);
    HDC mem;
    HBITMAP bmp;
    HGDIOBJ old;
    RECT rc;
    int bw, bh;
    if (!sc || sc->width <= 0 || sc->height <= 0) {
        if (!ref_dc && scr) ReleaseDC(NULL, scr);
        return NULL;
    }
    if (scale_pct < 50) scale_pct = 100;
    if (scale_pct > 400) scale_pct = 400;
    bw = MulDiv(sc->width, scale_pct, 100);
    bh = MulDiv(sc->height, scale_pct, 100);
    if (bw > 4096) { bh = MulDiv(bh, 4096, bw); bw = 4096; }
    if (bh > 4096) { bw = MulDiv(bw, 4096, bh); bh = 4096; }
    if (bw < 1) bw = 1;
    if (bh < 1) bh = 1;

    mem = CreateCompatibleDC(scr);
    bmp = CreateCompatibleBitmap(scr, bw, bh);
    if (!mem || !bmp) {
        if (bmp) DeleteObject(bmp);
        if (mem) DeleteDC(mem);
        if (!ref_dc && scr) ReleaseDC(NULL, scr);
        return NULL;
    }
    old = SelectObject(mem, bmp);
    rc.left = 0; rc.top = 0; rc.right = bw; rc.bottom = bh;
    SetBkColor(mem, dth ? dth->bg : RGB(255, 255, 255));
    ExtTextOutW(mem, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);

    diagram_render_hdc(mem, sc, dth, fc, 0, 0, bw, bh, 0);

    SelectObject(mem, old);
    DeleteDC(mem);
    if (!ref_dc && scr) ReleaseDC(NULL, scr);
    if (out_w) *out_w = bw;
    if (out_h) *out_h = bh;
    return bmp;
}

/* =========================================================================
 * Standalone SVG 1.1 Vector Exporter (from Unified Draw Command List!)
 * ========================================================================= */

static void svg_append_hex(XpBuf* b, COLORREF c) {
    static const char HEX[] = "0123456789abcdef";
    char s[8];
    BYTE r = GetRValue(c), g = GetGValue(c), bl = GetBValue(c);
    s[0] = '#';
    s[1] = HEX[r >> 4];  s[2] = HEX[r & 15];
    s[3] = HEX[g >> 4];  s[4] = HEX[g & 15];
    s[5] = HEX[bl >> 4]; s[6] = HEX[bl & 15];
    s[7] = 0;
    xp_buf_append(b, s, 7);
}

static void svg_append_esc_w(XpBuf* b, const WCHAR* ws, size_t len) {
    size_t ulen = 0, i;
    char* u8 = xp_wide_to_utf8(ws, len, &ulen);
    if (!u8) return;
    for (i = 0; i < ulen; i++) {
        char c = u8[i];
        if (c == '&') xp_buf_append_str(b, "&amp;");
        else if (c == '<') xp_buf_append_str(b, "&lt;");
        else if (c == '>') xp_buf_append_str(b, "&gt;");
        else if (c == '"') xp_buf_append_str(b, "&quot;");
        else xp_buf_append_ch(b, c);
    }
    xp_free(u8);
}

static void svg_append_style_attrs(XpBuf* b, const DiagDrawCmd* c) {
    if (c->has_fill) {
        xp_buf_append_str(b, " fill=\"");
        svg_append_hex(b, c->fill_col);
        xp_buf_append_ch(b, '"');
    } else {
        xp_buf_append_str(b, " fill=\"none\"");
    }
    if (c->has_stroke) {
        xp_buf_append_str(b, " stroke=\"");
        svg_append_hex(b, c->stroke_col);
        xp_buf_append_str(b, "\" stroke-width=\"");
        xp_buf_append_int(b, c->stroke_w > 0 ? c->stroke_w : 1);
        xp_buf_append_ch(b, '"');
        if (c->dash == DDASH_DASHED) xp_buf_append_str(b, " stroke-dasharray=\"6,4\"");
        else if (c->dash == DDASH_DOTTED) xp_buf_append_str(b, " stroke-dasharray=\"2,3\"");
    } else {
        xp_buf_append_str(b, " stroke=\"none\"");
    }
}

char* diagram_export_svg(const DiagScene* sc, const DiagTheme* dth, size_t* out_len) {
    XpBuf b;
    uint32_t i;
    int clip_id = 0;
    if (out_len) *out_len = 0;
    if (!sc || sc->width <= 0 || sc->height <= 0) return NULL;

    xp_buf_init(&b);
    xp_buf_append_str(&b, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"");
    xp_buf_append_int(&b, sc->width);
    xp_buf_append_str(&b, "\" height=\"");
    xp_buf_append_int(&b, sc->height);
    xp_buf_append_str(&b, "\" viewBox=\"0 0 ");
    xp_buf_append_int(&b, sc->width);
    xp_buf_append_ch(&b, ' ');
    xp_buf_append_int(&b, sc->height);
    xp_buf_append_str(&b, "\" style=\"font-family:-apple-system,BlinkMacSystemFont,'Segoe UI','Microsoft YaHei',sans-serif;\">\n");

    if (dth) {
        xp_buf_append_str(&b, "<rect width=\"100%\" height=\"100%\" rx=\"6\" fill=\"");
        svg_append_hex(&b, dth->bg);
        xp_buf_append_str(&b, "\"/>\n");
    }

    for (i = 0; i < sc->cmd_count; i++) {
        const DiagDrawCmd* c = &sc->cmds[i];
        switch (c->type) {
            case DCMD_CLIP_PUSH:
                clip_id++;
                xp_buf_append_str(&b, "<defs><clipPath id=\"dc");
                xp_buf_append_int(&b, clip_id);
                xp_buf_append_str(&b, "\"><rect x=\""); xp_buf_append_int(&b, c->x);
                xp_buf_append_str(&b, "\" y=\"");      xp_buf_append_int(&b, c->y);
                xp_buf_append_str(&b, "\" width=\"");  xp_buf_append_int(&b, c->w);
                xp_buf_append_str(&b, "\" height=\""); xp_buf_append_int(&b, c->h);
                xp_buf_append_str(&b, "\"/></clipPath></defs><g clip-path=\"url(#dc");
                xp_buf_append_int(&b, clip_id);
                xp_buf_append_str(&b, ")\">\n");
                break;

            case DCMD_CLIP_POP:
                xp_buf_append_str(&b, "</g>\n");
                break;

            case DCMD_LINE:
                xp_buf_append_str(&b, "<line x1=\""); xp_buf_append_int(&b, c->x);
                xp_buf_append_str(&b, "\" y1=\"");     xp_buf_append_int(&b, c->y);
                xp_buf_append_str(&b, "\" x2=\"");     xp_buf_append_int(&b, c->p1);
                xp_buf_append_str(&b, "\" y2=\"");     xp_buf_append_int(&b, c->p2);
                xp_buf_append_ch(&b, '"');
                svg_append_style_attrs(&b, c);
                xp_buf_append_str(&b, "/>\n");
                break;

            case DCMD_POLYLINE:
            case DCMD_POLYGON: {
                uint32_t k;
                xp_buf_append_str(&b, c->type == DCMD_POLYGON ? "<polygon points=\"" : "<polyline points=\"");
                for (k = 0; k < c->pts_count; k++) {
                    if (k > 0) xp_buf_append_ch(&b, ' ');
                    xp_buf_append_int(&b, sc->pts[c->pts_start + k].x);
                    xp_buf_append_ch(&b, ',');
                    xp_buf_append_int(&b, sc->pts[c->pts_start + k].y);
                }
                xp_buf_append_ch(&b, '"');
                svg_append_style_attrs(&b, c);
                xp_buf_append_str(&b, " stroke-linejoin=\"round\"/>\n");
                break;
            }

            case DCMD_BEZIER:
                xp_buf_append_str(&b, "<path d=\"M ");
                xp_buf_append_int(&b, c->x); xp_buf_append_ch(&b, ' '); xp_buf_append_int(&b, c->y);
                xp_buf_append_str(&b, " C ");
                xp_buf_append_int(&b, c->p3); xp_buf_append_ch(&b, ' '); xp_buf_append_int(&b, c->p4);
                xp_buf_append_ch(&b, ',');
                xp_buf_append_int(&b, c->p5); xp_buf_append_ch(&b, ' '); xp_buf_append_int(&b, c->p6);
                xp_buf_append_ch(&b, ',');
                xp_buf_append_int(&b, c->p1); xp_buf_append_ch(&b, ' '); xp_buf_append_int(&b, c->p2);
                xp_buf_append_ch(&b, '"');
                svg_append_style_attrs(&b, c);
                xp_buf_append_str(&b, "/>\n");
                break;

            case DCMD_RECT:
            case DCMD_ROUND_RECT:
                xp_buf_append_str(&b, "<rect x=\"");   xp_buf_append_int(&b, c->x);
                xp_buf_append_str(&b, "\" y=\"");      xp_buf_append_int(&b, c->y);
                xp_buf_append_str(&b, "\" width=\"");  xp_buf_append_int(&b, c->w);
                xp_buf_append_str(&b, "\" height=\""); xp_buf_append_int(&b, c->h);
                xp_buf_append_ch(&b, '"');
                if (c->type == DCMD_ROUND_RECT) {
                    int rx = c->p1 > 0 ? c->p1 : 6;
                    xp_buf_append_str(&b, " rx=\""); xp_buf_append_int(&b, rx);
                    xp_buf_append_str(&b, "\" ry=\""); xp_buf_append_int(&b, rx);
                    xp_buf_append_ch(&b, '"');
                }
                svg_append_style_attrs(&b, c);
                xp_buf_append_str(&b, "/>\n");
                break;

            case DCMD_ELLIPSE:
                xp_buf_append_str(&b, "<ellipse cx=\""); xp_buf_append_int(&b, c->x + c->w / 2);
                xp_buf_append_str(&b, "\" cy=\"");       xp_buf_append_int(&b, c->y + c->h / 2);
                xp_buf_append_str(&b, "\" rx=\"");       xp_buf_append_int(&b, c->w / 2);
                xp_buf_append_str(&b, "\" ry=\"");       xp_buf_append_int(&b, c->h / 2);
                xp_buf_append_ch(&b, '"');
                svg_append_style_attrs(&b, c);
                xp_buf_append_str(&b, "/>\n");
                break;

            case DCMD_PIE_SLICE: {
                int cx = c->x, cy = c->y, r = c->w, a0 = c->h, swp = c->p1;
                if (swp >= 3599) {
                    xp_buf_append_str(&b, "<circle cx=\""); xp_buf_append_int(&b, cx);
                    xp_buf_append_str(&b, "\" cy=\"");      xp_buf_append_int(&b, cy);
                    xp_buf_append_str(&b, "\" r=\"");       xp_buf_append_int(&b, r);
                    xp_buf_append_ch(&b, '"');
                    svg_append_style_attrs(&b, c);
                    xp_buf_append_str(&b, "/>\n");
                } else {
                    int x1 = cx + MulDiv(r, xp_cos_q12(a0), 4096);
                    int y1 = cy + MulDiv(r, xp_sin_q12(a0), 4096);
                    int x2 = cx + MulDiv(r, xp_cos_q12(a0 + swp), 4096);
                    int y2 = cy + MulDiv(r, xp_sin_q12(a0 + swp), 4096);
                    int large = (swp > 1800) ? 1 : 0;
                    xp_buf_append_str(&b, "<path d=\"M ");
                    xp_buf_append_int(&b, cx); xp_buf_append_ch(&b, ' '); xp_buf_append_int(&b, cy);
                    xp_buf_append_str(&b, " L ");
                    xp_buf_append_int(&b, x1); xp_buf_append_ch(&b, ' '); xp_buf_append_int(&b, y1);
                    xp_buf_append_str(&b, " A ");
                    xp_buf_append_int(&b, r); xp_buf_append_ch(&b, ' '); xp_buf_append_int(&b, r);
                    xp_buf_append_str(&b, " 0 "); xp_buf_append_int(&b, large);
                    xp_buf_append_str(&b, " 1 ");
                    xp_buf_append_int(&b, x2); xp_buf_append_ch(&b, ' '); xp_buf_append_int(&b, y2);
                    xp_buf_append_str(&b, " Z\"");
                    svg_append_style_attrs(&b, c);
                    xp_buf_append_str(&b, "/>\n");
                }
                break;
            }

            case DCMD_TEXT: {
                int tx = c->x;
                int ty = c->y + c->h / 2 + (c->p1 > 0 ? c->p1 : 13) / 3;
                const char* anchor = "start";
                if (c->align_h == DALIGN_CENTER) { tx = c->x + c->w / 2; anchor = "middle"; }
                else if (c->align_h == DALIGN_RIGHT) { tx = c->x + c->w; anchor = "end"; }
                if (c->align_v == DVALIGN_TOP) ty = c->y + (c->p1 > 0 ? c->p1 : 13);
                xp_buf_append_str(&b, "<text x=\""); xp_buf_append_int(&b, tx);
                xp_buf_append_str(&b, "\" y=\"");    xp_buf_append_int(&b, ty);
                xp_buf_append_str(&b, "\" text-anchor=\""); xp_buf_append_str(&b, anchor);
                xp_buf_append_str(&b, "\" font-size=\"");   xp_buf_append_int(&b, c->p1 > 0 ? c->p1 : 13);
                xp_buf_append_str(&b, "\" fill=\""); svg_append_hex(&b, c->stroke_col);
                xp_buf_append_ch(&b, '"');
                if (c->bold)   xp_buf_append_str(&b, " font-weight=\"600\"");
                if (c->italic) xp_buf_append_str(&b, " font-style=\"italic\"");
                xp_buf_append_ch(&b, '>');
                svg_append_esc_w(&b, sc->text_pool.data + c->text_off, c->text_len);
                xp_buf_append_str(&b, "</text>\n");
                break;
            }
        }
    }

    xp_buf_append_str(&b, "</svg>\n");
    if (out_len) *out_len = b.len;
    return b.data;
}
