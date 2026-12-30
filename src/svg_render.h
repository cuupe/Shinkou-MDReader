#ifndef SHINKOU_SVG_RENDER_H
#define SHINKOU_SVG_RENDER_H

#include "xp_crt.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Pure C, Zero-CRT SVG 1.1 subset parser & rasterizer -> Win32 HBITMAP.
 * Supports: <svg width height viewBox>, <g transform>, <rect>, <circle>,
 * <ellipse>, <line>, <polyline>, <polygon>, <path d="MLHVC SQTAZ">, <text>,
 * inline style="", fill, stroke, stroke-width, stroke-dasharray, rx/ry. */
HBITMAP svg_load_file_to_bitmap(const WCHAR* path, int* out_w, int* out_h);

/* Fast header-only dimension probe for <svg width height viewBox> (zero HBITMAP!) */
int     svg_probe_file_size(const WCHAR* path, int* out_w, int* out_h);

/* Parse in-memory UTF-8 SVG buffer into HBITMAP (useful for unit tests & previews) */
HBITMAP svg_render_utf8_to_bitmap(const char* svg_utf8, size_t len, int* out_w, int* out_h);

#ifdef __cplusplus
}
#endif

#endif /* SHINKOU_SVG_RENDER_H */
