#include "theme.h"

#ifndef FR_PRIVATE
#define FR_PRIVATE 0x10
#endif

/* =========================================================================
 * Embedded TrueType Math Font (XPMath via AddFontMemResourceEx)
 * + External Custom Fonts Directory (fonts\*.ttf / *.otf via AddFontResourceExW)
 * 100% Windows 2000 / Windows XP SP0+ Native GDI32 APIs!
 * ========================================================================= */
#define MAX_MEM_FONTS    8
#define MAX_CUSTOM_FONTS 32

static HANDLE g_mem_fonts[MAX_MEM_FONTS];
static int    g_mem_font_count = 0;
static int    g_builtin_math_loaded = 0;

static WCHAR  g_custom_font_paths[MAX_CUSTOM_FONTS][MAX_PATH];
static int    g_custom_font_count = 0;

static int load_mem_font_res(HMODULE hmod, int res_id) {
    HRSRC hr;
    HGLOBAL hg;
    void* ptr;
    DWORD sz, installed = 0;
    HANDLE hf;
    if (g_mem_font_count >= MAX_MEM_FONTS) return 0;
    hr = FindResourceW(hmod, MAKEINTRESOURCEW(res_id), RT_RCDATA);
    if (!hr) return 0;
    sz = SizeofResource(hmod, hr);
    if (sz == 0) return 0;
    hg = LoadResource(hmod, hr);
    if (!hg) return 0;
    ptr = LockResource(hg);
    if (!ptr) return 0;
    hf = AddFontMemResourceEx(ptr, sz, NULL, &installed);
    if (hf && installed > 0) {
        g_mem_fonts[g_mem_font_count++] = hf;
        return 1;
    }
    return 0;
}

static int load_mem_font_file_fallback(const WCHAR* path) {
    HANDLE hf;
    DWORD sz, nread = 0, installed = 0;
    void* buf;
    HANDLE fm;
    if (g_mem_font_count >= MAX_MEM_FONTS) return 0;
    hf = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return 0;
    sz = GetFileSize(hf, NULL);
    if (sz == INVALID_FILE_SIZE || sz == 0 || sz > 16 * 1024 * 1024) { CloseHandle(hf); return 0; }
    buf = xp_malloc(sz);
    if (!buf) { CloseHandle(hf); return 0; }
    if (ReadFile(hf, buf, sz, &nread, NULL) && nread == sz) {
        fm = AddFontMemResourceEx(buf, sz, NULL, &installed);
        if (fm && installed > 0) {
            g_mem_fonts[g_mem_font_count++] = fm;
            xp_free(buf);
            CloseHandle(hf);
            return 1;
        }
    }
    xp_free(buf);
    CloseHandle(hf);
    return 0;
}

static void unload_custom_fonts(void) {
    int i;
    for (i = 0; i < g_custom_font_count; i++) {
        RemoveFontResourceExW(g_custom_font_paths[i], FR_PRIVATE, NULL);
    }
    g_custom_font_count = 0;
}

static void scan_custom_font_pattern(const WCHAR* dir, const WCHAR* ext) {
    WCHAR pat[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE hf;
    xp_wcscpy_s(pat, MAX_PATH, dir);
    xp_wcscat_s(pat, MAX_PATH, ext);
    hf = FindFirstFileW(pat, &fd);
    if (hf == INVALID_HANDLE_VALUE) return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && g_custom_font_count < MAX_CUSTOM_FONTS) {
            WCHAR full[MAX_PATH];
            xp_wcscpy_s(full, MAX_PATH, dir);
            xp_wcscat_s(full, MAX_PATH, fd.cFileName);
            if (AddFontResourceExW(full, FR_PRIVATE, NULL) > 0) {
                xp_wcscpy_s(g_custom_font_paths[g_custom_font_count++], MAX_PATH, full);
            }
        }
    } while (FindNextFileW(hf, &fd));
    FindClose(hf);
}

int fonts_reload_custom_dir(HMODULE hmod) {
    WCHAR exe[MAX_PATH], dir[MAX_PATH], fdir[MAX_PATH];
    unload_custom_fonts();
    if (GetModuleFileNameW(hmod, exe, MAX_PATH) == 0) return 0;
    xp_path_dirname(exe, dir, MAX_PATH);
    xp_wcscpy_s(fdir, MAX_PATH, dir);
    xp_wcscat_s(fdir, MAX_PATH, L"fonts\\");
    scan_custom_font_pattern(fdir, L"*.ttf");
    scan_custom_font_pattern(fdir, L"*.otf");
    return g_custom_font_count;
}

