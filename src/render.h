#ifndef RENDER_H
#define RENDER_H

#include "layout.h"
#include "theme.h"
#include "i18n.h"
#include "anno.h"

typedef struct RenderSurface {
    HDC     mem_dc;
    HBITMAP bmp;
    HGDIOBJ old_bmp;
    int     w;
    int     h;
    int     cap_w;
    int     cap_h;
} RenderSurface;

typedef struct RenderBgCache {
    WCHAR    raw_path[MAX_PATH];
    HBITMAP  raw_bmp;
    int      raw_w;
    int      raw_h;

    HBITMAP  proc_bmp;
    int      proc_w;
    int      proc_h;
    int      cached_auto;
    int      cached_opacity;
    COLORREF cached_veil;
    uint32_t proc_gen;

    /* Viewport-sized native DDB cache (1:1 BitBlt during scroll, zero HALFTONE per frame!) */
    HDC      view_dc;
    HBITMAP  view_bmp;
    HGDIOBJ  view_old;
    int      view_w;
    int      view_h;
    int      view_fit;
    COLORREF view_bg;
    uint32_t view_proc_gen;
} RenderBgCache;

typedef struct RenderViewState {
    int              scroll_y;
    int              has_selection;
    uint32_t         sel_start;
    uint32_t         sel_end;
    int32_t          hover_link_idx;
    int32_t          hover_copy_blk;
    int32_t          copied_blk;
    int32_t          hover_diag_blk;
    int              hover_diag_btn;
    const FindMatch* matches;
    int              match_count;
    int              cur_match;
    const AnnoDoc*   anno;
    RenderBgCache*   bg_cache;
    int              scroll_w;
    int              sb_hover;
    int              sb_dragging;
    int              eyedrop_active;
    int              eyedrop_x;
    int              eyedrop_y;
    COLORREF         eyedrop_color;
    int              has_clip;
    RECT             clip_rc;
    int              is_print; /* 1 = vector Print/PDF mode (pure GDI diagrams, no screen buttons) */
    int              fast_interactive; /* 1 = live resize/splitter/zoom (skip HALFTONE & GDI+ re-rasterization) */
} RenderViewState;

typedef struct RenderSidebarState {
    int            scroll_y;
    int            active_toc;       /* doc->toc index */
    int            hover_vis_row;    /* visible row index, or -1 */
    int            hover_collapse_btn;
    int            item_height;
    const uint8_t* toc_collapsed;    /* length >= doc->toc_count, 1=collapsed */
    uint32_t       toc_collapsed_cap;
} RenderSidebarState;

void render_surface_init(RenderSurface* rs);
void render_surface_free(RenderSurface* rs);
HDC  render_surface_begin(RenderSurface* rs, HDC target_dc, int w, int h);
void render_surface_present(RenderSurface* rs, HDC target_dc, int dst_x, int dst_y, int w, int h);

void render_bg_cache_init(RenderBgCache* bc);
void render_bg_cache_free(RenderBgCache* bc);
void render_bg_cache_adopt_raw(RenderBgCache* bc, const WCHAR* path, HBITMAP hbmp, int w, int h);
void render_img_cache_clear(void);
void render_cleanup_resources(void);

/* Compute and draw floating Eyedropper color preview badge */
void render_eyedropper_rect(int view_w, int view_h, int scroll_w,
                            const FontCache* fc, int ex, int ey, RECT* out_rc);
void render_eyedropper_badge(HDC hdc, int view_w, int view_h, int scroll_w,
                             const Theme* th, FontCache* fc,
                             int ex, int ey, COLORREF col);

/* Build flat list of currently visible TOC items respecting collapsed parent headings */
int  sidebar_collect_visible(const MdDoc* doc, const uint8_t* collapsed, uint32_t collapsed_cap,
                             int* out_toc_idx, uint8_t* out_has_child, int max_out);

/* Compute collapse button rect inside expanded sidebar header */
void sidebar_get_collapse_btn_rect(const FontCache* fc, int w, RECT* out);

/* Compute themed document scrollbar thumb geometry (returns 1 if scrollable, 0 if fits) */
int  render_doc_scrollbar_metrics(int view_h, int total_h, int scroll_y, int dpi,
                                  int* out_thumb_y, int* out_thumb_h);

/* Paint Markdown document viewport (virtualized) */
void render_document(HDC hdc, int view_w, int view_h,
                     const MdDoc* doc, const DocLayout* lo,
                     const Theme* th, FontCache* fc,
                     const RenderViewState* st);

/* Paint expanded TOC outline sidebar with collapsible heading hierarchy & collapse button */
void render_sidebar(HDC hdc, int w, int h,
                    const MdDoc* doc, const Theme* th, FontCache* fc,
                    const RenderSidebarState* st);

/* Paint slim collapsed sidebar rail with 1-click expand button */
void render_sidebar_rail(HDC hdc, int w, int h,
                         const Theme* th, FontCache* fc, int hover_expand);

/* Paint clean bottom status bar */
void render_statusbar(HDC hdc, int w, int h,
                      const Theme* th, FontCache* fc,
                      const WCHAR* left_text, const WCHAR* right_text);

#endif /* RENDER_H */
