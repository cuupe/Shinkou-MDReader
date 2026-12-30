#ifndef MD_DOC_H
#define MD_DOC_H

#include "xp_crt.h"
#include "syntax.h"

/* Run style bitmask */
#define RUN_BOLD         0x0001u
#define RUN_ITALIC       0x0002u
#define RUN_CODE         0x0004u
#define RUN_STRIKE       0x0008u
#define RUN_UNDERLINE    0x0010u
#define RUN_LINK         0x0020u
#define RUN_HIGHLIGHT    0x0040u
#define RUN_SUP          0x0080u
#define RUN_SUB          0x0100u
#define RUN_MATH         0x0200u
#define RUN_KBD          0x0400u
#define RUN_FOOTNOTE_REF 0x0800u
#define RUN_SPOILER      0x1000u
#define RUN_HARD_BREAK   0x2000u
#define RUN_IMAGE        0x4000u
#define RUN_MATH_DISPLAY 0x8000u

typedef enum DocAdmonType {
    ADMON_NONE = 0,
    ADMON_NOTE,
    ADMON_TIP,
    ADMON_IMPORTANT,
    ADMON_WARNING,
    ADMON_CAUTION
} DocAdmonType;

typedef enum DocBlockType {
    BLK_PARAGRAPH = 0,
    BLK_HEADING,
    BLK_CODE,
    BLK_DIAGRAM,
    BLK_HR,
    BLK_TABLE,
    BLK_MATH_DISPLAY,
    BLK_FRONTMATTER,
    BLK_FOOTNOTE_SEP
} DocBlockType;

typedef enum DocListMarker {
    MARKER_NONE = 0,
    MARKER_UL,
    MARKER_OL,
    MARKER_TASK_UNCHECKED,
    MARKER_TASK_CHECKED
} DocListMarker;

typedef enum DocAlign {
    ALIGN_LEFT = 0,
    ALIGN_CENTER,
    ALIGN_RIGHT
} DocAlign;

typedef struct DocRun {
    uint32_t text_off;
    uint32_t text_len;
    uint32_t style;
    int32_t  link_idx;
    int32_t  img_idx;
} DocRun;

typedef struct DocLink {
    uint32_t href_off;
    uint32_t href_len;
    uint32_t title_off;
    uint32_t title_len;
    uint8_t  is_internal;
    uint8_t  is_footnote;
} DocLink;

typedef struct DocImage {
    uint32_t src_off;
    uint32_t src_len;
    uint32_t alt_off;
    uint32_t alt_len;
    uint32_t title_off;
    uint32_t title_len;
    HBITMAP  hbmp;
    int      width;
    int      height;
    int      req_w;   /* optional HTML <img width="..."> */
    int      req_h;   /* optional HTML <img height="..."> */
    uint8_t  attempted;
    uint8_t  probed;
    uint8_t  load_failed;
} DocImage;

typedef struct DocCodeLine {
    uint32_t text_off;
    uint32_t text_len;
    uint8_t  start_state; /* multi-line comment state at start of line */
} DocCodeLine;

typedef struct DocTableCell {
    uint32_t run_start;
    uint32_t run_count;
    uint8_t  align;
    uint8_t  is_header;
} DocTableCell;

typedef struct DocTableRow {
    uint32_t cell_start;
    uint32_t cell_count;
    uint8_t  is_header;
} DocTableRow;

typedef struct DocFrontItem {
    uint32_t key_off;
    uint32_t key_len;
    uint32_t val_off;
    uint32_t val_len;
} DocFrontItem;

typedef struct DocTocItem {
    uint32_t block_idx;
    uint8_t  level;
    uint32_t text_off;
    uint32_t text_len;
    uint32_t anchor_off;
    uint32_t anchor_len;
} DocTocItem;

