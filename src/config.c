#include "config.h"

static int parse_int_s(const char* s, size_t len, int* out) {
    size_t i = 0;
    int neg = 0;
    int val = 0;
    if (len == 0) return 0;
    if (s[0] == '-') { neg = 1; i = 1; }
    else if (s[0] == '+') { i = 1; }
    if (i >= len) return 0;
    for (; i < len; i++) {
        if (s[i] < '0' || s[i] > '9') return 0;
        val = val * 10 + (int)(s[i] - '0');
    }
    *out = neg ? -val : val;
    return 1;
}

static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int parse_hex_color(const char* s, size_t len, COLORREF* out) {
    int d[6], i;
    if (len == 7 && s[0] == '#') { s++; len = 6; }
    if (len != 6) return 0;
    for (i = 0; i < 6; i++) {
        d[i] = hex_nibble(s[i]);
        if (d[i] < 0) return 0;
    }
    *out = RGB((d[0] << 4) | d[1], (d[2] << 4) | d[3], (d[4] << 4) | d[5]);
    return 1;
}

static void append_kv_int(XpBuf* b, const char* key, int val) {
    char num[32];
    xp_buf_append_str(b, key);
    xp_buf_append_ch(b, '=');
    if (val < 0) {
        unsigned int u = (unsigned int)(-(val + 1)) + 1u;
        xp_buf_append_ch(b, '-');
        xp_uint_to_str(u, num, sizeof(num));
    } else {
        xp_uint_to_str((unsigned int)val, num, sizeof(num));
    }
    xp_buf_append_str(b, num);
    xp_buf_append_str(b, "\r\n");
}

static void append_hex_color(XpBuf* b, COLORREF col) {
    static const char HEX[] = "0123456789ABCDEF";
    char s[8];
    BYTE r = GetRValue(col), g = GetGValue(col), bl = GetBValue(col);
    s[0] = '#';
    s[1] = HEX[r >> 4];  s[2] = HEX[r & 15];
    s[3] = HEX[g >> 4];  s[4] = HEX[g & 15];
    s[5] = HEX[bl >> 4]; s[6] = HEX[bl & 15];
    s[7] = 0;
    xp_buf_append(b, s, 7);
}

static void append_kv_color(XpBuf* b, const char* key, COLORREF col) {
    xp_buf_append_str(b, key);
    xp_buf_append_ch(b, '=');
    append_hex_color(b, col);
    xp_buf_append_str(b, "\r\n");
}

static void append_kv_wstr(XpBuf* b, const char* key, const WCHAR* ws) {
    size_t ulen = 0;
    char* u8;
    xp_buf_append_str(b, key);
    xp_buf_append_ch(b, '=');
    if (ws && ws[0]) {
        u8 = xp_wide_to_utf8(ws, xp_wcslen(ws), &ulen);
        if (u8) {
            if (ulen > 0) xp_buf_append(b, u8, ulen);
            xp_free(u8);
        }
    }
    xp_buf_append_str(b, "\r\n");
}

static void parse_wstr_val(const char* val, size_t len, WCHAR* out, size_t cap) {
    WCHAR* w;
    size_t wl = 0;
    if (!out || cap == 0) return;
    out[0] = 0;
    if (len == 0) return;
    w = xp_utf8_to_wide(val, len, &wl);
    if (w) {
        xp_wcscpy_s(out, cap, w);
        xp_free(w);
    }
}

