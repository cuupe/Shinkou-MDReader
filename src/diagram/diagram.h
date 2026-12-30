#ifndef SHINKOU_DIAGRAM_H
#define SHINKOU_DIAGRAM_H

#include "../xp_crt.h"
#include "../theme.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Supported diagram types (P0 + P1 Mermaid & legacy Typora aliases) */
typedef enum DiagramType {
    DIAGRAM_UNKNOWN = 0,
    DIAGRAM_FLOWCHART,    /* flowchart / graph / flow */
    DIAGRAM_SEQUENCE,     /* sequenceDiagram / sequence */
    DIAGRAM_CLASS,        /* classDiagram */
    DIAGRAM_STATE,        /* stateDiagram / stateDiagram-v2 */
    DIAGRAM_ER,           /* erDiagram */
    DIAGRAM_PIE,          /* pie */
    DIAGRAM_GANTT,        /* gantt */
    DIAGRAM_TIMELINE,     /* timeline */
    DIAGRAM_MINDMAP,      /* mindmap */
    DIAGRAM_XY            /* xychart-beta / xychart */
} DiagramType;

/* Unified vector draw command types (shared across GDI, GDI+, SVG, Print/PDF) */
typedef enum DiagCmdType {
    DCMD_LINE = 1,
    DCMD_POLYLINE,
    DCMD_BEZIER,
    DCMD_RECT,
    DCMD_ROUND_RECT,
    DCMD_ELLIPSE,
    DCMD_POLYGON,
    DCMD_PIE_SLICE,
    DCMD_TEXT,
    DCMD_CLIP_PUSH,
    DCMD_CLIP_POP
} DiagCmdType;

/* Line dash styles */
typedef enum DiagDashStyle {
    DDASH_SOLID = 0,
    DDASH_DASHED,
    DDASH_DOTTED
} DiagDashStyle;

/* Text alignment */
typedef enum DiagAlignH {
    DALIGN_LEFT = 0,
    DALIGN_CENTER,
    DALIGN_RIGHT
} DiagAlignH;

typedef enum DiagAlignV {
    DVALIGN_TOP = 0,
    DVALIGN_MIDDLE,
    DVALIGN_BOTTOM
} DiagAlignV;

typedef struct DiagPoint {
    int x;
    int y;
} DiagPoint;

/* Single vector drawing primitive in logical 96-DPI pixel coordinates */
typedef struct DiagDrawCmd {
    uint8_t  type;        /* DiagCmdType */
    uint8_t  dash;        /* DiagDashStyle */
    uint8_t  has_fill;
    uint8_t  has_stroke;
    uint8_t  bold;
    uint8_t  italic;
    uint8_t  align_h;     /* DiagAlignH */
    uint8_t  align_v;     /* DiagAlignV */
    int      stroke_w;    /* logical px (default 1..4) */
    COLORREF fill_col;
    COLORREF stroke_col;  /* also text color for DCMD_TEXT */
    int      x, y, w, h;  /* rect / round_rect / ellipse / text box / clip / pie(cx,cy,r,start10) */
    int      p1, p2;      /* rx (round_rect) / sweep10 (pie) / x2,y2 (line) / font_px (text) */
    int      p3, p4;      /* bezier cx1,cy1 or extra */
    int      p5, p6;      /* bezier cx2,cy2 */
    uint32_t pts_start;   /* index into scene->pts for POLYLINE / POLYGON */
    uint32_t pts_count;
    uint32_t text_off;    /* offset into scene->text_pool (UTF-16) for DCMD_TEXT */
    uint32_t text_len;
} DiagDrawCmd;

/* Theme palette derived cleanly from Shinkou Theme (Light / Dark / Sepia / Custom) */
typedef struct DiagTheme {
    int      is_dark;
    COLORREF bg;
    COLORREF border;
    COLORREF text;
    COLORREF text_muted;
    COLORREF node_fill;
    COLORREF node_stroke;
    COLORREF node_text;
    COLORREF node_alt_fill;
    COLORREF node_alt_stroke;
    COLORREF decision_fill;
    COLORREF decision_stroke;
    COLORREF cluster_fill;
    COLORREF cluster_stroke;
    COLORREF edge_col;
    COLORREF edge_label_bg;
    COLORREF note_fill;
    COLORREF note_stroke;
    COLORREF accent;
    COLORREF palette[8];  /* categorical colors for pie / gantt / mindmap / xy */
} DiagTheme;

/* Text measurement callback (optional HDC + FontCache) */
typedef struct DiagMeasurer {
    HDC        hdc;
    FontCache* fc;
} DiagMeasurer;

/* Compiled diagram scene containing unified Draw Command List + error info */
typedef struct DiagScene {
    DiagramType  type;
    int          width;        /* logical 96-DPI width */
    int          height;       /* logical 96-DPI height */
    int          has_error;
    int          unsupported;  /* 1 if valid mermaid header but unimplemented chart type */
    int          error_line;   /* 1-based line number */
    int          error_col;    /* 1-based column */
    WCHAR        error_msg[160];

    DiagDrawCmd* cmds;
    uint32_t     cmd_count;
    uint32_t     cmd_cap;

    DiagPoint*   pts;
    uint32_t     pt_count;
    uint32_t     pt_cap;

    XpWBuf       text_pool;    /* UTF-16 text storage for DCMD_TEXT */

    /* Cached hash key for fast invalidation */
    uint32_t     src_hash;
    uint32_t     src_len;
    uint32_t     theme_hash;
} DiagScene;