int fonts_init_embedded(HMODULE hmod) {
    int ok_reg = 0, ok_ita = 0;
    if (!g_builtin_math_loaded) {
        ok_reg = load_mem_font_res(hmod, 101);
        ok_ita = load_mem_font_res(hmod, 102);
        /* Fallback for test DLL builds that don't embed RCDATA: look in src\fonts or fonts\ */
        if (!ok_reg) {
            WCHAR exe[MAX_PATH], dir[MAX_PATH], p1[MAX_PATH], p2[MAX_PATH];
            if (GetModuleFileNameW(hmod, exe, MAX_PATH) > 0) {
                xp_path_dirname(exe, dir, MAX_PATH);
                xp_wcscpy_s(p1, MAX_PATH, dir); xp_wcscat_s(p1, MAX_PATH, L"..\\..\\src\\fonts\\XPMath-Regular.ttf");
                xp_wcscpy_s(p2, MAX_PATH, dir); xp_wcscat_s(p2, MAX_PATH, L"..\\..\\src\\fonts\\XPMath-Italic.ttf");
                ok_reg = load_mem_font_file_fallback(p1);
                ok_ita = load_mem_font_file_fallback(p2);
            }
        }
        g_builtin_math_loaded = (ok_reg ? 1 : 0);
    }
    fonts_reload_custom_dir(hmod);
    return g_builtin_math_loaded;
}

int fonts_has_builtin_math(void) {
    return g_builtin_math_loaded;
}

void fonts_shutdown(void) {
    int i;
    unload_custom_fonts();
    for (i = 0; i < g_mem_font_count; i++) {
        if (g_mem_fonts[i]) RemoveFontMemResourceEx(g_mem_fonts[i]);
    }
    g_mem_font_count = 0;
    g_builtin_math_loaded = 0;
}

