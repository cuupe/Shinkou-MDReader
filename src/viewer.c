#include "viewer.h"
#include "render.h"
#include "diagram/diagram.h"
#include "i18n.h"
#include <commdlg.h>

#define TIMER_VIEWER_SETTLE 1

/* =========================================================================
 * Interactive Diagram & Image Viewer Window (Pure Win32 GDI, Zero-CRT)
 * Supports:
 *  - Wheel zoom (25%..600%) centered at cursor position
 *  - Left-drag / Middle-drag smooth panning
 *  - Double-click Fit-to-Window, '0'/'1' 100%, 'R' 90-deg rotate (images), Esc close
 *  - Top themed toolbar: [-], [zoom%], [+], [Fit], [Rot] (img), [Copy], [SVG] (diag), [PNG]
 *  - Infinite-sharpness vector re-rendering for Mermaid diagrams at any zoom!
 * ========================================================================= */

static const WCHAR CLS_VIEWER[] = L"ShinkouMDReaderMediaViewer";

enum {
    VBTN_ZOOM_OUT = 0,
    VBTN_ZOOM_100,
    VBTN_ZOOM_IN,
    VBTN_FIT,
    VBTN_ROTATE,
    VBTN_COPY,
    VBTN_SVG,
    VBTN_PNG,
    VBTN_COUNT
};

typedef struct ViewerState {
    int       is_diagram;
    Theme     theme;
    DiagTheme dth;
    FontCache fc;
    int       dpi;

    /* Diagram payload */
    DiagScene scene;
    WCHAR*    diag_lang;
    size_t    diag_lang_len;
    WCHAR*    diag_src;
    size_t    diag_src_len;

    /* Image payload (owns a copy of HBITMAP or borrows raw DIB bits for rotation) */
    HBITMAP   img_bmp;
    int       img_w;
    int       img_h;
    int       rot_quad; /* 0, 1, 2, 3 (* 90 deg clockwise) */
    HBITMAP   rot_cache_bmp;
    int       rot_cache_quad;
    int       rot_cache_w;
    int       rot_cache_h;
    WCHAR     img_path[MAX_PATH];

    /* Persistent offscreen surface & interactive fast-scale state */
    RenderSurface surf;
    int       fast_zoom;

    /* Viewport transform */
    int       zoom_pct; /* 25..600 */
    int       pan_x;
    int       pan_y;
    int       dragging;
    POINT     drag_start;
    int       pan_start_x;
    int       pan_start_y;

    /* Toolbar buttons */
    int       bar_h;
    RECT      btn_rc[VBTN_COUNT];
    int       hover_btn;
} ViewerState;

static HWND g_viewer_hwnd = NULL;
static int  g_viewer_reg  = 0;

static void viewer_content_size(const ViewerState* v, int* out_w, int* out_h) {
    if (v->is_diagram) {
        *out_w = v->scene.width  > 0 ? v->scene.width  : 200;
        *out_h = v->scene.height > 0 ? v->scene.height : 120;
    } else {
        if (v->rot_quad & 1) {
            *out_w = v->img_h > 0 ? v->img_h : 64;
            *out_h = v->img_w > 0 ? v->img_w : 64;
        } else {
            *out_w = v->img_w > 0 ? v->img_w : 64;
            *out_h = v->img_h > 0 ? v->img_h : 64;
        }
    }
}

static void viewer_fit_to_window(ViewerState* v, HWND hwnd) {
    RECT rc;
    int cw, ch, vw, vh, zx, zy, z;
    GetClientRect(hwnd, &rc);
    vw = (rc.right - rc.left) - 40;
    vh = (rc.bottom - rc.top) - v->bar_h - 40;
    if (vw < 80) vw = 80;
    if (vh < 80) vh = 80;
    viewer_content_size(v, &cw, &ch);
    zx = MulDiv(vw, 100, cw);
    zy = MulDiv(vh, 100, ch);
    z  = zx < zy ? zx : zy;
    if (z > 200) z = 200;
    if (z < 25)  z = 25;
    v->zoom_pct = z;
    {
        int dw = MulDiv(cw, z, 100);
        int dh = MulDiv(ch, z, 100);
        v->pan_x = ((rc.right - rc.left) - dw) / 2;
        v->pan_y = v->bar_h + ((rc.bottom - rc.top) - v->bar_h - dh) / 2;
    }
}