void config_init_defaults(AppConfig* cfg) {
    static const COLORREF DEF_PAL[16] = {
        RGB(255, 243, 163), RGB(198, 246, 213), RGB(190, 227, 248), RGB(254, 215, 226),
        RGB(233, 216, 253), RGB(199, 237, 204), RGB(251, 240, 217), RGB(236, 239, 241),
        RGB(224, 49, 49),   RGB(247, 103, 7),   RGB(250, 176, 5),   RGB(47, 158, 68),
        RGB(25, 113, 194),  RGB(156, 54, 181),  RGB(108, 117, 125), RGB(22, 32, 42)
    };
    memset(cfg, 0, sizeof(*cfg));
    cfg->win_w            = 1180;
    cfg->win_h            = 780;
    cfg->theme_id         = 0;
    cfg->zoom_pct         = 100;
    cfg->show_sidebar     = 1;
    cfg->sidebar_w_96     = 230;
    cfg->wide_mode        = 0;
    cfg->auto_reload      = 1;
    cfg->edit_split_pct   = 48;
    cfg->use_builtin_math = 1;
    cfg->smooth_scroll    = 1;
    cfg->bg_img_fit       = 0;
    cfg->bg_img_opacity   = 35;
    cfg->bg_img_auto      = 1;
    cfg->hl_color         = RGB(255, 243, 163);
    cfg->fg_color         = RGB(201, 42, 42);
    cfg->pen_color        = RGB(224, 49, 49);
    cfg->pen_width        = 3;
    cfg->auto_align       = 1;
    memcpy(cfg->custom_colors, DEF_PAL, sizeof(DEF_PAL));
}

static int key_eq(const char* k, size_t klen, const char* lit) {
    return (xp_strlen(lit) == klen && xp_strnicmp(k, lit, klen) == 0);
}