static const Theme g_themes[THEME_COUNT] = {
    /* THEME_LIGHT: Crisp modern GitHub / Paper look */
    {
        L"Light", 0,
        RGB(255, 255, 255), /* bg */
        RGB(31, 35, 40),    /* fg */
        RGB(101, 109, 118), /* fg_muted */
        RGB(20, 24, 29),    /* heading */
        RGB(216, 222, 228), /* hr */
        RGB(9, 105, 218),   /* link */
        RGB(5, 80, 174),    /* link_hover */

        RGB(240, 243, 246), /* inline_code_bg */
        RGB(199, 37, 78),   /* inline_code_fg */
        RGB(216, 222, 228), /* inline_code_border */

        RGB(246, 248, 250), /* code_bg */
        RGB(238, 242, 246), /* code_hdr_bg */
        RGB(208, 215, 222), /* code_border */
        RGB(130, 140, 152), /* code_gutter_fg */
        RGB(228, 233, 239), /* code_btn_bg */
        RGB(210, 218, 228), /* code_btn_hover */

        RGB(208, 215, 222), /* quote_bar */
        RGB(248, 250, 252), /* quote_bg */
        RGB(87, 96, 106),   /* quote_fg */

        /* admon_bar: NONE, NOTE, TIP, IMPORTANT, WARNING, CAUTION */
        { RGB(208,215,222), RGB(9,105,218), RGB(26,127,55), RGB(130,80,223), RGB(154,103,0), RGB(207,34,46) },
        /* admon_bg */
        { RGB(248,250,252), RGB(239,246,255), RGB(238,251,242), RGB(246,240,255), RGB(255,248,229), RGB(255,239,240) },
        /* admon_title */
        { RGB(87,96,106),   RGB(9,105,218), RGB(26,127,55), RGB(130,80,223), RGB(154,103,0), RGB(207,34,46) },

        RGB(246, 248, 250), /* tbl_hdr_bg */
        RGB(250, 251, 252), /* tbl_zebra_bg */
        RGB(208, 215, 222), /* tbl_border */

        RGB(255, 243, 168), /* mark_bg */
        RGB(31, 35, 40),    /* mark_fg */
        RGB(246, 248, 250), /* kbd_bg */
        RGB(180, 188, 198), /* kbd_border */
        RGB(36, 41, 47),    /* kbd_fg */
        RGB(210, 216, 222), /* spoiler_bg */

        RGB(51, 144, 255),  /* sel_bg */
        RGB(255, 236, 153), /* find_bg */
        RGB(255, 169, 77),  /* find_cur_bg */
        RGB(217, 119, 6),   /* find_cur_border */

        RGB(246, 248, 250), /* fm_bg */
        RGB(208, 215, 222), /* fm_border */
        RGB(9, 105, 218),   /* fm_key */

        RGB(247, 249, 252), /* math_bg */
        RGB(216, 222, 228), /* math_border */
        RGB(30, 58, 138),   /* math_fg */

        RGB(140, 149, 159), /* task_box_border */
        RGB(9, 105, 218),   /* task_check_bg */
        RGB(255, 255, 255), /* task_check_fg */

        RGB(246, 248, 250), /* sidebar_bg */
        RGB(216, 222, 228), /* sidebar_border */
        RGB(36, 41, 47),    /* sidebar_fg */
        RGB(101, 109, 118), /* sidebar_fg_muted */
        RGB(221, 237, 255), /* sidebar_active_bg */
        RGB(9, 105, 218),   /* sidebar_active_fg */
        RGB(234, 238, 242), /* sidebar_hover_bg */

        RGB(243, 245, 247), /* status_bg */
        RGB(78, 86, 96),    /* status_fg */
        RGB(216, 222, 228), /* status_border */

        /* Syntax colors (Light) */
        {
            RGB(36, 41, 47),    /* SYN_NORMAL */
            RGB(207, 34, 46),   /* SYN_KEYWORD */
            RGB(149, 56, 0),    /* SYN_TYPE */
            RGB(10, 48, 105),   /* SYN_STRING */
            RGB(5, 80, 174),    /* SYN_NUMBER */
            RGB(110, 119, 129), /* SYN_COMMENT */
            RGB(130, 80, 223),  /* SYN_PREPROC */
            RGB(130, 80, 223),  /* SYN_FUNC */
            RGB(5, 80, 174),    /* SYN_OPERATOR */
            RGB(17, 99, 41),    /* SYN_DIFF_ADD */
            RGB(164, 14, 38),   /* SYN_DIFF_DEL */
            RGB(9, 105, 218)    /* SYN_DIFF_HUNK */
        }
    },

    /* THEME_DARK: GitHub Dark Dimmed / Modern Dark */
    {
        L"Dark", 1,
        RGB(13, 17, 23),    /* bg */
        RGB(230, 237, 243), /* fg */
        RGB(139, 148, 158), /* fg_muted */
        RGB(240, 246, 252), /* heading */
        RGB(48, 54, 61),    /* hr */
        RGB(88, 166, 255),  /* link */
        RGB(121, 192, 255), /* link_hover */

        RGB(33, 38, 45),    /* inline_code_bg */
        RGB(255, 161, 152), /* inline_code_fg */
        RGB(48, 54, 61),    /* inline_code_border */

        RGB(22, 27, 34),    /* code_bg */
        RGB(30, 36, 45),    /* code_hdr_bg */
        RGB(48, 54, 61),    /* code_border */
        RGB(110, 118, 129), /* code_gutter_fg */
        RGB(42, 50, 61),    /* code_btn_bg */
        RGB(56, 66, 80),    /* code_btn_hover */

        RGB(56, 66, 78),    /* quote_bar */
        RGB(22, 27, 34),    /* quote_bg */
        RGB(158, 167, 179), /* quote_fg */

        /* admon_bar */
        { RGB(56,66,78),  RGB(56,139,253), RGB(63,185,80),  RGB(163,113,247), RGB(210,153,34), RGB(248,81,73) },
        /* admon_bg */
        { RGB(22,27,34),  RGB(17,28,45),   RGB(16,34,24),   RGB(30,22,46),    RGB(38,30,14),   RGB(44,18,22) },
        /* admon_title */
        { RGB(158,167,179), RGB(88,166,255), RGB(86,211,100), RGB(188,140,255), RGB(227,179,65), RGB(255,123,114) },

        RGB(22, 27, 34),    /* tbl_hdr_bg */
        RGB(18, 22, 28),    /* tbl_zebra_bg */
        RGB(48, 54, 61),    /* tbl_border */

        RGB(115, 92, 15),   /* mark_bg */
        RGB(255, 248, 210), /* mark_fg */
        RGB(33, 38, 45),    /* kbd_bg */
        RGB(72, 79, 88),    /* kbd_border */
        RGB(230, 237, 243), /* kbd_fg */
        RGB(48, 54, 61),    /* spoiler_bg */

        RGB(56, 139, 253),  /* sel_bg */
        RGB(110, 88, 20),   /* find_bg */
        RGB(196, 118, 20),  /* find_cur_bg */
        RGB(255, 196, 80),  /* find_cur_border */

        RGB(22, 27, 34),    /* fm_bg */
        RGB(48, 54, 61),    /* fm_border */
        RGB(121, 192, 255), /* fm_key */

        RGB(22, 27, 34),    /* math_bg */
        RGB(48, 54, 61),    /* math_border */
        RGB(165, 214, 255), /* math_fg */

        RGB(110, 118, 129), /* task_box_border */
        RGB(31, 111, 235),  /* task_check_bg */
        RGB(255, 255, 255), /* task_check_fg */

        RGB(20, 24, 31),    /* sidebar_bg */
        RGB(48, 54, 61),    /* sidebar_border */
        RGB(201, 209, 217), /* sidebar_fg */
        RGB(139, 148, 158), /* sidebar_fg_muted */
        RGB(28, 46, 74),    /* sidebar_active_bg */
        RGB(88, 166, 255),  /* sidebar_active_fg */
        RGB(30, 36, 45),    /* sidebar_hover_bg */

        RGB(22, 27, 34),    /* status_bg */
        RGB(139, 148, 158), /* status_fg */
        RGB(48, 54, 61),    /* status_border */

        /* Syntax colors (Dark) */
        {
            RGB(230, 237, 243), /* SYN_NORMAL */
            RGB(255, 123, 114), /* SYN_KEYWORD */
            RGB(255, 166, 87),  /* SYN_TYPE */
            RGB(165, 214, 255), /* SYN_STRING */
            RGB(121, 192, 255), /* SYN_NUMBER */
            RGB(139, 148, 158), /* SYN_COMMENT */
            RGB(210, 168, 255), /* SYN_PREPROC */
            RGB(210, 168, 255), /* SYN_FUNC */
            RGB(121, 192, 255), /* SYN_OPERATOR */
            RGB(86, 211, 100),  /* SYN_DIFF_ADD */
            RGB(255, 123, 114), /* SYN_DIFF_DEL */
            RGB(121, 192, 255)  /* SYN_DIFF_HUNK */
        }
    },

    /* THEME_SEPIA: Warm Eye-Care Parchment */
    {
        L"Sepia", 0,
        RGB(248, 244, 232), /* bg */
        RGB(59, 50, 40),    /* fg */
        RGB(126, 112, 96),  /* fg_muted */
        RGB(42, 33, 24),    /* heading */
        RGB(218, 207, 186), /* hr */
        RGB(140, 83, 25),   /* link */
        RGB(108, 58, 10),   /* link_hover */

        RGB(238, 231, 213), /* inline_code_bg */
        RGB(154, 52, 18),   /* inline_code_fg */
        RGB(214, 202, 178), /* inline_code_border */

        RGB(241, 235, 218), /* code_bg */
        RGB(232, 224, 204), /* code_hdr_bg */
        RGB(210, 198, 176), /* code_border */
        RGB(148, 134, 114), /* code_gutter_fg */
        RGB(222, 212, 190), /* code_btn_bg */
        RGB(206, 194, 168), /* code_btn_hover */

        RGB(196, 180, 152), /* quote_bar */
        RGB(243, 238, 224), /* quote_bg */
        RGB(98, 86, 72),    /* quote_fg */

        { RGB(196,180,152), RGB(44,107,160), RGB(45,122,68), RGB(118,74,174), RGB(166,106,12), RGB(180,42,48) },
        { RGB(243,238,224), RGB(235,241,244), RGB(236,244,232), RGB(242,236,244), RGB(248,240,218), RGB(248,232,228) },
        { RGB(98,86,72),    RGB(44,107,160), RGB(45,122,68), RGB(118,74,174), RGB(166,106,12), RGB(180,42,48) },

        RGB(238, 231, 213), /* tbl_hdr_bg */
        RGB(244, 239, 226), /* tbl_zebra_bg */
        RGB(210, 198, 176), /* tbl_border */

        RGB(245, 224, 138), /* mark_bg */
        RGB(59, 50, 40),    /* mark_fg */
        RGB(238, 231, 213), /* kbd_bg */
        RGB(186, 173, 150), /* kbd_border */
        RGB(59, 50, 40),    /* kbd_fg */
        RGB(212, 200, 178), /* spoiler_bg */

        RGB(180, 128, 64),  /* sel_bg */
        RGB(247, 224, 140), /* find_bg */
        RGB(232, 148, 56),  /* find_cur_bg */
        RGB(172, 92, 16),   /* find_cur_border */

        RGB(241, 235, 218), /* fm_bg */
        RGB(210, 198, 176), /* fm_border */
        RGB(140, 83, 25),   /* fm_key */

        RGB(242, 236, 220), /* math_bg */
        RGB(212, 200, 178), /* math_border */
        RGB(88, 52, 20),    /* math_fg */

        RGB(146, 132, 112), /* task_box_border */
        RGB(140, 83, 25),   /* task_check_bg */
        RGB(255, 250, 240), /* task_check_fg */

        RGB(241, 235, 218), /* sidebar_bg */
        RGB(214, 202, 178), /* sidebar_border */
        RGB(68, 58, 46),    /* sidebar_fg */
        RGB(126, 112, 96),  /* sidebar_fg_muted */
        RGB(228, 216, 192), /* sidebar_active_bg */
        RGB(140, 83, 25),   /* sidebar_active_fg */
        RGB(234, 226, 206), /* sidebar_hover_bg */

        RGB(237, 230, 212), /* status_bg */
        RGB(98, 86, 72),    /* status_fg */
        RGB(214, 202, 178), /* status_border */

        /* Syntax colors (Sepia) */
        {
            RGB(59, 50, 40),    /* SYN_NORMAL */
            RGB(168, 42, 42),   /* SYN_KEYWORD */
            RGB(140, 83, 25),   /* SYN_TYPE */
            RGB(46, 112, 68),   /* SYN_STRING */
            RGB(38, 96, 146),   /* SYN_NUMBER */
            RGB(144, 132, 114), /* SYN_COMMENT */
            RGB(118, 72, 152),  /* SYN_PREPROC */
            RGB(118, 72, 152),  /* SYN_FUNC */
            RGB(124, 74, 28),   /* SYN_OPERATOR */
            RGB(34, 114, 56),   /* SYN_DIFF_ADD */
            RGB(168, 42, 42),   /* SYN_DIFF_DEL */
            RGB(38, 96, 146)    /* SYN_DIFF_HUNK */
        }
    }
};

