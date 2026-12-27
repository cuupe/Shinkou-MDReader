#ifndef ANNO_H
#define ANNO_H

#include "xp_crt.h"

typedef enum AnnoTool {
    ANNO_TOOL_SELECT     = 0,
    ANNO_TOOL_HIGHLIGHT  = 1,
    ANNO_TOOL_PEN        = 2,
    ANNO_TOOL_MARKER     = 3,
    ANNO_TOOL_ERASER     = 4,
    ANNO_TOOL_EYEDROPPER = 5
} AnnoTool;

typedef enum AnnoImportResult {
    ANNO_IMPORT_OK           = 0,
    ANNO_IMPORT_ERR_OPEN     = -1,
    ANNO_IMPORT_ERR_FORMAT   = -2,
    ANNO_IMPORT_ERR_MISMATCH = -3
} AnnoImportResult;

/* Text annotation style flags (can be layered independently on the same range!) */
#define ANNO_STYLE_BG        0x01u
#define ANNO_STYLE_FG        0x02u
#define ANNO_STYLE_UNDERLINE 0x04u
#define ANNO_STYLE_WAVY      0x08u
#define ANNO_STYLE_STRIKE    0x10u

typedef struct AnnoHighlight {
    uint32_t flat_start;
    uint32_t flat_end;
    COLORREF color;
    uint8_t  flags; /* ANNO_STYLE_* */
    uint32_t seq;
    /* Text anchor for resilient relocation when original Markdown is edited */
    uint8_t  anchor_len;
    uint8_t  pre_len;
    uint8_t  post_len;
    WCHAR    anchor_text[48];
    WCHAR    anchor_pre[16];
    WCHAR    anchor_post[16];
} AnnoHighlight;

/* Stored in 1/10th logical px relative to (layout.content_x, 0) at 96 DPI & 100% zoom */
typedef struct AnnoPoint {
    int32_t x;
    int32_t y;
} AnnoPoint;

typedef struct AnnoStroke {
    COLORREF   color;
    int        width_px; /* logical px at 96 DPI, 100% zoom */
    uint8_t    alpha;    /* 255 = solid pen, ~96 = translucent marker */
    uint32_t   seq;
    int32_t    min_x;
    int32_t    max_x;
    int32_t    min_y;
    int32_t    max_y;
    AnnoPoint* pts;
    uint32_t   pt_count;
    uint32_t   pt_cap;
} AnnoStroke;

typedef enum AnnoBgFit {
    ANNO_BGFIT_COVER   = 0, /* Center-crop to fill viewport keeping aspect ratio */
    ANNO_BGFIT_CONTAIN = 1, /* Fit whole image inside viewport keeping aspect ratio */
    ANNO_BGFIT_STRETCH = 2, /* Stretch to fill viewport */
    ANNO_BGFIT_TILE    = 3, /* Tile seamless pattern / texture */
    ANNO_BGFIT_CENTER  = 4  /* Native 1:1 size centered (clips edges if larger) */
} AnnoBgFit;

#define ANNO_HISTORY_MAX 64

typedef struct AnnoSnapshot {
    AnnoHighlight* highlights;
    uint32_t       hl_count;
    AnnoStroke*    strokes;
    uint32_t       stroke_count;
    int            has_custom_bg;
    COLORREF       custom_bg;
    int            has_custom_fg;
    COLORREF       custom_fg;
    int            has_bg_img;
    WCHAR          bg_img_path[MAX_PATH];
    AnnoBgFit      bg_img_fit;
    int            bg_img_opacity;
    int            bg_img_auto;
    uint32_t       next_seq;
} AnnoSnapshot;

typedef struct AnnoDoc {
    /* Current bound Markdown document identity (SHA-256 of exact UTF-8 buffer) */
    char           doc_sha256[65];
    size_t         doc_size;
    WCHAR          doc_name[MAX_PATH];

    /* Ephemeral reading annotations (never written into .md; only saved explicitly to .mdnote) */
    AnnoHighlight* highlights;
    uint32_t       hl_count;
    uint32_t       hl_cap;

    AnnoStroke*    strokes;
    uint32_t       stroke_count;
    uint32_t       stroke_cap;

    /* Per-document reading appearance overrides (saved into .mdnote) */
    int            has_custom_bg;
    COLORREF       custom_bg;
    int            has_custom_fg;
    COLORREF       custom_fg;
    int            has_bg_img;
    WCHAR          bg_img_path[MAX_PATH];
    AnnoBgFit      bg_img_fit;
    int            bg_img_opacity; /* 10..100 (default 35) */
    int            bg_img_auto;    /* 1 = auto blur + contrast soften + theme veil */

    /* Full Undo / Redo snapshot stacks (covers add, erase, clear, custom bg/fg/img, import) */
    AnnoSnapshot*  undo_stack;
    int            undo_count;
    AnnoSnapshot*  redo_stack;
    int            redo_count;

    /* Active tool & style settings */
    AnnoTool       active_tool;
    COLORREF       hl_color;
    COLORREF       fg_color;
    COLORREF       pen_color;
    int            pen_width;    /* logical px (2, 4, 7, 16) */
    int            auto_align;   /* 1 = auto-snap horizontal/vertical strokes & text lines */

    uint32_t       next_seq;
    int            dirty;
    WCHAR          mdnote_path[MAX_PATH];
} AnnoDoc;

