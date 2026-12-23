#ifndef RENDER_H
#define RENDER_H

#include "layout.h"
#include "theme.h"
#include "i18n.h"

typedef struct RenderSurface {
    HDC     mem_dc;
    HBITMAP bmp;
    HGDIOBJ old_bmp;
    int     w;
    int     h;
} RenderSurface;

typedef struct RenderViewState {
    int              scroll_y;
    int              has_selection;
    uint32_t         sel_start;
    uint32_t         sel_end;
    int32_t          hover_link_idx;
    int32_t          hover_copy_blk;
    int32_t          copied_blk;
    const FindMatch* matches;
    int              match_count;
    int              cur_match;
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

/* Build flat list of currently visible TOC items respecting collapsed parent headings */
int  sidebar_collect_visible(const MdDoc* doc, const uint8_t* collapsed, uint32_t collapsed_cap,
                             int* out_toc_idx, uint8_t* out_has_child, int max_out);

/* Compute collapse button rect inside expanded sidebar header */
void sidebar_get_collapse_btn_rect(const FontCache* fc, int w, RECT* out);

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