const Theme* theme_get(ThemeId id) {
    if (id < 0 || id >= THEME_COUNT) return &g_themes[0];
    return &g_themes[id];
}

static COLORREF blend_rgb(COLORREF a, COLORREF b, int weight_b_pct) {
    int wa = 100 - weight_b_pct;
    int r = (GetRValue(a) * wa + GetRValue(b) * weight_b_pct) / 100;
    int g = (GetGValue(a) * wa + GetGValue(b) * weight_b_pct) / 100;
    int bl = (GetBValue(a) * wa + GetBValue(b) * weight_b_pct) / 100;
    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (bl < 0) bl = 0; else if (bl > 255) bl = 255;
    return RGB(r, g, bl);
}

void theme_build_effective(Theme* out, ThemeId base_id,
                           int has_custom_bg, COLORREF custom_bg,
                           int has_custom_fg, COLORREF custom_fg) {
    const Theme* base = theme_get(base_id);
    if (has_custom_bg) {
        int lum = (GetRValue(custom_bg) * 299 + GetGValue(custom_bg) * 587 + GetBValue(custom_bg) * 114) / 1000;
        int want_dark = (lum < 128) ? 1 : 0;
        if (want_dark != base->is_dark) {
            base = theme_get(want_dark ? THEME_DARK : THEME_LIGHT);
        }
    }
    *out = *base;
    if (has_custom_bg) {
        COLORREF shade = out->is_dark ? RGB(255, 255, 255) : RGB(0, 0, 0);
        out->bg             = custom_bg;
        out->code_bg        = blend_rgb(custom_bg, shade, out->is_dark ? 7 : 5);
        out->code_hdr_bg    = blend_rgb(custom_bg, shade, out->is_dark ? 11 : 9);
        out->inline_code_bg = blend_rgb(custom_bg, shade, out->is_dark ? 12 : 8);
        out->quote_bg       = blend_rgb(custom_bg, shade, out->is_dark ? 6 : 4);
        out->math_bg        = blend_rgb(custom_bg, shade, out->is_dark ? 6 : 4);
        out->fm_bg          = blend_rgb(custom_bg, shade, out->is_dark ? 7 : 5);
        out->tbl_hdr_bg     = blend_rgb(custom_bg, shade, out->is_dark ? 10 : 7);
        out->tbl_zebra_bg   = blend_rgb(custom_bg, shade, out->is_dark ? 5 : 3);
        out->code_border    = blend_rgb(custom_bg, shade, out->is_dark ? 20 : 18);
        out->math_border    = blend_rgb(custom_bg, shade, out->is_dark ? 20 : 18);
        out->fm_border      = blend_rgb(custom_bg, shade, out->is_dark ? 20 : 18);
        out->tbl_border     = blend_rgb(custom_bg, shade, out->is_dark ? 22 : 20);
        out->hr             = blend_rgb(custom_bg, shade, out->is_dark ? 20 : 16);
    }
    if (has_custom_fg) {
        out->fg       = custom_fg;
        out->heading  = custom_fg;
        out->fg_muted = blend_rgb(custom_fg, out->bg, 34);
        out->quote_fg = blend_rgb(custom_fg, out->bg, 22);
    }
}