int config_load_file(AppConfig* cfg, const WCHAR* path) {
    size_t ulen = 0, pos = 0;
    char* utf8;
    int got_x = 0, got_y = 0, got_w = 0, got_h = 0;

    if (!cfg || !path || !path[0]) return 0;
    utf8 = xp_read_file_as_utf8(path, &ulen, NULL);
    if (!utf8) return 0;

    while (pos < ulen) {
        size_t ls = pos, le = pos, eq = 0;
        while (le < ulen && utf8[le] != '\n' && utf8[le] != '\r') le++;
        {
            size_t ks = ls;
            while (ks < le && (utf8[ks] == ' ' || utf8[ks] == '\t')) ks++;
            if (ks < le && utf8[ks] != '#' && utf8[ks] != ';' && utf8[ks] != '[') {
                eq = ks;
                while (eq < le && utf8[eq] != '=') eq++;
                if (eq > ks && eq < le) {
                    size_t ke = eq;
                    size_t vs = eq + 1, ve = le;
                    const char* k;
                    const char* v;
                    size_t kl, vl;
                    int iv = 0;
                    COLORREF cv = 0;

                    while (ke > ks && (utf8[ke - 1] == ' ' || utf8[ke - 1] == '\t')) ke--;
                    while (vs < ve && (utf8[vs] == ' ' || utf8[vs] == '\t')) vs++;
                    while (ve > vs && (utf8[ve - 1] == ' ' || utf8[ve - 1] == '\t')) ve--;

                    k = utf8 + ks; kl = ke - ks;
                    v = utf8 + vs; vl = ve - vs;

                    if (key_eq(k, kl, "win_x") && parse_int_s(v, vl, &iv)) { cfg->win_x = iv; got_x = 1; }
                    else if (key_eq(k, kl, "win_y") && parse_int_s(v, vl, &iv)) { cfg->win_y = iv; got_y = 1; }
                    else if (key_eq(k, kl, "win_w") && parse_int_s(v, vl, &iv)) { cfg->win_w = iv; got_w = 1; }
                    else if (key_eq(k, kl, "win_h") && parse_int_s(v, vl, &iv)) { cfg->win_h = iv; got_h = 1; }
                    else if (key_eq(k, kl, "win_maximized") && parse_int_s(v, vl, &iv)) { cfg->win_maximized = iv ? 1 : 0; }
                    else if (key_eq(k, kl, "theme") && parse_int_s(v, vl, &iv)) {
                        if (iv >= 0 && iv <= 2) cfg->theme_id = iv;
                    }
                    else if (key_eq(k, kl, "zoom_pct") && parse_int_s(v, vl, &iv)) {
                        if (iv >= 60 && iv <= 250) cfg->zoom_pct = iv;
                    }
                    else if (key_eq(k, kl, "show_sidebar") && parse_int_s(v, vl, &iv)) { cfg->show_sidebar = iv ? 1 : 0; }
                    else if (key_eq(k, kl, "sidebar_w") && parse_int_s(v, vl, &iv)) {
                        if (iv >= 140 && iv <= 700) cfg->sidebar_w_96 = iv;
                    }
                    else if (key_eq(k, kl, "wide_mode") && parse_int_s(v, vl, &iv)) { cfg->wide_mode = iv ? 1 : 0; }
                    else if (key_eq(k, kl, "auto_reload") && parse_int_s(v, vl, &iv)) { cfg->auto_reload = iv ? 1 : 0; }
                    else if (key_eq(k, kl, "edit_split_pct") && parse_int_s(v, vl, &iv)) {
                        if (iv >= 20 && iv <= 80) cfg->edit_split_pct = iv;
                    }
                    else if (key_eq(k, kl, "use_builtin_math") && parse_int_s(v, vl, &iv)) { cfg->use_builtin_math = iv ? 1 : 0; }
                    else if (key_eq(k, kl, "smooth_scroll") && parse_int_s(v, vl, &iv)) { cfg->smooth_scroll = iv ? 1 : 0; }
                    else if (key_eq(k, kl, "lang")) {
                        if (key_eq(v, vl, "zh-CN"))      { cfg->lang_id = 0; cfg->has_lang = 1; }
                        else if (key_eq(v, vl, "zh-TW")) { cfg->lang_id = 1; cfg->has_lang = 1; }
                        else if (key_eq(v, vl, "en-US")) { cfg->lang_id = 2; cfg->has_lang = 1; }
                        else if (key_eq(v, vl, "ja-JP")) { cfg->lang_id = 3; cfg->has_lang = 1; }
                        else if (key_eq(v, vl, "custom")){ cfg->lang_id = 4; cfg->has_lang = 1; }
                    }
                    else if (key_eq(k, kl, "custom_lang_path")) {
                        parse_wstr_val(v, vl, cfg->custom_lang_path, MAX_PATH);
                    }
                    else if (key_eq(k, kl, "has_custom_bg") && parse_int_s(v, vl, &iv)) { cfg->has_custom_bg = iv ? 1 : 0; }
                    else if (key_eq(k, kl, "custom_bg") && parse_hex_color(v, vl, &cv)) { cfg->custom_bg = cv; }
                    else if (key_eq(k, kl, "has_custom_fg") && parse_int_s(v, vl, &iv)) { cfg->has_custom_fg = iv ? 1 : 0; }
                    else if (key_eq(k, kl, "custom_fg") && parse_hex_color(v, vl, &cv)) { cfg->custom_fg = cv; }
                    else if (key_eq(k, kl, "has_bg_img") && parse_int_s(v, vl, &iv)) { cfg->has_bg_img = iv ? 1 : 0; }
                    else if (key_eq(k, kl, "bg_img_path")) {
                        parse_wstr_val(v, vl, cfg->bg_img_path, MAX_PATH);
                    }
                    else if (key_eq(k, kl, "bg_img_fit") && parse_int_s(v, vl, &iv)) {
                        if (iv >= 0 && iv <= 4) cfg->bg_img_fit = iv;
                    }
                    else if (key_eq(k, kl, "bg_img_opacity") && parse_int_s(v, vl, &iv)) {
                        if (iv >= 10 && iv <= 100) cfg->bg_img_opacity = iv;
                    }
                    else if (key_eq(k, kl, "bg_img_auto") && parse_int_s(v, vl, &iv)) { cfg->bg_img_auto = iv ? 1 : 0; }
                    else if (key_eq(k, kl, "hl_color") && parse_hex_color(v, vl, &cv)) { cfg->hl_color = cv; }
                    else if (key_eq(k, kl, "fg_color") && parse_hex_color(v, vl, &cv)) { cfg->fg_color = cv; }
                    else if (key_eq(k, kl, "pen_color") && parse_hex_color(v, vl, &cv)) { cfg->pen_color = cv; }
                    else if (key_eq(k, kl, "pen_width") && parse_int_s(v, vl, &iv)) {
                        if (iv >= 1 && iv <= 48) cfg->pen_width = iv;
                    }
                    else if (key_eq(k, kl, "auto_align") && parse_int_s(v, vl, &iv)) { cfg->auto_align = iv ? 1 : 0; }
                    else if (key_eq(k, kl, "custom_colors")) {
                        size_t p = 0;
                        int ci = 0;
                        while (p < vl && ci < 16) {
                            size_t s0 = p;
                            while (p < vl && v[p] != ',') p++;
                            if (parse_hex_color(v + s0, p - s0, &cv)) {
                                cfg->custom_colors[ci] = cv;
                                cfg->has_custom_colors = 1;
                            }
                            ci++;
                            if (p < vl && v[p] == ',') p++;
                        }
                    }
                    else if (key_eq(k, kl, "last_file")) {
                        parse_wstr_val(v, vl, cfg->last_file, MAX_PATH);
                    }
                    else if (key_eq(k, kl, "last_scroll_y") && parse_int_s(v, vl, &iv)) {
                        cfg->last_scroll_y = iv > 0 ? iv : 0;
                    }
                }
            }
        }
        pos = le;
        if (pos < ulen && utf8[pos] == '\r') pos++;
        if (pos < ulen && utf8[pos] == '\n') pos++;
    }

    if (got_x && got_y && got_w && got_h) cfg->has_win_rect = 1;
    xp_free(utf8);
    return 1;
}

