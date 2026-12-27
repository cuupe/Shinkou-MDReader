#ifndef THEME_H
#define THEME_H

#include "xp_crt.h"
#include "syntax.h"
#include "md_doc.h"

typedef enum ThemeId {
    THEME_LIGHT = 0,
    THEME_DARK  = 1,
    THEME_SEPIA = 2,
    THEME_COUNT = 3
} ThemeId;

typedef struct Theme {
    const WCHAR* name;
    int          is_dark;

    COLORREF bg;
    COLORREF fg;
    COLORREF fg_muted;
    COLORREF heading;
    COLORREF hr;
    COLORREF link;
    COLORREF link_hover;

    COLORREF inline_code_bg;
    COLORREF inline_code_fg;
    COLORREF inline_code_border;

    COLORREF code_bg;
    COLORREF code_hdr_bg;
    COLORREF code_border;
    COLORREF code_gutter_fg;
    COLORREF code_btn_bg;
    COLORREF code_btn_hover;

    COLORREF quote_bar;
    COLORREF quote_bg;
    COLORREF quote_fg;

    COLORREF admon_bar[6];
    COLORREF admon_bg[6];
    COLORREF admon_title[6];

    COLORREF tbl_hdr_bg;
    COLORREF tbl_zebra_bg;
    COLORREF tbl_border;

    COLORREF mark_bg;
    COLORREF mark_fg;
    COLORREF kbd_bg;
    COLORREF kbd_border;
    COLORREF kbd_fg;
    COLORREF spoiler_bg;

    COLORREF sel_bg;
    COLORREF find_bg;
    COLORREF find_cur_bg;
    COLORREF find_cur_border;

    COLORREF fm_bg;
    COLORREF fm_border;
    COLORREF fm_key;

    COLORREF math_bg;
    COLORREF math_border;
    COLORREF math_fg;

    COLORREF task_box_border;
    COLORREF task_check_bg;
    COLORREF task_check_fg;

    COLORREF sidebar_bg;
    COLORREF sidebar_border;
    COLORREF sidebar_fg;
    COLORREF sidebar_fg_muted;
    COLORREF sidebar_active_bg;
    COLORREF sidebar_active_fg;
    COLORREF sidebar_hover_bg;

    COLORREF status_bg;
    COLORREF status_fg;
    COLORREF status_border;

    COLORREF syn_colors[12];
} Theme;

typedef struct CachedFont {
    uint32_t key;        /* packed (family, px_height, bold, italic, underline, strike) for O(1) lookup */
    int      family;     /* 0 = sans, 1 = mono, 2 = math */
    int      px_height;
    int      weight;
    uint8_t  italic;
    uint8_t  underline;
    uint8_t  strike;
    HFONT    hfont;
    int      tm_height;
    int      tm_ascent;
    int      tm_ave_char_w;
    uint8_t  has_widths;     /* 1 = ascii_w[96] populated via GetCharWidth32W */
    uint8_t  cjk_uniform;    /* 1 = CJK ideographs 0x4E00..0x9FFF share advance cjk_w */
    uint8_t  is_fixed_ascii; /* 1 = printable ASCII shares identical advance ascii_w[0] */
    uint16_t cjk_w;
    uint16_t ascii_w[96];    /* exact advance widths for U+0020..U+007E */
    uint8_t* sym_cache;      /* lazy 736-byte 2-bit cache for 0x0370..0x03FF & 0x2010..0x2AFF */
} CachedFont;

#define FONT_CACHE_MAX  96
#define FONT_HASH_SLOTS 256

typedef struct FontCache {
    WCHAR      sans_face[LF_FACESIZE];
    WCHAR      mono_face[LF_FACESIZE];
    WCHAR      math_face[LF_FACESIZE];
    WCHAR      sys_math_face[LF_FACESIZE];
    int        use_builtin_math;
    int        dpi;
    int        zoom_pct;
    CachedFont entries[FONT_CACHE_MAX];
    int        count;
    int16_t    hash_idx[FONT_HASH_SLOTS]; /* open-addressed index into entries[], -1 = empty */
} FontCache;

/* Embedded (RCDATA 101/102 XPMath) + external fonts\*.ttf/.otf private GDI loader (Win2000/XP+) */
int          fonts_init_embedded(HMODULE hmod);
int          fonts_reload_custom_dir(HMODULE hmod);
int          fonts_has_builtin_math(void);
void         fonts_shutdown(void);

const Theme* theme_get(ThemeId id);
void         theme_build_effective(Theme* out, ThemeId base_id,
                                   int has_custom_bg, COLORREF custom_bg,
                                   int has_custom_fg, COLORREF custom_fg);
void         font_cache_init(FontCache* fc, HDC hdc, int dpi, int zoom_pct);
void         font_cache_set_builtin_math(FontCache* fc, int use_builtin);
void         font_cache_reset(FontCache* fc, int dpi, int zoom_pct);
void         font_cache_free(FontCache* fc);

/* Scale logical px (at 96 DPI, 100% zoom) to device pixels */
int          font_scale_px(const FontCache* fc, int logical_px);

/* Get or create cached font matching parameters */
const CachedFont* font_cache_get(FontCache* fc, HDC hdc, int family, int logical_px,
                                 int bold, int italic, int underline, int strike);

/* Convenience helper for a DocRun style + optional heading level (0 for body) */
const CachedFont* font_cache_for_run(FontCache* fc, HDC hdc, uint32_t style, int heading_level, int is_ui);

/* O(1) cached check whether symbol char c is missing from CachedFont (needs XPMath fallback) */
int          cached_font_needs_math_fb(const CachedFont* cf, HDC hdc, WCHAR c);

/* Fast zero-GDI text advance width using cached ASCII/CJK table; returns -1 if GDI fallback needed */
int          cached_font_measure_fast(const CachedFont* cf, const WCHAR* s, int len);

#endif /* THEME_H */