/* Font existence probe via EnumFontFamiliesExW (XP SP0+ compatible!) */
static int CALLBACK enum_font_cb(const LOGFONTW* lf, const TEXTMETRICW* tm, DWORD type, LPARAM lp) {
    (void)lf; (void)tm; (void)type;
    *(int*)lp = 1;
    return 0; /* stop after first match */
}

static int font_exists(HDC hdc, const WCHAR* face) {
    LOGFONTW lf;
    int found = 0;
    memset(&lf, 0, sizeof(lf));
    lf.lfCharSet = DEFAULT_CHARSET;
    xp_wcscpy_s(lf.lfFaceName, LF_FACESIZE, face);
    EnumFontFamiliesExW(hdc, &lf, enum_font_cb, (LPARAM)&found, 0);
    return found;
}

static void pick_best_font(HDC hdc, const WCHAR* const* candidates, WCHAR* out) {
    int i;
    for (i = 0; candidates[i] != NULL; i++) {
        if (font_exists(hdc, candidates[i])) {
            xp_wcscpy_s(out, LF_FACESIZE, candidates[i]);
            return;
        }
    }
    xp_wcscpy_s(out, LF_FACESIZE, candidates[0]);
}

void font_cache_init(FontCache* fc, HDC hdc, int dpi, int zoom_pct) {
    static const WCHAR* const SANS_CANDS[] = {
        L"Microsoft YaHei UI",
        L"Microsoft YaHei",
        L"Segoe UI",
        L"Tahoma",
        L"SimSun",
        L"Arial",
        NULL
    };
    static const WCHAR* const MONO_CANDS[] = {
        L"Cascadia Mono",
        L"Consolas",
        L"Lucida Console",
        L"Courier New",
        NULL
    };
    static const WCHAR* const MATH_CANDS[] = {
        L"Cambria",
        L"Times New Roman",
        L"Georgia",
        L"Microsoft YaHei",
        NULL
    };
    memset(fc, 0, sizeof(*fc));
    {
        int i;
        for (i = 0; i < FONT_HASH_SLOTS; i++) fc->hash_idx[i] = -1;
    }
    fc->dpi = (dpi >= 72) ? dpi : 96;
    fc->zoom_pct = (zoom_pct >= 50 && zoom_pct <= 300) ? zoom_pct : 100;
    pick_best_font(hdc, SANS_CANDS, fc->sans_face);
    pick_best_font(hdc, MONO_CANDS, fc->mono_face);
    pick_best_font(hdc, MATH_CANDS, fc->sys_math_face);
    fc->use_builtin_math = g_builtin_math_loaded ? 1 : 0;
    if (fc->use_builtin_math) {
        xp_wcscpy_s(fc->math_face, LF_FACESIZE, L"XPMath");
    } else {
        xp_wcscpy_s(fc->math_face, LF_FACESIZE, fc->sys_math_face);
    }
}