static void viewer_set_zoom_at(ViewerState* v, int new_z, int anchor_x, int anchor_y) {
    int old_z = v->zoom_pct;
    if (new_z < 25)  new_z = 25;
    if (new_z > 600) new_z = 600;
    if (new_z == old_z || old_z <= 0) return;
    /* Keep content coordinate under (anchor_x, anchor_y) fixed! */
    v->pan_x = anchor_x - MulDiv(anchor_x - v->pan_x, new_z, old_z);
    v->pan_y = anchor_y - MulDiv(anchor_y - v->pan_y, new_z, old_z);
    v->zoom_pct = new_z;
}

static void viewer_layout_toolbar(ViewerState* v, int w) {
    int i, x = 10, pad = 6;
    int bh = v->bar_h - 10;
    int y  = 5;
    static const int BWIDTH[VBTN_COUNT] = { 30, 56, 30, 44, 58, 76, 52, 52 };
    for (i = 0; i < VBTN_COUNT; i++) {
        memset(&v->btn_rc[i], 0, sizeof(RECT));
        if (i == VBTN_ROTATE && v->is_diagram) continue;
        if (i == VBTN_SVG && !v->is_diagram) continue;
        {
            int bw = MulDiv(BWIDTH[i], v->dpi, 96);
            if (x + bw > w - 8) break;
            v->btn_rc[i].left   = x;
            v->btn_rc[i].top    = y;
            v->btn_rc[i].right  = x + bw;
            v->btn_rc[i].bottom = y + bh;
            x += bw + pad;
        }
    }
}

/* Create a rotated HBITMAP copy for 90/180/270-degree image display & export */
static HBITMAP make_rotated_bitmap(HDC ref_dc, HBITMAP src_bmp, int sw, int sh, int rot_quad,
                                   int* out_w, int* out_h) {
    BITMAPINFO bi;
    int s_stride = ((sw * 3 + 3) & ~3);
    int dw = (rot_quad & 1) ? sh : sw;
    int dh = (rot_quad & 1) ? sw : sh;
    int d_stride = ((dw * 3 + 3) & ~3);
    unsigned char* sbuf;
    unsigned char* dbuf = NULL;
    HBITMAP dst_bmp;
    int x, y;

    *out_w = dw; *out_h = dh;
    if (rot_quad == 0) return NULL;
    sbuf = (unsigned char*)xp_malloc((size_t)s_stride * (size_t)sh);
    if (!sbuf) return NULL;

    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth       = sw;
    bi.bmiHeader.biHeight      = -sh; /* top-down */
    bi.bmiHeader.biPlanes      = 1;
    bi.bmiHeader.biBitCount    = 24;
    bi.bmiHeader.biCompression = BI_RGB;
    if (GetDIBits(ref_dc, src_bmp, 0, (UINT)sh, sbuf, &bi, DIB_RGB_COLORS) <= 0) {
        xp_free(sbuf);
        return NULL;
    }

    bi.bmiHeader.biWidth  = dw;
    bi.bmiHeader.biHeight = -dh;
    dst_bmp = CreateDIBSection(ref_dc, &bi, DIB_RGB_COLORS, (void**)&dbuf, NULL, 0);
    if (!dst_bmp || !dbuf) {
        if (dst_bmp) DeleteObject(dst_bmp);
        xp_free(sbuf);
        return NULL;
    }

    for (y = 0; y < sh; y++) {
        const unsigned char* srow = sbuf + (size_t)y * (size_t)s_stride;
        for (x = 0; x < sw; x++) {
            int dx = x, dy = y;
            unsigned char* dp;
            if (rot_quad == 1)      { dx = sh - 1 - y; dy = x; }
            else if (rot_quad == 2) { dx = sw - 1 - x; dy = sh - 1 - y; }
            else if (rot_quad == 3) { dx = y;          dy = sw - 1 - x; }
            dp = dbuf + (size_t)dy * (size_t)d_stride + (size_t)dx * 3;
            dp[0] = srow[x * 3 + 0];
            dp[1] = srow[x * 3 + 1];
            dp[2] = srow[x * 3 + 2];
        }
    }
    xp_free(sbuf);
    return dst_bmp;
}

