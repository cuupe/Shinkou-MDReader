#ifndef CONFIG_H
#define CONFIG_H

#include "xp_crt.h"

typedef struct AppConfig {
    /* Window placement & state */
    int      has_win_rect;
    int      win_x;
    int      win_y;
    int      win_w;
    int      win_h;
    int      win_maximized;

    /* View & editor preferences */
    int      theme_id;          /* 0=Light, 1=Dark, 2=Sepia */
    int      zoom_pct;          /* 60..250 */
    int      show_sidebar;      /* 0/1 */
    int      sidebar_w_96;      /* logical width at 96 DPI */
    int      wide_mode;         /* 0/1 */
    int      auto_reload;       /* 0/1 */
    int      edit_split_pct;    /* 20..80 */
    int      use_builtin_math;  /* 0/1 */
    int      smooth_scroll;     /* 0/1 */

    /* Language preference */
    int      has_lang;
    int      lang_id;           /* LangId 0..4 */
    WCHAR    custom_lang_path[MAX_PATH];

    /* Persistent reading background preferences */
    int      has_custom_bg;
    COLORREF custom_bg;
    int      has_custom_fg;
    COLORREF custom_fg;
    int      has_bg_img;
    WCHAR    bg_img_path[MAX_PATH];
    int      bg_img_fit;        /* 0..4 */
    int      bg_img_opacity;    /* 10..100 */
    int      bg_img_auto;       /* 0/1 */

    /* Annotation tool defaults & 16-swatch custom palette */
    COLORREF hl_color;
    COLORREF fg_color;
    COLORREF pen_color;
    int      pen_width;         /* 1..48 */
    int      auto_align;        /* 0/1 */
    int      has_custom_colors;
    COLORREF custom_colors[16];

    /* Last opened local Markdown file (empty when built-in demo) */
    WCHAR    last_file[MAX_PATH];
    int      last_scroll_y;
} AppConfig;

void config_init_defaults(AppConfig* cfg);

/* Direct file load/save (pure UTF-8 key=value, zero CRT) */
int  config_load_file(AppConfig* cfg, const WCHAR* path);
int  config_save_file(const AppConfig* cfg, const WCHAR* path);

/* Smart portable (<exe_dir>\ShinkouMDReader.ini) with %APPDATA% fallback */
int  config_load_default(HMODULE hmod, AppConfig* cfg);
int  config_save_default(HMODULE hmod, const AppConfig* cfg);

#endif /* CONFIG_H */
