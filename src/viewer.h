#ifndef SHINKOU_VIEWER_H
#define SHINKOU_VIEWER_H

#include "xp_crt.h"
#include "theme.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Open interactive zoom/pan vector Diagram Viewer window (25%..600% wheel zoom, drag pan, copy, export SVG/PNG) */
void viewer_open_diagram(HWND owner, HINSTANCE hinst,
                         const WCHAR* lang, size_t lang_len,
                         const WCHAR* src, size_t src_len,
                         const Theme* th, int dpi);

/* Open interactive zoom/pan/rotate Image Viewer lightbox window */
void viewer_open_image(HWND owner, HINSTANCE hinst,
                       HBITMAP hbmp, int img_w, int img_h,
                       const WCHAR* img_path, const Theme* th, int dpi);

/* Close any open viewer window cleanly on app exit */
void viewer_close_all(void);

#ifdef __cplusplus
}
#endif

#endif /* SHINKOU_VIEWER_H */