static void viewer_copy_image(ViewerState* v, HWND hwnd) {
    HDC hdc = GetDC(hwnd);
    int ok = 0;
    if (v->is_diagram) {
        int bw = 0, bh = 0;
        HBITMAP bmp = diagram_render_bitmap(hdc, &v->scene, &v->dth, &v->fc, 200, &bw, &bh);
        if (bmp) {
            ok = xp_img_copy_clipboard(hwnd, hdc, bmp, bw, bh);
            DeleteObject(bmp);
        }
    } else if (v->img_bmp) {
        if (v->rot_quad == 0) {
            ok = xp_img_copy_clipboard(hwnd, hdc, v->img_bmp, v->img_w, v->img_h);
        } else {
            int rw = 0, rh = 0;
            HBITMAP rb = make_rotated_bitmap(hdc, v->img_bmp, v->img_w, v->img_h, v->rot_quad, &rw, &rh);
            if (rb) {
                ok = xp_img_copy_clipboard(hwnd, hdc, rb, rw, rh);
                DeleteObject(rb);
            }
        }
    }
    ReleaseDC(hwnd, hdc);
    if (ok) {
        MessageBoxW(hwnd, i18n_get(STR_MSG_DIAG_IMG_COPIED), i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
    }
}

static void viewer_export_svg(ViewerState* v, HWND hwnd) {
    OPENFILENAMEW ofn;
    WCHAR path[MAX_PATH];
    if (!v->is_diagram) return;
    memset(&ofn, 0, sizeof(ofn));
    xp_wcscpy_s(path, MAX_PATH, L"diagram.svg");
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = hwnd;
    ofn.lpstrFilter = L"SVG Vector (*.svg)\0*.svg\0All Files (*.*)\0*.*\0\0";
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = L"svg";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (GetSaveFileNameW(&ofn)) {
        size_t slen = 0;
        char* svg = diagram_export_svg(&v->scene, &v->dth, &slen);
        if (svg && xp_write_file_atomic(path, svg, slen)) {
            MessageBoxW(hwnd, i18n_get(STR_MSG_DIAG_EXPORT_OK), i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
        } else {
            MessageBoxW(hwnd, i18n_get(STR_MSG_DIAG_EXPORT_FAIL), i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
        }
        xp_free(svg);
    }
}

static void viewer_export_png(ViewerState* v, HWND hwnd) {
    OPENFILENAMEW ofn;
    WCHAR path[MAX_PATH];
    memset(&ofn, 0, sizeof(ofn));
    xp_wcscpy_s(path, MAX_PATH, v->is_diagram ? L"diagram.png" : L"image.png");
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = hwnd;
    ofn.lpstrFilter = L"PNG Image (*.png)\0*.png\0JPEG Image (*.jpg)\0*.jpg\0Bitmap (*.bmp)\0*.bmp\0\0";
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = L"png";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (GetSaveFileNameW(&ofn)) {
        HDC hdc = GetDC(hwnd);
        int ok = 0;
        if (v->is_diagram) {
            int bw = 0, bh = 0;
            HBITMAP bmp = diagram_render_bitmap(hdc, &v->scene, &v->dth, &v->fc, 200, &bw, &bh);
            if (bmp) {
                size_t pl = xp_wcslen(path);
                if (pl >= 4 && xp_wcsicmp(path + pl - 4, L".bmp") == 0) {
                    ok = xp_img_save_bmp(hdc, bmp, bw, bh, path);
                } else {
                    ok = xp_img_save_png(hdc, bmp, bw, bh, path);
                }
                DeleteObject(bmp);
            }
        } else if (v->img_bmp) {
            HBITMAP use_bmp = v->img_bmp;
            int uw = v->img_w, uh = v->img_h;
            HBITMAP rot_bmp = NULL;
            if (v->rot_quad != 0) {
                rot_bmp = make_rotated_bitmap(hdc, v->img_bmp, v->img_w, v->img_h, v->rot_quad, &uw, &uh);
                if (rot_bmp) use_bmp = rot_bmp;
            }
            {
                size_t pl = xp_wcslen(path);
                if (pl >= 4 && xp_wcsicmp(path + pl - 4, L".bmp") == 0) {
                    ok = xp_img_save_bmp(hdc, use_bmp, uw, uh, path);
                } else {
                    ok = xp_img_save_png(hdc, use_bmp, uw, uh, path);
                }
            }
            if (rot_bmp) DeleteObject(rot_bmp);
        }
        ReleaseDC(hwnd, hdc);
        MessageBoxW(hwnd, i18n_get(ok ? STR_MSG_DIAG_EXPORT_OK : STR_MSG_DIAG_EXPORT_FAIL),
                    i18n_get(STR_APP_NAME), (ok ? MB_ICONINFORMATION : MB_ICONERROR) | MB_OK);
    }
}

static LRESULT CALLBACK viewer_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    ViewerState* v = (ViewerState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_SIZE:
            if (v) {
                viewer_layout_toolbar(v, LOWORD(lp));
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            if (v) {
                RECT rc;
                int w, h;
                HDC mem;
                GetClientRect(hwnd, &rc);
                w = rc.right - rc.left;
                h = rc.bottom - rc.top;
                if (w < 1) w = 1;
                if (h < 1) h = 1;

                mem = render_surface_begin(&v->surf, hdc, w, h);

                /* Fill canvas background */
                SetBkColor(mem, v->theme.bg);
                ExtTextOutW(mem, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);

                /* Render diagram or image clipped below toolbar */
                {
                    int saved = SaveDC(mem);
                    int cw, ch, dw, dh;
                    IntersectClipRect(mem, 0, v->bar_h, w, h);
                    viewer_content_size(v, &cw, &ch);
                    dw = MulDiv(cw, v->zoom_pct, 100);
                    dh = MulDiv(ch, v->zoom_pct, 100);
                    if (dw < 4) dw = 4;
                    if (dh < 4) dh = 4;

                    if (v->is_diagram) {
                        RECT card = { v->pan_x - 1, v->pan_y - 1, v->pan_x + dw + 1, v->pan_y + dh + 1 };
                        SetBkColor(mem, v->dth.bg);
                        ExtTextOutW(mem, 0, 0, ETO_OPAQUE, &card, NULL, 0, NULL);
                        diagram_render_cached_hdc_ex(mem, &v->scene, &v->dth, &v->fc,
                                                     v->pan_x, v->pan_y, dw, dh, v->fast_zoom);
                    } else if (v->img_bmp) {
                        HBITMAP use_bmp = v->img_bmp;
                        int sw = v->img_w, sh = v->img_h;
                        HDC idc;
                        HGDIOBJ oib;
                        if (v->rot_quad != 0) {
                            if (!v->rot_cache_bmp || v->rot_cache_quad != v->rot_quad) {
                                if (v->rot_cache_bmp) { DeleteObject(v->rot_cache_bmp); v->rot_cache_bmp = NULL; }
                                v->rot_cache_bmp = make_rotated_bitmap(mem, v->img_bmp, v->img_w, v->img_h,
                                                                       v->rot_quad, &v->rot_cache_w, &v->rot_cache_h);
                                v->rot_cache_quad = v->rot_quad;
                            }
                            if (v->rot_cache_bmp) {
                                use_bmp = v->rot_cache_bmp;
                                sw = v->rot_cache_w;
                                sh = v->rot_cache_h;
                            }
                        }
                        idc = CreateCompatibleDC(mem);
                        oib = SelectObject(idc, use_bmp);
                        if (v->fast_zoom || v->dragging) {
                            SetStretchBltMode(mem, COLORONCOLOR);
                        } else {
                            SetStretchBltMode(mem, HALFTONE);
                            SetBrushOrgEx(mem, 0, 0, NULL);
                        }
                        StretchBlt(mem, v->pan_x, v->pan_y, dw, dh, idc, 0, 0, sw, sh, SRCCOPY);
                        SelectObject(idc, oib);
                        DeleteDC(idc);
                    }
                    RestoreDC(mem, saved);
                }

                /* Render themed top toolbar */
                {
                    RECT bar = { 0, 0, w, v->bar_h };
                    const CachedFont* bf = font_cache_get(&v->fc, mem, 0, 12, 1, 0, 0, 0);
                    HGDIOBJ of = SelectObject(mem, bf->hfont);
                    HPEN brd_pen = CreatePen(PS_SOLID, 1, v->theme.code_border);
                    HGDIOBJ op = SelectObject(mem, brd_pen);
                    int i;

                    SetBkColor(mem, v->theme.code_hdr_bg);
                    ExtTextOutW(mem, 0, 0, ETO_OPAQUE, &bar, NULL, 0, NULL);
                    MoveToEx(mem, 0, v->bar_h - 1, NULL);
                    LineTo(mem, w, v->bar_h - 1);

                    SetBkMode(mem, TRANSPARENT);
                    for (i = 0; i < VBTN_COUNT; i++) {
                        RECT brc = v->btn_rc[i];
                        WCHAR zbuf[16];
                        const WCHAR* lbl = L"";
                        HBRUSH bb;
                        HGDIOBJ ob2;
                        if (brc.right <= brc.left) continue;
                        if (i == VBTN_ZOOM_OUT) lbl = L"-";
                        else if (i == VBTN_ZOOM_100) { xp_int_to_wstr(v->zoom_pct, zbuf, 16); xp_wcscat_s(zbuf, 16, L"%"); lbl = zbuf; }
                        else if (i == VBTN_ZOOM_IN) lbl = L"+";
                        else if (i == VBTN_FIT) lbl = L"Fit";
                        else if (i == VBTN_ROTATE) lbl = L"90\x00B0";
                        else if (i == VBTN_COPY) lbl = i18n_get(STR_DIAG_COPY_IMG);
                        else if (i == VBTN_SVG) lbl = i18n_get(STR_DIAG_EXPORT_SVG);
                        else if (i == VBTN_PNG) lbl = i18n_get(STR_DIAG_EXPORT_PNG);

                        bb = CreateSolidBrush(v->hover_btn == i ? v->theme.code_btn_hover : v->theme.code_btn_bg);
                        ob2 = SelectObject(mem, bb);
                        RoundRect(mem, brc.left, brc.top, brc.right, brc.bottom, 6, 6);
                        SelectObject(mem, ob2);
                        DeleteObject(bb);

                        SetTextColor(mem, v->theme.fg);
                        DrawTextW(mem, lbl, -1, &brc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                    }
                    SelectObject(mem, op);
                    DeleteObject(brd_pen);
                    SelectObject(mem, of);
                }

                render_surface_present(&v->surf, hdc, 0, 0, w, h);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_TIMER:
            if (wp == TIMER_VIEWER_SETTLE && v) {
                KillTimer(hwnd, TIMER_VIEWER_SETTLE);
                if (v->fast_zoom) {
                    v->fast_zoom = 0;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            break;

        case WM_MOUSEWHEEL:
            if (v) {
                int delta = GET_WHEEL_DELTA_WPARAM(wp);
                POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
                int step = (v->zoom_pct >= 200) ? 30 : 15;
                ScreenToClient(hwnd, &pt);
                viewer_set_zoom_at(v, v->zoom_pct + (delta > 0 ? step : -step), pt.x, pt.y);
                v->fast_zoom = 1;
                SetTimer(hwnd, TIMER_VIEWER_SETTLE, 140, NULL);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_LBUTTONDOWN:
        case WM_MBUTTONDOWN:
            if (v) {
                int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
                if (msg == WM_LBUTTONDOWN && y < v->bar_h) {
                    int i;
                    RECT rc;
                    GetClientRect(hwnd, &rc);
                    for (i = 0; i < VBTN_COUNT; i++) {
                        RECT b = v->btn_rc[i];
                        if (b.right > b.left && x >= b.left && x <= b.right && y >= b.top && y <= b.bottom) {
                            int cx = rc.right / 2;
                            int cy = v->bar_h + (rc.bottom - v->bar_h) / 2;
                            if (i == VBTN_ZOOM_OUT) viewer_set_zoom_at(v, v->zoom_pct - 20, cx, cy);
                            else if (i == VBTN_ZOOM_IN) viewer_set_zoom_at(v, v->zoom_pct + 20, cx, cy);
                            else if (i == VBTN_ZOOM_100) viewer_set_zoom_at(v, 100, cx, cy);
                            else if (i == VBTN_FIT) viewer_fit_to_window(v, hwnd);
                            else if (i == VBTN_ROTATE && !v->is_diagram) {
                                v->rot_quad = (v->rot_quad + 1) & 3;
                                viewer_fit_to_window(v, hwnd);
                            }
                            else if (i == VBTN_COPY) viewer_copy_image(v, hwnd);
                            else if (i == VBTN_SVG)  viewer_export_svg(v, hwnd);
                            else if (i == VBTN_PNG)  viewer_export_png(v, hwnd);
                            InvalidateRect(hwnd, NULL, FALSE);
                            return 0;
                        }
                    }
                    return 0;
                }
                v->dragging = 1;
                v->drag_start.x = x;
                v->drag_start.y = y;
                v->pan_start_x  = v->pan_x;
                v->pan_start_y  = v->pan_y;
                SetCapture(hwnd);
                SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
            }
            return 0;

        case WM_MOUSEMOVE:
            if (v) {
                int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
                if (v->dragging) {
                    v->pan_x = v->pan_start_x + (x - v->drag_start.x);
                    v->pan_y = v->pan_start_y + (y - v->drag_start.y);
                    InvalidateRect(hwnd, NULL, FALSE);
                    SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
                    return 0;
                }
                {
                    int nh = -1, i;
                    if (y < v->bar_h) {
                        for (i = 0; i < VBTN_COUNT; i++) {
                            RECT b = v->btn_rc[i];
                            if (b.right > b.left && x >= b.left && x <= b.right && y >= b.top && y <= b.bottom) {
                                nh = i;
                                break;
                            }
                        }
                    }
                    if (nh != v->hover_btn) {
                        v->hover_btn = nh;
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                    SetCursor(LoadCursorW(NULL, nh >= 0 ? IDC_HAND : IDC_ARROW));
                }
            }
            return 0;

        case WM_LBUTTONUP:
        case WM_MBUTTONUP:
            if (v && v->dragging) {
                v->dragging = 0;
                ReleaseCapture();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_LBUTTONDBLCLK:
            if (v && (short)HIWORD(lp) >= v->bar_h) {
                viewer_fit_to_window(v, hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_KEYDOWN:
            if (v) {
                RECT rc;
                int cx, cy;
                int ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                GetClientRect(hwnd, &rc);
                cx = rc.right / 2;
                cy = v->bar_h + (rc.bottom - v->bar_h) / 2;
                if (wp == VK_ESCAPE) { DestroyWindow(hwnd); return 0; }
                if (wp == VK_OEM_PLUS || wp == VK_ADD) { viewer_set_zoom_at(v, v->zoom_pct + 20, cx, cy); InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (wp == VK_OEM_MINUS || wp == VK_SUBTRACT) { viewer_set_zoom_at(v, v->zoom_pct - 20, cx, cy); InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (wp == '0' || wp == '1') { viewer_set_zoom_at(v, 100, cx, cy); InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (wp == 'F') { viewer_fit_to_window(v, hwnd); InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (wp == 'R' && !v->is_diagram) { v->rot_quad = (v->rot_quad + 1) & 3; viewer_fit_to_window(v, hwnd); InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (ctrl && wp == 'C') { viewer_copy_image(v, hwnd); return 0; }
            }
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, TIMER_VIEWER_SETTLE);
            if (v) {
                render_surface_free(&v->surf);
                diagram_scene_free(&v->scene);
                xp_free(v->diag_lang);
                xp_free(v->diag_src);
                if (v->rot_cache_bmp) DeleteObject(v->rot_cache_bmp);
                if (v->img_bmp) DeleteObject(v->img_bmp);
                font_cache_free(&v->fc);
                xp_free(v);
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            }
            if (g_viewer_hwnd == hwnd) g_viewer_hwnd = NULL;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void viewer_register(HINSTANCE hinst) {
    WNDCLASSEXW wc;
    if (g_viewer_reg) return;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_DBLCLKS;
    wc.lpfnWndProc   = viewer_wnd_proc;
    wc.hInstance     = hinst;
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = CLS_VIEWER;
    RegisterClassExW(&wc);
    g_viewer_reg = 1;
}

static HWND viewer_create_shell(HWND owner, HINSTANCE hinst, ViewerState* v, const WCHAR* title) {
    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int ww = sw * 72 / 100;
    int wh = sh * 76 / 100;
    HWND hw;
    if (ww < 640) ww = 640;
    if (wh < 480) wh = 480;
    if (ww > 1280) ww = 1280;
    if (wh > 860)  wh = 860;

    if (g_viewer_hwnd && IsWindow(g_viewer_hwnd)) {
        DestroyWindow(g_viewer_hwnd);
        g_viewer_hwnd = NULL;
    }
    viewer_register(hinst);
    hw = CreateWindowExW(WS_EX_APPWINDOW, CLS_VIEWER, title,
                         WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                         (sw - ww) / 2, (sh - wh) / 2, ww, wh,
                         owner, NULL, hinst, NULL);
    if (!hw) return NULL;
    SetWindowLongPtrW(hw, GWLP_USERDATA, (LONG_PTR)v);
    xp_set_dark_titlebar(hw, v->theme.is_dark ? TRUE : FALSE);
    g_viewer_hwnd = hw;

    {
        RECT rc;
        GetClientRect(hw, &rc);
        viewer_layout_toolbar(v, rc.right - rc.left);
        viewer_fit_to_window(v, hw);
    }
    ShowWindow(hw, SW_SHOW);
    UpdateWindow(hw);
    return hw;
}

void viewer_open_diagram(HWND owner, HINSTANCE hinst,
                         const WCHAR* lang, size_t lang_len,
                         const WCHAR* src, size_t src_len,
                         const Theme* th, int dpi) {
    ViewerState* v = (ViewerState*)xp_calloc(1, sizeof(ViewerState));
    HDC scr;
    DiagMeasurer meas;
    if (!v) return;
    v->is_diagram = 1;
    v->theme      = th ? *th : *theme_get(THEME_LIGHT);
    v->dpi        = dpi >= 72 ? dpi : 96;
    v->bar_h      = MulDiv(36, v->dpi, 96);
    v->hover_btn  = -1;
    v->zoom_pct   = 100;
    diagram_theme_from_app(&v->dth, &v->theme);

    scr = GetDC(owner);
    font_cache_init(&v->fc, scr, v->dpi, 100);
    meas.hdc = scr;
    meas.fc  = &v->fc;
    diagram_scene_init(&v->scene);
    diagram_compile(&v->scene, lang, lang_len, src, src_len, &v->dth, &meas);
    if (scr) ReleaseDC(owner, scr);

    if (v->scene.has_error || v->scene.unsupported) {
        diagram_scene_free(&v->scene);
        font_cache_free(&v->fc);
        xp_free(v);
        return;
    }

    if (!viewer_create_shell(owner, hinst, v, i18n_get(STR_DIAG_VIEWER_TITLE))) {
        diagram_scene_free(&v->scene);
        font_cache_free(&v->fc);
        xp_free(v);
    }
}

void viewer_open_image(HWND owner, HINSTANCE hinst,
                       HBITMAP hbmp, int img_w, int img_h,
                       const WCHAR* img_path, const Theme* th, int dpi) {
    ViewerState* v;
    HDC scr;
    HBITMAP copy_bmp;
    if (!hbmp || img_w <= 0 || img_h <= 0) return;

    v = (ViewerState*)xp_calloc(1, sizeof(ViewerState));
    if (!v) return;
    v->is_diagram = 0;
    v->theme      = th ? *th : *theme_get(THEME_LIGHT);
    v->dpi        = dpi >= 72 ? dpi : 96;
    v->bar_h      = MulDiv(36, v->dpi, 96);
    v->hover_btn  = -1;
    v->zoom_pct   = 100;
    if (img_path) xp_wcscpy_s(v->img_path, MAX_PATH, img_path);

    /* Clone bitmap so viewer remains independent if document reloads */
    copy_bmp = (HBITMAP)CopyImage(hbmp, IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
    if (!copy_bmp) {
        xp_free(v);
        return;
    }
    v->img_bmp = copy_bmp;
    v->img_w   = img_w;
    v->img_h   = img_h;

    scr = GetDC(owner);
    font_cache_init(&v->fc, scr, v->dpi, 100);
    if (scr) ReleaseDC(owner, scr);

    if (!viewer_create_shell(owner, hinst, v, i18n_get(STR_IMG_VIEWER_TITLE))) {
        DeleteObject(v->img_bmp);
        font_cache_free(&v->fc);
        xp_free(v);
    }
}

void viewer_close_all(void) {
    if (g_viewer_hwnd && IsWindow(g_viewer_hwnd)) {
        DestroyWindow(g_viewer_hwnd);
    }
    g_viewer_hwnd = NULL;
}
