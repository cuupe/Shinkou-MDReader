#ifndef MATH_RENDER_H
#define MATH_RENDER_H

#include "xp_crt.h"
#include "theme.h"

typedef struct MathMetrics {
    int width;
    int ascent;   /* pixels above text baseline */
    int descent;  /* pixels below text baseline */
} MathMetrics;

/* Measure a LaTeX expression (UTF-16) for exact 2D box dimensions */
void math_measure(HDC hdc, FontCache* fc, const WCHAR* latex, size_t len,
                  int base_logical_px, int is_display, MathMetrics* out);

/* Draw a LaTeX expression (UTF-16) with baseline aligned at (x, baseline_y) */
void math_draw(HDC hdc, FontCache* fc, const WCHAR* latex, size_t len,
               int x, int baseline_y, int base_logical_px, int is_display,
               COLORREF color);

/* Free cached laid-out math ASTs (called on app shutdown / font reset) */
void math_cache_clear(void);

#endif /* MATH_RENDER_H */