/* Pure Zero-CRT SHA-256 hex digest (64 lowercase hex chars + NUL) */
void anno_sha256_hex(const void* data, size_t len, char out_hex[65]);

void anno_init(AnnoDoc* ad);
void anno_free(AnnoDoc* ad);

/* Update bound document hash/name; if clear_data != 0, resets ephemeral annotations & custom bg */
void anno_bind_document(AnnoDoc* ad, const char* utf8, size_t len, const WCHAR* doc_name, int clear_data);

/* Clear operations */
void anno_clear_highlights(AnnoDoc* ad);
void anno_clear_strokes(AnnoDoc* ad);
void anno_clear_all(AnnoDoc* ad);
int  anno_has_any(const AnnoDoc* ad);
int  anno_has_unsaved(const AnnoDoc* ad);

/* Capture / relocate text highlight anchors when document text changes */
void anno_capture_anchors(AnnoDoc* ad, const WCHAR* flat_text, size_t flat_len);
int  anno_relocate_anchors(AnnoDoc* ad, const WCHAR* flat_text, size_t flat_len);

/* Export highlighted/annotated excerpts into standalone UTF-8 Markdown review notes */
char* anno_export_markdown(const AnnoDoc* ad, const WCHAR* flat_text, size_t flat_len,
                           const WCHAR* doc_title, size_t* out_len);

/* Highlight / rich text annotation operations (bg, fg font color, underline, wavy, strike) */
int  anno_add_text_style(AnnoDoc* ad, uint32_t flat_a, uint32_t flat_b, COLORREF color, uint8_t flags);
int  anno_add_highlight(AnnoDoc* ad, uint32_t flat_a, uint32_t flat_b, COLORREF color);
int  anno_remove_highlight_at(AnnoDoc* ad, uint32_t flat_pos);
int  anno_remove_highlights_in_range(AnnoDoc* ad, uint32_t flat_a, uint32_t flat_b);
int  anno_has_highlight_at(const AnnoDoc* ad, uint32_t flat_pos);

/* Brush stroke operations (coordinates in 1/10th logical px relative to content_x) */
int  anno_stroke_begin(AnnoDoc* ad, COLORREF color, int width_px, uint8_t alpha, int32_t x10, int32_t y10);
int  anno_stroke_add_point(AnnoDoc* ad, int32_t x10, int32_t y10);
int  anno_stroke_set_straight(AnnoDoc* ad, int32_t x10, int32_t y10);
int  anno_stroke_auto_align(AnnoDoc* ad, int has_line, int32_t line_top10, int32_t line_base10,
                            int32_t line_bot10, int force_straight);
void anno_stroke_end(AnnoDoc* ad);
int  anno_erase_stroke_at(AnnoDoc* ad, int32_t x10, int32_t y10, int32_t radius10);

/* Full Undo / Redo snapshot history */
void anno_push_undo(AnnoDoc* ad);
void anno_discard_top_undo(AnnoDoc* ad);
void anno_clear_history(AnnoDoc* ad);
int  anno_can_undo(const AnnoDoc* ad);
int  anno_can_redo(const AnnoDoc* ad);
int  anno_undo(AnnoDoc* ad);
int  anno_redo(AnnoDoc* ad);
int  anno_undo_last(AnnoDoc* ad);

/* Coordinate conversion helpers between screen-space doc coords and 1/10th logical coords */
int32_t anno_to_logical10(int screen_px, int dpi, int zoom_pct);
int     anno_from_logical10(int32_t log10, int dpi, int zoom_pct);

/* Save / Import .mdnote sidecar files (strictly checks doc_sha256 + doc_size on import!) */
int anno_save_file(AnnoDoc* ad, const WCHAR* path);
AnnoImportResult anno_import_file(AnnoDoc* ad, const WCHAR* path,
                                  WCHAR* out_expected_name, size_t name_cap,
                                  char out_expected_hash[65]);

#endif /* ANNO_H */