void font_cache_set_builtin_math(FontCache* fc, int use_builtin) {
    int want = (use_builtin && g_builtin_math_loaded) ? 1 : 0;
    if (fc->use_builtin_math == want) return;
    fc->use_builtin_math = want;
    xp_wcscpy_s(fc->math_face, LF_FACESIZE, want ? L"XPMath" : fc->sys_math_face);
    font_cache_free(fc);
}

void font_cache_free(FontCache* fc) {
    int i;
    for (i = 0; i < fc->count; i++) {
        if (fc->entries[i].hfont) {
            DeleteObject(fc->entries[i].hfont);
            fc->entries[i].hfont = NULL;
        }
        if (fc->entries[i].sym_cache) {
            xp_free(fc->entries[i].sym_cache);
            fc->entries[i].sym_cache = NULL;
        }
    }
    fc->count = 0;
    for (i = 0; i < FONT_HASH_SLOTS; i++) fc->hash_idx[i] = -1;
}

void font_cache_reset(FontCache* fc, int dpi, int zoom_pct) {
    font_cache_free(fc);
    fc->dpi = (dpi >= 72) ? dpi : 96;
    fc->zoom_pct = (zoom_pct >= 50 && zoom_pct <= 300) ? zoom_pct : 100;
}

int font_scale_px(const FontCache* fc, int logical_px) {
    int v = MulDiv(logical_px, fc->dpi * fc->zoom_pct, 9600);
    return (v < 1 && logical_px > 0) ? 1 : v;
}

static uint32_t pack_font_key(int family, int px, int bold, int italic, int underline, int strike) {
    return ((uint32_t)(family & 3)) |
           (((uint32_t)(px & 0x3FF)) << 2) |
           ((bold ? 1u : 0u) << 12) |
           ((italic ? 1u : 0u) << 13) |
           ((underline ? 1u : 0u) << 14) |
           ((strike ? 1u : 0u) << 15);
}