/* Helper: check if fenced code block language tag is a diagram language */
int         diagram_is_lang_tag(const WCHAR* lang, size_t len);

/* Detect specific DiagramType from language tag + source text */
DiagramType diagram_detect_type(const WCHAR* lang, size_t lang_len,
                                const WCHAR* src, size_t src_len);

/* Human-readable short badge name for a DiagramType */
const WCHAR* diagram_type_name(DiagramType t);

/* Build diagram theme palette from active Shinkou Theme */
void        diagram_theme_from_app(DiagTheme* out, const Theme* th);

/* Build/compile a DiagScene from UTF-16 diagram source (caller owns or uses cache) */
void        diagram_scene_init(DiagScene* sc);
void        diagram_scene_free(DiagScene* sc);
void        diagram_compile(DiagScene* sc, const WCHAR* lang, size_t lang_len,
                            const WCHAR* src, size_t src_len,
                            const DiagTheme* dth, const DiagMeasurer* meas);

/* LRU Cache API (keyed by source hash + length + theme hash; returns borrowed const pointer!) */
void        diagram_set_default_theme(const Theme* th);
const DiagScene* diagram_cache_get(const WCHAR* lang, size_t lang_len,
                                   const WCHAR* src, size_t src_len,
                                   const Theme* th, HDC hdc, FontCache* fc);
/* Theme-agnostic metrics probe for layout_build: reuses ANY cached theme for (lang, src),
 * or compiles once using active default theme (avoids double compile in Dark/Sepia mode!) */
const DiagScene* diagram_cache_get_metrics(const WCHAR* lang, size_t lang_len,
                                           const WCHAR* src, size_t src_len,
                                           HDC hdc, FontCache* fc);
void        diagram_cache_clear(void);

/* Render scene to HDC at (x, y) scaled to (dst_w, dst_h).
 * use_gdi_only: 0 = prefer anti-aliased GDI+ (with pure GDI fallback), 1 = pure GDI (ideal for Print/PDF). */
void        diagram_render_hdc(HDC hdc, const DiagScene* sc, const DiagTheme* dth,
                               FontCache* fc, int x, int y, int dst_w, int dst_h,
                               int use_gdi_only);

/* Fast 16-slot cached bitmap blit for smooth 400+ FPS scrolling over complex diagrams */
void        diagram_render_cached_hdc(HDC hdc, const DiagScene* sc, const DiagTheme* dth,
                                      FontCache* fc, int x, int y, int dst_w, int dst_h);
/* Extended cached blit: when fast_scale != 0 (interactive resize/zoom), scales an existing
 * cached bitmap for the same scene via fast StretchBlt instead of re-rasterizing GDI+ per pixel */
void        diagram_render_cached_hdc_ex(HDC hdc, const DiagScene* sc, const DiagTheme* dth,
                                         FontCache* fc, int x, int y, int dst_w, int dst_h,
                                         int fast_scale);
void        diagram_bmp_cache_clear(void);

/* Render scene into an offscreen 24/32-bit HBITMAP at given scale_pct (e.g. 100 or 200 for HiDPI export) */
HBITMAP     diagram_render_bitmap(HDC ref_dc, const DiagScene* sc, const DiagTheme* dth,
                                  FontCache* fc, int scale_pct, int* out_w, int* out_h);

/* Export scene from Draw Command List to standalone UTF-8 SVG 1.1 XML */
char*       diagram_export_svg(const DiagScene* sc, const DiagTheme* dth, size_t* out_len);

/* Draw Command List construction helpers (used by individual diagram type implementations) */
int         diag_cmd_line(DiagScene* sc, int x1, int y1, int x2, int y2,
                          COLORREF col, int stroke_w, DiagDashStyle dash);
int         diag_cmd_polyline(DiagScene* sc, const DiagPoint* pts, uint32_t count,
                              COLORREF stroke, int stroke_w, DiagDashStyle dash);
int         diag_cmd_bezier(DiagScene* sc, int x0, int y0, int cx1, int cy1,
                            int cx2, int cy2, int x3, int y3,
                            COLORREF stroke, int stroke_w, DiagDashStyle dash);
int         diag_cmd_rect(DiagScene* sc, int x, int y, int w, int h,
                          int has_fill, COLORREF fill,
                          int has_stroke, COLORREF stroke, int stroke_w, DiagDashStyle dash);
int         diag_cmd_round_rect(DiagScene* sc, int x, int y, int w, int h, int rx,
                                int has_fill, COLORREF fill,
                                int has_stroke, COLORREF stroke, int stroke_w, DiagDashStyle dash);
int         diag_cmd_ellipse(DiagScene* sc, int x, int y, int w, int h,
                             int has_fill, COLORREF fill,
                             int has_stroke, COLORREF stroke, int stroke_w, DiagDashStyle dash);
