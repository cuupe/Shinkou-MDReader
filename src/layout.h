#ifndef LAYOUT_H
#define LAYOUT_H

#include "md_doc.h"
#include "theme.h"

typedef struct LayoutSeg {
    int      x;
    int      w;
    int      h;
    int      ascent;
    uint32_t text_off;
    uint32_t text_len;
    uint32_t style;
    int32_t  link_idx;
    int32_t  img_idx;
    uint32_t flat_pos;
} LayoutSeg;

typedef struct LayoutLine {
    int      y;
    int      height;
    int      baseline;
    uint32_t seg_start;
    uint32_t seg_count;
    int32_t  code_line_idx; /* >= 0 for code block lines */
    int32_t  code_line_num; /* 1-based line number */
    uint32_t flat_pos;      /* for code lines: start pos in flat_text */
    uint32_t flat_len;      /* for code lines: char length in flat_text */
} LayoutLine;

typedef struct LayoutCellBox {
    int      x;
    int      y;
    int      w;
    int      h;
    uint32_t line_start;
    uint32_t line_count;
    uint8_t  align;
    uint8_t  is_header;
} LayoutCellBox;

typedef struct LayoutBlock {
    uint32_t doc_block_idx;
    int      x_left;
    int      x_right;
    int      y_top;
    int      y_bottom;
    uint32_t line_start;
    uint32_t line_count;
    RECT     copy_btn_rc;
    int      code_header_h;
    int      code_gutter_w;
    uint32_t cell_start;
    uint32_t cell_count;
    uint32_t row_count;
    uint32_t col_count;
    int      admon_hdr_h;
    int      fm_key_w;
    /* Diagram block layout & toolbar button geometry */
    int      diag_draw_x;
    int      diag_draw_y;
    int      diag_draw_w;
    int      diag_draw_h;
    int      diag_banner_h;   /* > 0 if syntax error or unsupported banner shown */
    int      diag_error_line; /* 1-based line highlighted in error fallback */
    uint8_t  diag_mode;       /* 0=graphic, 1=source, 2=error, 3=unsupported */
    RECT     diag_btn_src_rc;
    RECT     diag_btn_zoom_rc;
    RECT     diag_btn_svg_rc;
} LayoutBlock;

typedef enum DiagBtnId {
    DIAG_BTN_NONE = 0,
    DIAG_BTN_SOURCE,
    DIAG_BTN_ZOOM,
    DIAG_BTN_SVG,
    DIAG_BTN_COPY
} DiagBtnId;

typedef struct FindMatch {
    uint32_t flat_start;
    uint32_t flat_len;
    int      doc_y;
} FindMatch;

typedef struct HitResult {
    int      valid;
    uint32_t flat_pos;
    int32_t  link_idx;       /* >= 0 if hovering a link */
    int32_t  copy_block_idx; /* >= 0 if hovering a code/diagram [Copy] button (index into doc->blocks) */
    int32_t  img_idx;        /* >= 0 if clicking an image */
    int32_t  diag_block_idx; /* >= 0 if clicking a BLK_DIAGRAM block */
    int      diag_btn;       /* DiagBtnId */
    int32_t  layout_blk_idx;
} HitResult;

typedef struct DocLayout {
    LayoutBlock*   blocks;
    uint32_t       block_count;
    uint32_t       block_cap;

    LayoutLine*    lines;
    uint32_t       line_count;
    uint32_t       line_cap;

    LayoutSeg*     segs;
    uint32_t       seg_count;
    uint32_t       seg_cap;

    LayoutCellBox* cells;
    uint32_t       cell_count;
    uint32_t       cell_cap;

    /* Flat document text in exact visual order for O(1) Copy & O(N) Find */
    XpWBuf         flat_text;
    int*           flat_line_y; /* parallel to lines? No, compute via Find lookup */

    int            viewport_w;
    int            content_x;
    int            content_w;
    int            total_height;
    int            layout_us;
} DocLayout;

void   layout_init(DocLayout* lo);
void   layout_free(DocLayout* lo);

/* Compute content column origin & width for a given viewport & wide mode */
void   layout_compute_metrics(const FontCache* fc, int viewport_w, int wide_mode,
                              int* out_content_x, int* out_content_w);

/* Fast O(N) horizontal-only shift when viewport_w changes but content_w is unchanged */
void   layout_shift_x(DocLayout* lo, int new_viewport_w, int new_content_x);

/* Recompute complete document layout for given viewport width & font cache */
void   layout_build(DocLayout* lo, MdDoc* doc, HDC hdc, FontCache* fc,
                    int viewport_w, int wide_mode);

/* Binary search first layout block with y_bottom >= scroll_y */
uint32_t layout_first_visible_block(const DocLayout* lo, int scroll_y);

/* Get Y position of a DocBlock index (for TOC / anchor jumps) */
int    layout_get_block_y(const DocLayout* lo, uint32_t doc_block_idx);

/* Find active TOC item index for current scroll_y */
int    layout_active_toc_index(const DocLayout* lo, const MdDoc* doc, int scroll_y);

/* Hit-test document coordinates (doc_x, doc_y) */
void   layout_hit_test(const DocLayout* lo, const MdDoc* doc, HDC hdc, FontCache* fc,
                       int doc_x, int doc_y, HitResult* out);

/* Zero-GDI O(log B) hover check for links, code [Copy], & diagram toolbar buttons */
void   layout_hover_test(const DocLayout* lo, const MdDoc* doc,
                         int doc_x, int doc_y,
                         int32_t* out_link_idx, int32_t* out_copy_blk);
void   layout_hover_test_ex(const DocLayout* lo, const MdDoc* doc,
                            int doc_x, int doc_y,
                            int32_t* out_link_idx, int32_t* out_copy_blk,
                            int32_t* out_diag_blk, int* out_diag_btn);

/* Find all case-insensitive occurrences of query in flat_text */
int    layout_find_all(const DocLayout* lo, const WCHAR* query, size_t qlen,
                       FindMatch** out_matches, int* out_count);

/* Extract text slice [a, b) with CRLF normalization for clipboard */
WCHAR* layout_copy_selection(const DocLayout* lo, uint32_t a, uint32_t b, size_t* out_len);

/* Extract raw code text of a BLK_CODE block with CRLF for [Copy] button */
WCHAR* layout_copy_code_block(const MdDoc* doc, uint32_t doc_block_idx, size_t* out_len);

#endif /* LAYOUT_H */