int config_save_file(const AppConfig* cfg, const WCHAR* path) {
    static const char* const LANG_NAMES[5] = { "zh-CN", "zh-TW", "en-US", "ja-JP", "custom" };
    XpBuf b;
    int i, ok;

    if (!cfg || !path || !path[0]) return 0;
    xp_buf_init(&b);
    xp_buf_append_str(&b, "# Shinkou MDReader Persistent Configuration (UTF-8)\r\n");

    xp_buf_append_str(&b, "\r\n[Window]\r\n");
    if (cfg->has_win_rect) {
        append_kv_int(&b, "win_x", cfg->win_x);
        append_kv_int(&b, "win_y", cfg->win_y);
        append_kv_int(&b, "win_w", cfg->win_w);
        append_kv_int(&b, "win_h", cfg->win_h);
    }
    append_kv_int(&b, "win_maximized", cfg->win_maximized ? 1 : 0);

    xp_buf_append_str(&b, "\r\n[View]\r\n");
    append_kv_int(&b, "theme", cfg->theme_id);
    append_kv_int(&b, "zoom_pct", cfg->zoom_pct);
    append_kv_int(&b, "show_sidebar", cfg->show_sidebar ? 1 : 0);
    append_kv_int(&b, "sidebar_w", cfg->sidebar_w_96);
    append_kv_int(&b, "wide_mode", cfg->wide_mode ? 1 : 0);
    append_kv_int(&b, "auto_reload", cfg->auto_reload ? 1 : 0);
    append_kv_int(&b, "edit_split_pct", cfg->edit_split_pct);
    append_kv_int(&b, "use_builtin_math", cfg->use_builtin_math ? 1 : 0);
    append_kv_int(&b, "smooth_scroll", cfg->smooth_scroll ? 1 : 0);
    if (cfg->has_lang && cfg->lang_id >= 0 && cfg->lang_id <= 4) {
        xp_buf_append_str(&b, "lang=");
        xp_buf_append_str(&b, LANG_NAMES[cfg->lang_id]);
        xp_buf_append_str(&b, "\r\n");
    }
    if (cfg->custom_lang_path[0]) {
        append_kv_wstr(&b, "custom_lang_path", cfg->custom_lang_path);
    }

    xp_buf_append_str(&b, "\r\n[ReadingBackground]\r\n");
    append_kv_int(&b, "has_custom_bg", cfg->has_custom_bg ? 1 : 0);
    if (cfg->has_custom_bg) append_kv_color(&b, "custom_bg", cfg->custom_bg);
    append_kv_int(&b, "has_custom_fg", cfg->has_custom_fg ? 1 : 0);
    if (cfg->has_custom_fg) append_kv_color(&b, "custom_fg", cfg->custom_fg);
    append_kv_int(&b, "has_bg_img", cfg->has_bg_img ? 1 : 0);
    if (cfg->bg_img_path[0]) append_kv_wstr(&b, "bg_img_path", cfg->bg_img_path);
    append_kv_int(&b, "bg_img_fit", cfg->bg_img_fit);
    append_kv_int(&b, "bg_img_opacity", cfg->bg_img_opacity);
    append_kv_int(&b, "bg_img_auto", cfg->bg_img_auto ? 1 : 0);

    xp_buf_append_str(&b, "\r\n[Annotation]\r\n");
    append_kv_color(&b, "hl_color", cfg->hl_color);
    append_kv_color(&b, "fg_color", cfg->fg_color);
    append_kv_color(&b, "pen_color", cfg->pen_color);
    append_kv_int(&b, "pen_width", cfg->pen_width);
    append_kv_int(&b, "auto_align", cfg->auto_align ? 1 : 0);
    xp_buf_append_str(&b, "custom_colors=");
    for (i = 0; i < 16; i++) {
        if (i > 0) xp_buf_append_ch(&b, ',');
        append_hex_color(&b, cfg->custom_colors[i]);
    }
    xp_buf_append_str(&b, "\r\n");

    xp_buf_append_str(&b, "\r\n[Session]\r\n");
    append_kv_wstr(&b, "last_file", cfg->last_file);
    append_kv_int(&b, "last_scroll_y", cfg->last_scroll_y);

    ok = xp_write_file_atomic(path, b.data ? b.data : "", b.len);
    xp_buf_free(&b);
    return ok;
}