typedef struct DocBlock {
    DocBlockType type;
    uint8_t      heading_level;
    uint8_t      quote_depth;
    uint8_t      list_depth;
    uint8_t      list_marker;
    uint32_t     list_number;
    uint8_t      admon_type;
    uint8_t      admon_is_first;
    uint8_t      is_tight_list;
    uint8_t      is_footnote_def;
    uint32_t     footnote_id;
    uint32_t     anchor_off;
    uint32_t     anchor_len;
    uint32_t     run_start;
    uint32_t     run_count;
    /* Extra per-type payload */
    uint32_t     extra_off;  /* CODE: lang_off, TABLE: align_start, FM: fm_start */
    uint32_t     extra_len;  /* CODE: lang_len, TABLE: col_count,   FM: fm_count */
    uint32_t     aux_start;  /* CODE/DIAGRAM: code_line_start, TABLE: table_row_start */
    uint32_t     aux_count;  /* CODE/DIAGRAM: code_line_count, TABLE: table_row_count */
    uint8_t      syn_lang;
    /* Diagram metadata (raw code always retained in code_lines + diag_src_off..len) */
    uint32_t     diag_src_off;
    uint32_t     diag_src_len;
    uint8_t      diag_type;
    uint8_t      diag_show_source;
} DocBlock;

typedef struct MdDoc {
    XpWBuf        pool;          /* Unified UTF-16 string pool */

    DocBlock*     blocks;
    uint32_t      block_count;
    uint32_t      block_cap;

    DocRun*       runs;
    uint32_t      run_count;
    uint32_t      run_cap;

    DocLink*      links;
    uint32_t      link_count;
    uint32_t      link_cap;

    DocImage*     images;
    uint32_t      image_count;
    uint32_t      image_cap;

    DocCodeLine*  code_lines;
    uint32_t      code_line_count;
    uint32_t      code_line_cap;

    DocTableRow*  table_rows;
    uint32_t      table_row_count;
    uint32_t      table_row_cap;

    DocTableCell* table_cells;
    uint32_t      table_cell_count;
    uint32_t      table_cell_cap;

    uint8_t*      table_aligns;
    uint32_t      table_align_count;
    uint32_t      table_align_cap;

    DocFrontItem* fm_items;
    uint32_t      fm_count;
    uint32_t      fm_cap;

    DocTocItem*   toc;
    uint32_t      toc_count;
    uint32_t      toc_cap;

    WCHAR         base_dir[MAX_PATH];
    uint32_t      word_count;
    uint32_t      char_count;
    int           parse_us;      /* Parse time in microseconds */
} MdDoc;

/* Parse UTF-8 markdown into MdDoc (returns NULL on OOM). */
MdDoc* md_doc_parse(const char* utf8, size_t len, const WCHAR* base_dir);

/* Create a raw-source view document (for Ctrl+U Source Mode). */
MdDoc* md_doc_parse_raw_source(const char* utf8, size_t len, const WCHAR* base_dir);

/* Free MdDoc and all GDI image bitmaps */
void   md_doc_free(MdDoc* doc);

/* Lazy image loading / header-only dimension probing / on-demand full decode */
int     md_doc_resolve_image_path(const MdDoc* doc, int32_t img_idx, WCHAR* out, size_t cap);
void    md_doc_probe_image(MdDoc* doc, int32_t img_idx);
void    md_doc_ensure_image(MdDoc* doc, int32_t img_idx);
HBITMAP md_doc_load_image_full(const MdDoc* doc, int32_t img_idx, int* out_w, int* out_h);

/* Find block index matching an internal #anchor (returns -1 if not found) */
int    md_doc_find_anchor(const MdDoc* doc, const WCHAR* anchor, size_t len);

/* Export UTF-8 Markdown to standalone HTML5 with theme CSS (theme_id: 0=Light, 1=Dark, 2=Sepia) */
char*  md_doc_export_html(const MdDoc* doc, const WCHAR* title, int theme_id, size_t* out_len);

#endif /* MD_DOC_H */