const CachedFont* font_cache_get(FontCache* fc, HDC hdc, int family, int logical_px,
                                 int bold, int italic, int underline, int strike) {
    int px = font_scale_px(fc, logical_px);
    int weight = bold ? FW_BOLD : FW_NORMAL;
    uint32_t key, slot;
    LOGFONTW lf;
    HFONT hf;
    HGDIOBJ old;
    TEXTMETRICW tm;
    int widths[96];
    int has_w = 0, cjk_uni = 0, fixed_ascii = 0;
    uint16_t cjk_w = 0;

    if (px < 8) px = 8;
    key = pack_font_key(family, px, bold, italic, underline, strike);
    slot = ((key * 2654435761u) >> 24) & (FONT_HASH_SLOTS - 1);
    while (fc->hash_idx[slot] >= 0) {
        CachedFont* e = &fc->entries[fc->hash_idx[slot]];
        if (e->key == key) return e;
        slot = (slot + 1u) & (FONT_HASH_SLOTS - 1);
    }

    if (fc->count >= FONT_CACHE_MAX) {
        /* Evict cleanly (should never hit in normal docs) */
        font_cache_free(fc);
        slot = ((key * 2654435761u) >> 24) & (FONT_HASH_SLOTS - 1);
    }

    memset(&lf, 0, sizeof(lf));
    lf.lfHeight         = -px;
    lf.lfWeight         = weight;
    lf.lfItalic         = (BYTE)(italic ? TRUE : FALSE);
    lf.lfUnderline      = (BYTE)(underline ? TRUE : FALSE);
    lf.lfStrikeOut      = (BYTE)(strike ? TRUE : FALSE);
    lf.lfCharSet        = DEFAULT_CHARSET;
    lf.lfOutPrecision   = OUT_DEFAULT_PRECIS;
    lf.lfClipPrecision  = CLIP_DEFAULT_PRECIS;
    lf.lfQuality        = CLEARTYPE_QUALITY;
    lf.lfPitchAndFamily = (BYTE)((family == 1) ? (FIXED_PITCH | FF_MODERN)
                               : ((family == 2) ? (VARIABLE_PITCH | FF_ROMAN)
                                                : (VARIABLE_PITCH | FF_SWISS)));
    xp_wcscpy_s(lf.lfFaceName, LF_FACESIZE,
                (family == 1) ? fc->mono_face : ((family == 2) ? fc->math_face : fc->sans_face));

    hf = CreateFontIndirectW(&lf);
    if (!hf) hf = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

    old = SelectObject(hdc, hf);
    memset(&tm, 0, sizeof(tm));
    GetTextMetricsW(hdc, &tm);
    /* Populate exact ClearType-hinted ASCII width table + uniform CJK probe ONCE per font */
    if (!italic) {
        int k;
        int w0 = 0;
        int all_same = 1;
        has_w = 1;
        for (k = 0; k < 95; k++) {
            WCHAR ch = (WCHAR)(0x20 + k);
            SIZE csz = { 0, 0 };
            if (!GetTextExtentPoint32W(hdc, &ch, 1, &csz) || csz.cx <= 0 || csz.cx > 4096) {
                has_w = 0;
                break;
            }
            widths[k] = csz.cx;
            if (k == 0) w0 = csz.cx;
            else if (csz.cx != w0) all_same = 0;
        }
        if (has_w) {
            fixed_ascii = all_same;
            /* Probe 4 diverse CJK ideographs; if uniform, enable O(1) zero-GDI CJK measurement */
            {
                static const WCHAR PROBE[4] = { 0x4E2D, 0x6587, 0x7F16, 0x8BD1 };
                int cw[4] = { 0, 0, 0, 0 };
                int ok = 1;
                for (k = 0; k < 4; k++) {
                    SIZE csz = { 0, 0 };
                    if (!GetTextExtentPoint32W(hdc, &PROBE[k], 1, &csz) || csz.cx <= 0 || csz.cx > 4096) {
                        ok = 0; break;
                    }
                    cw[k] = csz.cx;
                }
                if (ok && cw[0] == cw[1] && cw[0] == cw[2] && cw[0] == cw[3]) {
                    cjk_w = (uint16_t)cw[0];
                    cjk_uni = 1;
                }
            }
        }
    }
    SelectObject(hdc, old);

    {
        int idx = fc->count++;
        CachedFont* e = &fc->entries[idx];
        int k;
        memset(e, 0, sizeof(*e));
        e->key            = key;
        e->family         = family;
        e->px_height      = px;
        e->weight         = weight;
        e->italic         = (uint8_t)(italic ? 1 : 0);
        e->underline      = (uint8_t)(underline ? 1 : 0);
        e->strike         = (uint8_t)(strike ? 1 : 0);
        e->hfont          = hf;
        e->tm_height      = tm.tmHeight > 0 ? tm.tmHeight : px;
        e->tm_ascent      = tm.tmAscent > 0 ? tm.tmAscent : (px * 4 / 5);
        e->tm_ave_char_w  = tm.tmAveCharWidth > 0 ? tm.tmAveCharWidth : (px / 2);
        e->has_widths     = (uint8_t)has_w;
        e->cjk_uniform    = (uint8_t)cjk_uni;
        e->is_fixed_ascii = (uint8_t)fixed_ascii;
        e->cjk_w          = cjk_w;
        if (has_w) {
            for (k = 0; k < 95; k++) e->ascii_w[k] = (uint16_t)widths[k];
            e->ascii_w[95] = 0;
        }
        e->sym_cache = NULL;
        fc->hash_idx[slot] = (int16_t)idx;
        return e;
    }
}