int         diag_cmd_polygon(DiagScene* sc, const DiagPoint* pts, uint32_t count,
                             int has_fill, COLORREF fill,
                             int has_stroke, COLORREF stroke, int stroke_w, DiagDashStyle dash);
int         diag_cmd_pie_slice(DiagScene* sc, int cx, int cy, int r,
                               int start_deg10, int sweep_deg10,
                               COLORREF fill, COLORREF stroke, int stroke_w);
int         diag_cmd_text(DiagScene* sc, int x, int y, int w, int h,
                          const WCHAR* text, size_t len, COLORREF col,
                          int font_px, int bold, int italic,
                          DiagAlignH ah, DiagAlignV av);
int         diag_cmd_clip_push(DiagScene* sc, int x, int y, int w, int h);
int         diag_cmd_clip_pop(DiagScene* sc);

/* Arrowhead / marker drawing helpers (emit clean vector primitives into scene) */
void        diag_emit_arrowhead(DiagScene* sc, int from_x, int from_y, int to_x, int to_y,
                                COLORREF col, int size, int filled);
void        diag_emit_diamond_head(DiagScene* sc, int from_x, int from_y, int to_x, int to_y,
                                   COLORREF fill, COLORREF stroke, int size);
void        diag_emit_circle_head(DiagScene* sc, int cx, int cy, int r, COLORREF fill, COLORREF stroke);
void        diag_emit_cross_head(DiagScene* sc, int cx, int cy, int r, COLORREF stroke);
void        diag_emit_crowsfoot(DiagScene* sc, int from_x, int from_y, int to_x, int to_y,
                                int card_kind, COLORREF col, COLORREF bg);

/* Text measurement & CJK-aware multiline wrapping helpers */
void        diag_measure_text(const DiagMeasurer* meas, const WCHAR* text, size_t len,
                              int font_px, int bold, int italic, int* out_w, int* out_h);

typedef struct DiagWrapLine {
    uint32_t off;
    uint32_t len;
    int      w;
} DiagWrapLine;

/* Wrap text into lines (respecting explicit \n and <br/>, CJK & word boundaries).
 * Returns line count (<= max_lines), outputs max line width and total height. */
int         diag_wrap_text(const DiagMeasurer* meas, const WCHAR* text, size_t len,
                           int font_px, int bold, int max_w,
                           DiagWrapLine* out_lines, int max_lines,
                           int* out_w, int* out_h);

/* Emit wrapped multiline text centered/aligned in box (x, y, w, h) */
void        diag_emit_wrapped_text(DiagScene* sc, const DiagMeasurer* meas,
                                   const WCHAR* text, size_t len,
                                   int x, int y, int w, int h,
                                   COLORREF col, int font_px, int bold, int italic,
                                   DiagAlignH ah, DiagAlignV av);

/* Parse CSS color (#rgb, #rrggbb, rgb(r,g,b), or common named colors) */
int         diag_parse_color(const WCHAR* s, size_t len, COLORREF* out);

/* Unescape <br>, <br/>, \n in UTF-16 labels into actual L'\n' */
void        diag_normalize_label(const WCHAR* src, size_t len, XpWBuf* out);

/* Set syntax error on scene */
void        diag_set_error(DiagScene* sc, int line, int col, const WCHAR* msg);

/* Individual diagram compilers (implemented in src/diagram/types/*.c) */
void        diagram_build_flowchart(DiagScene* sc, const WCHAR* src, size_t len,
                                    const DiagTheme* dth, const DiagMeasurer* meas);
void        diagram_build_sequence(DiagScene* sc, const WCHAR* src, size_t len,
                                   const DiagTheme* dth, const DiagMeasurer* meas);
void        diagram_build_class(DiagScene* sc, const WCHAR* src, size_t len,
                                const DiagTheme* dth, const DiagMeasurer* meas);
void        diagram_build_state(DiagScene* sc, const WCHAR* src, size_t len,
                                const DiagTheme* dth, const DiagMeasurer* meas);
void        diagram_build_er(DiagScene* sc, const WCHAR* src, size_t len,
                             const DiagTheme* dth, const DiagMeasurer* meas);
void        diagram_build_pie(DiagScene* sc, const WCHAR* src, size_t len,
                              const DiagTheme* dth, const DiagMeasurer* meas);
void        diagram_build_gantt(DiagScene* sc, const WCHAR* src, size_t len,
                                const DiagTheme* dth, const DiagMeasurer* meas);
void        diagram_build_timeline(DiagScene* sc, const WCHAR* src, size_t len,
                                   const DiagTheme* dth, const DiagMeasurer* meas);
void        diagram_build_mindmap(DiagScene* sc, const WCHAR* src, size_t len,
                                  const DiagTheme* dth, const DiagMeasurer* meas);
void        diagram_build_xy(DiagScene* sc, const WCHAR* src, size_t len,
                             const DiagTheme* dth, const DiagMeasurer* meas);

#ifdef __cplusplus
}
#endif

#endif /* SHINKOU_DIAGRAM_H */