static void build_portable_path(HMODULE hmod, WCHAR* out, size_t cap) {
    WCHAR exe[MAX_PATH], dir[MAX_PATH];
    out[0] = 0;
    if (GetModuleFileNameW(hmod, exe, MAX_PATH) == 0) return;
    xp_path_dirname(exe, dir, MAX_PATH);
    xp_wcscpy_s(out, cap, dir);
    xp_wcscat_s(out, cap, L"ShinkouMDReader.ini");
}

static void build_appdata_paths(WCHAR* dir_out, size_t dcap, WCHAR* file_out, size_t fcap) {
    WCHAR base[MAX_PATH];
    DWORD n;
    dir_out[0] = 0;
    file_out[0] = 0;
    n = GetEnvironmentVariableW(L"APPDATA", base, MAX_PATH);
    if (n == 0 || n >= MAX_PATH - 48) return;
    xp_wcscpy_s(dir_out, dcap, base);
    xp_wcscat_s(dir_out, dcap, L"\\ShinkouMDReader");
    xp_wcscpy_s(file_out, fcap, dir_out);
    xp_wcscat_s(file_out, fcap, L"\\config.ini");
}

int config_load_default(HMODULE hmod, AppConfig* cfg) {
    WCHAR exe_ini[MAX_PATH];
    WCHAR app_dir[MAX_PATH], app_ini[MAX_PATH];

    config_init_defaults(cfg);
    build_portable_path(hmod, exe_ini, MAX_PATH);
    if (exe_ini[0] && GetFileAttributesW(exe_ini) != INVALID_FILE_ATTRIBUTES) {
        return config_load_file(cfg, exe_ini);
    }
    build_appdata_paths(app_dir, MAX_PATH, app_ini, MAX_PATH);
    if (app_ini[0] && GetFileAttributesW(app_ini) != INVALID_FILE_ATTRIBUTES) {
        return config_load_file(cfg, app_ini);
    }
    return 0;
}

int config_save_default(HMODULE hmod, const AppConfig* cfg) {
    WCHAR exe_ini[MAX_PATH];
    WCHAR app_dir[MAX_PATH], app_ini[MAX_PATH];

    /* 1. Try portable ShinkouMDReader.ini right next to executable */
    build_portable_path(hmod, exe_ini, MAX_PATH);
    if (exe_ini[0] && config_save_file(cfg, exe_ini)) {
        return 1;
    }

    /* 2. Fallback to %APPDATA%\ShinkouMDReader\config.ini (e.g. Program Files under UAC) */
    build_appdata_paths(app_dir, MAX_PATH, app_ini, MAX_PATH);
    if (app_dir[0] && app_ini[0]) {
        CreateDirectoryW(app_dir, NULL);
        return config_save_file(cfg, app_ini);
    }
    return 0;
}