int cached_font_measure_fast(const CachedFont* cf, const WCHAR* s, int len) {
    int i, total = 0;
    if (!cf || !cf->has_widths) return -1;
    if (len <= 0) return 0;
    if (cf->is_fixed_ascii) {
        int fw = (int)cf->ascii_w[0];
        for (i = 0; i < len; i++) {
            WCHAR c = s[i];
            if (c >= 0x20 && c <= 0x7E) {
                total += fw;
            } else if (cf->cjk_uniform && c >= 0x4E00 && c <= 0x9FFF) {
                total += (int)cf->cjk_w;
            } else {
                return -1;
            }
        }
        return total;
    }
    for (i = 0; i < len; i++) {
        WCHAR c = s[i];
        if (c >= 0x20 && c <= 0x7E) {
            total += (int)cf->ascii_w[c - 0x20];
        } else if (cf->cjk_uniform && c >= 0x4E00 && c <= 0x9FFF) {
            total += (int)cf->cjk_w;
        } else {
            return -1;
        }
    }
    return total;
}

int cached_font_needs_math_fb(const CachedFont* cf, HDC hdc, WCHAR c) {
    int idx;
    CachedFont* mcf = (CachedFont*)cf;
    uint8_t state;
    if (!mcf) return 0;
    if (c >= 0x0370 && c <= 0x03FF) {
        idx = (int)(c - 0x0370);
    } else if (c >= 0x2010 && c <= 0x2AFF) {
        idx = 144 + (int)(c - 0x2010);
    } else {
        return 0;
    }
    if (!mcf->sym_cache) {
        /* 2944 entries * 2 bits = 736 bytes */
        mcf->sym_cache = (uint8_t*)xp_calloc(736, 1);
        if (!mcf->sym_cache) {
            WORD gi = 0xFFFF;
            return (GetGlyphIndicesW(hdc, &c, 1, &gi, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR || gi == 0xFFFF) ? 1 : 0;
        }
    }
    state = (uint8_t)((mcf->sym_cache[idx >> 2] >> ((idx & 3) * 2)) & 3u);
    if (state == 0) {
        WORD gi = 0xFFFF;
        int miss = (GetGlyphIndicesW(hdc, &c, 1, &gi, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR || gi == 0xFFFF) ? 1 : 0;
        state = miss ? 2u : 1u;
        mcf->sym_cache[idx >> 2] |= (uint8_t)(state << ((idx & 3) * 2));
    }
    return (state == 2u) ? 1 : 0;
}

const CachedFont* font_cache_for_run(FontCache* fc, HDC hdc, uint32_t style, int heading_level, int is_ui) {
    static const int H_SIZES[7] = { 16, 30, 24, 20, 17, 15, 14 };
    int base_px = is_ui ? 13 : H_SIZES[(heading_level >= 1 && heading_level <= 6) ? heading_level : 0];
    int family  = (style & (RUN_CODE | RUN_KBD)) ? 1 : 0;
    int bold    = (heading_level > 0 || (style & RUN_BOLD)) ? 1 : 0;
    int italic  = (style & (RUN_ITALIC | RUN_MATH)) ? 1 : 0;
    int under   = (style & RUN_UNDERLINE) ? 1 : 0;
    int strike  = (style & RUN_STRIKE) ? 1 : 0;

    if (style & (RUN_CODE | RUN_KBD)) {
        base_px = (base_px * 88) / 100;
        if (base_px < 12) base_px = 12;
    }
    if (style & (RUN_SUP | RUN_SUB)) {
        base_px = (base_px * 74) / 100;
        if (base_px < 10) base_px = 10;
    }
    return font_cache_get(fc, hdc, family, base_px, bold, italic, under, strike);
}
