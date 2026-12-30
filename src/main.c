#include "xp_crt.h"
#include "md_doc.h"
#include "theme.h"
#include "layout.h"
#include "math_render.h"
#include "render.h"
#include "i18n.h"
#include "config.h"
#include "demo_md.h"
#include "diagram/diagram.h"
#include "viewer.h"
#include "print.h"

#include <commdlg.h>
#include <shellapi.h>

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif
#ifndef WM_UAHDRAWMENU
#define WM_UAHDRAWMENU 0x0091
#endif
#ifndef WM_UAHDRAWMENUITEM
#define WM_UAHDRAWMENUITEM 0x0092
#endif
#ifndef ODS_HOTLIGHT
#define ODS_HOTLIGHT 0x0040
#endif
#ifndef ODS_NOACCEL
#define ODS_NOACCEL 0x0100
#endif
#ifndef DT_HIDEPREFIX
#define DT_HIDEPREFIX 0x00100000
#endif

typedef struct XpUahMenu {
    HMENU hmenu;
    HDC   hdc;
    DWORD dwFlags;
} XpUahMenu;

typedef struct MenuEntry {
    WCHAR    text[96];
    uint8_t  is_top;
    uint8_t  is_sep;
    uint8_t  is_popup;
    uint8_t  has_swatch;
    COLORREF swatch_col;
} MenuEntry;

#define MENU_ENTRY_MAX 288
#define CTX_ENTRY_MAX  128
#ifndef WM_XBUTTONDOWN
#define WM_XBUTTONDOWN 0x020B
#endif
#ifndef XBUTTON1
#define XBUTTON1 0x0001
#define XBUTTON2 0x0002
#endif
#ifndef GET_XBUTTON_WPARAM
#define GET_XBUTTON_WPARAM(w) (HIWORD(w))
#endif
#ifndef GET_WHEEL_DELTA_WPARAM
#define GET_WHEEL_DELTA_WPARAM(w) ((short)HIWORD(w))
#endif

typedef enum EditMode {
    MODE_READ  = 0,
    MODE_SPLIT = 1,
    MODE_EDIT  = 2
} EditMode;

/* Menu / Command IDs */
enum {
    IDM_FILE_NEW = 1001,
    IDM_FILE_OPEN,
    IDM_FILE_SAVE,
    IDM_FILE_SAVE_AS,
    IDM_FILE_RELOAD,
    IDM_FILE_EXPORT_HTML,
    IDM_FILE_PRINT,
    IDM_FILE_AUTORELOAD,
    IDM_FILE_DEMO,
    IDM_FILE_EXIT,

    IDM_EDIT_MODE_READ = 1101,
    IDM_EDIT_MODE_SPLIT,
    IDM_EDIT_MODE_WRITE,
    IDM_EDIT_UNDO,
    IDM_EDIT_CUT,
    IDM_EDIT_COPY,
    IDM_EDIT_COPY_LINK,
    IDM_EDIT_PASTE,
    IDM_EDIT_SELECT_ALL,
    IDM_EDIT_FIND,
    IDM_EDIT_FIND_NEXT,
    IDM_EDIT_FIND_PREV,

    IDM_VIEW_SIDEBAR = 1201,
    IDM_VIEW_FOLD_ALL,
    IDM_VIEW_EXPAND_ALL,
    IDM_VIEW_THEME_LIGHT,
    IDM_VIEW_THEME_DARK,
    IDM_VIEW_THEME_SEPIA,
    IDM_VIEW_THEME_CYCLE,
    IDM_VIEW_WIDE,
    IDM_VIEW_SOURCE,
    IDM_VIEW_SMOOTH_SCROLL,
    IDM_VIEW_FONT_BUILTIN_MATH,
    IDM_VIEW_FONT_SYSTEM_MATH,
    IDM_VIEW_FONT_RELOAD_DIR,
    IDM_VIEW_ZOOM_IN,
    IDM_VIEW_ZOOM_OUT,
    IDM_VIEW_ZOOM_RESET,

    IDM_NAV_BACK = 1301,
    IDM_NAV_FORWARD,
    IDM_NAV_TOP,
    IDM_NAV_BOTTOM,

    IDM_LANG_ZH_CN = 1401,
    IDM_LANG_ZH_TW,
    IDM_LANG_EN_US,
    IDM_LANG_JA_JP,
    IDM_LANG_CYCLE,
    IDM_LANG_LOAD_PACK,
    IDM_LANG_EXPORT_TPL,

    IDM_HELP_ABOUT = 1501,

    /* Reading Annotation Menu (ephemeral unless explicitly saved to .mdnote) */
    IDM_ANNO_TOOL_SELECT = 1601,
    IDM_ANNO_TOOL_HIGHLIGHT,
    IDM_ANNO_TOOL_PEN,
    IDM_ANNO_TOOL_MARKER,
    IDM_ANNO_TOOL_ERASER,
    IDM_ANNO_TOOL_EYEDROPPER,
    IDM_ANNO_AUTO_ALIGN,
    IDM_ANNO_HL_APPLY,
    IDM_ANNO_FG_APPLY,
    IDM_ANNO_UNDERLINE_APPLY,
    IDM_ANNO_WAVY_APPLY,
    IDM_ANNO_STRIKE_APPLY,
    IDM_ANNO_HL_REMOVE,
    IDM_ANNO_HL_REMOVE_HERE,
    IDM_ANNO_HL_YELLOW,
    IDM_ANNO_HL_GREEN,
    IDM_ANNO_HL_BLUE,
    IDM_ANNO_HL_PINK,
    IDM_ANNO_HL_PURPLE,
    IDM_ANNO_HL_CUSTOM,
    IDM_ANNO_FG_RED,
    IDM_ANNO_FG_BLUE,
    IDM_ANNO_FG_GREEN,
    IDM_ANNO_FG_ORANGE,
    IDM_ANNO_FG_PURPLE,
    IDM_ANNO_FG_GRAY,
    IDM_ANNO_FG_CUSTOM_TEXT,
    IDM_ANNO_PEN_RED,
    IDM_ANNO_PEN_ORANGE,
    IDM_ANNO_PEN_YELLOW,
    IDM_ANNO_PEN_GREEN,
    IDM_ANNO_PEN_BLUE,
    IDM_ANNO_PEN_PURPLE,
    IDM_ANNO_PEN_CUSTOM,
    IDM_ANNO_WIDTH_THIN,
    IDM_ANNO_WIDTH_MED,
    IDM_ANNO_WIDTH_THICK,
    IDM_ANNO_WIDTH_MARKER,
    IDM_ANNO_BG_CUSTOM,
    IDM_ANNO_FG_CUSTOM,
    IDM_ANNO_BG_GREEN,
    IDM_ANNO_BG_CREAM,
    IDM_ANNO_BG_GRAY,
    IDM_ANNO_BG_NAVY,
    IDM_ANNO_BG_RESET,
    IDM_ANNO_BG_IMG_PICK,
    IDM_ANNO_BG_IMG_CLEAR,
    IDM_ANNO_BGFIT_COVER,
    IDM_ANNO_BGFIT_CONTAIN,
    IDM_ANNO_BGFIT_STRETCH,
    IDM_ANNO_BGFIT_TILE,
    IDM_ANNO_BGFIT_CENTER,
    IDM_ANNO_BG_AUTO_PROC,
    IDM_ANNO_BG_OP_20,
    IDM_ANNO_BG_OP_35,
    IDM_ANNO_BG_OP_55,
    IDM_ANNO_BG_OP_80,
    IDM_ANNO_BG_OP_100,
    IDM_ANNO_UNDO,
    IDM_ANNO_REDO,
    IDM_ANNO_CLEAR_STROKES,
    IDM_ANNO_CLEAR_HL,
    IDM_ANNO_CLEAR_ALL,
    IDM_ANNO_SAVE_NOTE,
    IDM_ANNO_IMPORT_NOTE,
    IDM_ANNO_EXPORT_NOTES,

    /* Context-menu 1-click direct apply & eyedropper target assignment */
    IDM_CTX_FIND_SEL = 1701,
    IDM_CTX_OPEN_LINK,
    IDM_CTX_COPY_CODE,
    IDM_CTX_HL_YELLOW,
    IDM_CTX_HL_GREEN,
    IDM_CTX_HL_BLUE,
    IDM_CTX_HL_PINK,
    IDM_CTX_HL_PURPLE,
    IDM_CTX_HL_CUSTOM_APPLY,
    IDM_CTX_FG_RED,
    IDM_CTX_FG_BLUE,
    IDM_CTX_FG_GREEN,
    IDM_CTX_FG_ORANGE,
    IDM_CTX_FG_PURPLE,
    IDM_CTX_FG_GRAY,
    IDM_CTX_FG_CUSTOM_APPLY,
    IDM_EYEDROP_SET_PEN,
    IDM_EYEDROP_SET_HL,
    IDM_EYEDROP_SET_FG,
    IDM_EYEDROP_SET_BG,
    IDM_EYEDROP_COPY_HEX,
    IDM_CTX_DIAG_TOGGLE_SRC,
    IDM_CTX_DIAG_VIEWER,
    IDM_CTX_DIAG_COPY_SRC,
    IDM_CTX_DIAG_COPY_IMG,
    IDM_CTX_DIAG_EXPORT_SVG,
    IDM_CTX_DIAG_EXPORT_PNG,
    IDM_CTX_IMG_VIEWER,
    IDM_CTX_IMG_COPY,
    IDM_CTX_IMG_SAVE_AS,

    IDC_FIND_EDIT = 2001,
    IDC_FIND_PREV,
    IDC_FIND_NEXT,
    IDC_FIND_CLOSE,
    IDC_FIND_COUNT,
    IDC_EDITOR,

    TIMER_WATCH         = 3001,
    TIMER_COPIED        = 3002,
    TIMER_PREVIEW       = 3003,
    TIMER_SMOOTH_SCROLL = 3004,
    TIMER_RELAYOUT      = 3005,
    TIMER_SETTLE        = 3006,
    TIMER_SAVE_CFG      = 3007,
    TIMER_ZOOM_COMMIT   = 3008
};

typedef struct HistoryEntry {
    WCHAR path[MAX_PATH];
    int   is_demo;
    int   scroll_y;
} HistoryEntry;

#define HISTORY_MAX 64

typedef struct AppState {
    HINSTANCE     hinst;
    HWND          hwnd_main;
    HWND          hwnd_sidebar;
    HWND          hwnd_editor;
    HWND          hwnd_doc;
    HWND          hwnd_find;
    HWND          hwnd_find_edit;
    HWND          hwnd_find_prev;
    HWND          hwnd_find_next;
    HWND          hwnd_find_close;
    HWND          hwnd_find_count;
    WNDPROC       orig_find_proc;
    WNDPROC       orig_editor_proc;
    HMENU         hmenu;
    HFONT         hfont_ctrl;
    HFONT         hfont_editor;
    HBRUSH        hbr_editor;
    COLORREF      editor_bg_col;
    HBRUSH        hbr_menubar;
    HBRUSH        hbr_menupopup;
    HBRUSH        hbr_find_edit;
    COLORREF      find_edit_bg_col;
    HBRUSH        hbr_find_static;
    COLORREF      find_static_bg_col;
    MenuEntry     menu_entries[MENU_ENTRY_MAX];
    int           menu_entry_count;
    MenuEntry     ctx_entries[CTX_ENTRY_MAX];
    int           ctx_entry_count;

    int           dpi;
    int           zoom_pct;
    ThemeId       theme_id;
    int           show_sidebar;
    int           sidebar_w;
    int           init_sidebar_w_96;
    int           init_use_builtin_math;
    int           wide_mode;
    int           source_mode;
    int           smooth_scroll;
    int           auto_reload;
    int           show_find;
    EditMode      edit_mode;
    int           edit_split_pct; /* 20..80 */
    int           config_ready;
    WCHAR         custom_lang_path[MAX_PATH];

    /* Current file state */
    WCHAR         file_path[MAX_PATH];
    int           is_demo;
    int           is_dirty;
    int           syncing_editor;
    XpEncoding    encoding;
    int           has_crlf;
    char*         raw_utf8;
    size_t        raw_len;
    FILETIME      file_mtime;
    DWORD         file_size_lo;

    MdDoc*        doc;
    DocLayout     layout;
    FontCache     fc;
    RenderSurface surf_doc;
    RenderSurface surf_side;
    RenderSurface surf_status;
    RenderSurface surf_badge;
    RenderBgCache bg_cache;
    int           doc_dirty;
    int           doc_dirty_full;
    int           doc_scroll_dirty;
    int           surf_doc_valid;
    int           surf_doc_scroll_y;
    RECT          doc_dirty_rc;
    int           layout_valid;
    int           layout_wide_mode;
    int           layout_zoom_pct;
    int           last_active_toc;
    RECT          active_stroke_rc;
    int           has_active_stroke_rc;
    RECT          last_eyedrop_rc;
    int           has_last_eyedrop_rc;

    /* Collapsible TOC tree state */
    uint8_t*      toc_collapsed;
    uint32_t      toc_collapsed_cap;

    /* Interaction state */
    int           scroll_y;
    int           scroll_pos16;
    int           scroll_vel16;
    int           scroll_target_y;
    int           scroll_anim_active;
    LARGE_INTEGER scroll_last_qpc;
    int           side_scroll_y;
    int           side_scroll_pos16;
    int           side_scroll_vel16;
    int           side_scroll_target_y;
    int           side_scroll_anim_active;
    LARGE_INTEGER side_scroll_last_qpc;
    int           in_size_move;
    int           zoom_interactive;
    int           zoom_commit_pending;
    int           zoom_anchor_y;
    int           relayout_pending;
    int           editor_font_dirty;
    int           config_save_pending;
    int           doc_text_dirty;
    DWORD         last_relayout_tick;
    int           hover_vscroll;
    int           dragging_vscroll;
    int           vscroll_drag_off;
    int           hover_vis_toc;
    int           hover_side_btn;
    int           dragging_split;   /* 0=none, 1=sidebar splitter, 2=editor splitter */
    int           ed_split_x;       /* cached editor splitter x in main client coords */
    int           selecting;
    int           has_selection;
    uint32_t      sel_anchor;
    uint32_t      sel_end;
    int32_t       hover_link_idx;
    int32_t       hover_copy_blk;
    int32_t       copied_blk;
    int32_t       hover_diag_blk;
    int           hover_diag_btn;
    int32_t       ctx_link_idx;
    int32_t       ctx_code_blk;
    int32_t       ctx_diag_blk;
    int32_t       ctx_img_idx;
    int           ctx_flat_valid;
    uint32_t      ctx_flat_pos;
    POINT         down_pt;

    /* Ephemeral reading annotations & .mdnote state */
    AnnoDoc       anno;
    int           drawing_stroke;
    int           erasing_anno;
    int           erased_in_drag;
    int           eyedrop_hover;
    int           eyedrop_x;
    int           eyedrop_y;
    COLORREF      eyedrop_col;
    COLORREF      picked_col;
    COLORREF      custom_colors[16];

    /* Search state */
    FindMatch*    matches;
    int           match_count;
    int           cur_match;
    WCHAR         find_query[256];

    /* Navigation history */
    HistoryEntry  history[HISTORY_MAX];
    int           hist_count;
    int           hist_pos;
} AppState;

static AppState* g_app = NULL;

static const WCHAR CLS_MAIN[]    = L"ShinkouMDReaderMainWnd";
static const WCHAR CLS_SIDEBAR[] = L"ShinkouMDReaderSidebar";
static const WCHAR CLS_DOC[]     = L"ShinkouMDReaderDocView";
static const WCHAR CLS_FIND[]    = L"ShinkouMDReaderFindBar";
static const WCHAR CLS_ABOUT[]   = L"ShinkouMDReaderAboutWnd";

/* Forward declarations */
static void handle_command(AppState* app, int id);
static void arrange_children(AppState* app);
static void parse_current_buffer(AppState* app, int keep_scroll);
static void update_title(AppState* app);
static void update_menu_checks(AppState* app);
static void sync_editor_from_buffer(AppState* app);
static int  sync_buffer_from_editor(AppState* app);
static int  save_current_file(AppState* app, int force_dialog);
static int  save_mdnote_dialog(AppState* app);
static void save_app_config(AppState* app);

static void invalidate_doc_full(AppState* app) {
    app->doc_dirty = 1;
    app->doc_dirty_full = 1;
    app->doc_scroll_dirty = 0;
    app->surf_doc_valid = 0;
    if (app->hwnd_doc) InvalidateRect(app->hwnd_doc, NULL, FALSE);
}

static void invalidate_doc_scroll(AppState* app) {
    if (app->surf_doc_valid && !app->doc_dirty && !app->doc_dirty_full &&
        !app->anno.has_bg_img && !app->zoom_commit_pending) {
        app->doc_scroll_dirty = 1;
        if (app->hwnd_doc) InvalidateRect(app->hwnd_doc, NULL, FALSE);
    } else {
        invalidate_doc_full(app);
    }
}

static void invalidate_doc_rect(AppState* app, const RECT* rc) {
    if (!rc || rc->right <= rc->left || rc->bottom <= rc->top) return;
    if (app->doc_scroll_dirty) {
        invalidate_doc_full(app);
        return;
    }
    if (!app->doc_dirty) {
        app->doc_dirty = 1;
        app->doc_dirty_full = 0;
        app->doc_dirty_rc = *rc;
    } else if (!app->doc_dirty_full) {
        UnionRect(&app->doc_dirty_rc, &app->doc_dirty_rc, rc);
    }
    if (app->hwnd_doc) InvalidateRect(app->hwnd_doc, rc, FALSE);
}

/* =========================================================================
 * Clipboard Helper
 * ========================================================================= */
static void copy_wstr_to_clipboard(HWND hwnd, const WCHAR* text, size_t len) {
    HGLOBAL hmem;
    WCHAR* dst;
    if (!text || len == 0) return;
    if (!OpenClipboard(hwnd)) return;
    EmptyClipboard();
    hmem = GlobalAlloc(GMEM_MOVEABLE, (len + 1) * sizeof(WCHAR));
    if (hmem) {
        dst = (WCHAR*)GlobalLock(hmem);
        if (dst) {
            memcpy(dst, text, len * sizeof(WCHAR));
            dst[len] = 0;
            GlobalUnlock(hmem);
            SetClipboardData(CF_UNICODETEXT, hmem);
        } else {
            GlobalFree(hmem);
        }
    }
    CloseClipboard();
}

/* =========================================================================
 * UI Metrics
 * ========================================================================= */
static int get_status_h(const AppState* app) {
    int h = MulDiv(24, app->dpi, 96);
    return h < 20 ? 20 : h;
}

static int get_find_h(const AppState* app) {
    int h = MulDiv(36, app->dpi, 96);
    return h < 30 ? 30 : h;
}

static int get_splitter_w(const AppState* app) {
    int w = MulDiv(5, app->dpi, 96);
    return w < 4 ? 4 : w;
}

static int get_rail_w(const AppState* app) {
    int w = MulDiv(28, app->dpi, 96);
    return w < 24 ? 24 : w;
}

static int get_doc_scrollbar_w(const AppState* app) {
    int w = MulDiv(13, app->dpi, 96);
    return w < 10 ? 10 : w;
}

static int get_sidebar_item_h(const AppState* app) {
    return font_scale_px(&app->fc, 28);
}

static const WCHAR* get_theme_local_name(ThemeId id) {
    if (id == THEME_DARK)  return i18n_get(STR_THEME_DARK_NAME);
    if (id == THEME_SEPIA) return i18n_get(STR_THEME_SEPIA_NAME);
    return i18n_get(STR_THEME_LIGHT_NAME);
}

static void ensure_toc_collapsed_cap(AppState* app, uint32_t cnt) {
    if (cnt <= app->toc_collapsed_cap) return;
    {
        uint8_t* np = (uint8_t*)xp_realloc(app->toc_collapsed, cnt);
        if (np) {
            memset(np + app->toc_collapsed_cap, 0, cnt - app->toc_collapsed_cap);
            app->toc_collapsed = np;
            app->toc_collapsed_cap = cnt;
        }
    }
}

static void recreate_editor_font(AppState* app) {
    int ed_px = font_scale_px(&app->fc, 14);
    if (ed_px < 10) ed_px = 10;
    if (app->hfont_editor) DeleteObject(app->hfont_editor);
    app->hfont_editor = CreateFontW(-ed_px, 0, 0, 0, FW_NORMAL, 0, 0, 0,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, app->fc.mono_face);
    if (app->hfont_editor && app->hwnd_editor) {
        SendMessageW(app->hwnd_editor, WM_SETFONT, (WPARAM)app->hfont_editor,
                     app->edit_mode != MODE_READ ? TRUE : FALSE);
    }
    app->editor_font_dirty = 0;
}

static void recreate_ui_fonts(AppState* app) {
    if (app->hfont_ctrl) DeleteObject(app->hfont_ctrl);
    app->hfont_ctrl = CreateFontW(-MulDiv(13, app->dpi, 96), 0, 0, 0, FW_NORMAL, 0, 0, 0,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, app->fc.sans_face);
    if (app->hfont_ctrl && app->hwnd_find_edit) {
        SendMessageW(app->hwnd_find_edit,  WM_SETFONT, (WPARAM)app->hfont_ctrl, TRUE);
        SendMessageW(app->hwnd_find_count, WM_SETFONT, (WPARAM)app->hfont_ctrl, TRUE);
        SendMessageW(app->hwnd_find_prev,  WM_SETFONT, (WPARAM)app->hfont_ctrl, TRUE);
        SendMessageW(app->hwnd_find_next,  WM_SETFONT, (WPARAM)app->hfont_ctrl, TRUE);
        SendMessageW(app->hwnd_find_close, WM_SETFONT, (WPARAM)app->hfont_ctrl, TRUE);
    }
    recreate_editor_font(app);
}

/* =========================================================================
 * Fully Themed Owner-Drawn Menu Bar & Popup Menus (XP 5.01 ~ Windows 11)
 * ========================================================================= */
static MenuEntry* alloc_menu_entry(MenuEntry* pool, int* count, int cap,
                                   const WCHAR* text, int is_top, int is_sep, int is_popup,
                                   int has_swatch, COLORREF swatch_col) {
    MenuEntry* e;
    if (*count >= cap) return NULL;
    e = &pool[(*count)++];
    e->text[0]    = 0;
    if (text) xp_wcscpy_s(e->text, 96, text);
    e->is_top     = (uint8_t)is_top;
    e->is_sep     = (uint8_t)is_sep;
    e->is_popup   = (uint8_t)is_popup;
    e->has_swatch = (uint8_t)has_swatch;
    e->swatch_col = swatch_col;
    return e;
}

static void menu_add_item(AppState* app, HMENU hm, UINT id, const WCHAR* text, int is_top, HMENU sub) {
    MenuEntry* e = alloc_menu_entry(app->menu_entries, &app->menu_entry_count, MENU_ENTRY_MAX,
                                    text, is_top, 0, sub ? 1 : 0, 0, 0);
    if (e) {
        AppendMenuW(hm, MF_OWNERDRAW | (sub ? MF_POPUP : 0),
                    sub ? (UINT_PTR)sub : (UINT_PTR)id, (LPCWSTR)e);
    } else {
        AppendMenuW(hm, sub ? MF_POPUP : MF_STRING,
                    sub ? (UINT_PTR)sub : (UINT_PTR)id, text);
    }
}

static void menu_add_color(AppState* app, HMENU hm, UINT id, const WCHAR* text, COLORREF col) {
    MenuEntry* e = alloc_menu_entry(app->menu_entries, &app->menu_entry_count, MENU_ENTRY_MAX,
                                    text, 0, 0, 0, 1, col);
    if (e) AppendMenuW(hm, MF_OWNERDRAW, id, (LPCWSTR)e);
    else   AppendMenuW(hm, MF_STRING, id, text);
}

static void menu_add_sep(AppState* app, HMENU hm) {
    MenuEntry* e = alloc_menu_entry(app->menu_entries, &app->menu_entry_count, MENU_ENTRY_MAX,
                                    L"", 0, 1, 0, 0, 0);
    if (e) AppendMenuW(hm, MF_OWNERDRAW | MF_SEPARATOR, 0, (LPCWSTR)e);
    else   AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
}

static void ctx_add_item(AppState* app, HMENU hm, UINT id, const WCHAR* text, UINT extra_flags) {
    MenuEntry* e = alloc_menu_entry(app->ctx_entries, &app->ctx_entry_count, CTX_ENTRY_MAX,
                                    text, 0, 0, 0, 0, 0);
    if (e) AppendMenuW(hm, MF_OWNERDRAW | extra_flags, id, (LPCWSTR)e);
    else   AppendMenuW(hm, MF_STRING | extra_flags, id, text);
}

static void ctx_add_color(AppState* app, HMENU hm, UINT id, const WCHAR* text, COLORREF col, UINT extra_flags) {
    MenuEntry* e = alloc_menu_entry(app->ctx_entries, &app->ctx_entry_count, CTX_ENTRY_MAX,
                                    text, 0, 0, 0, 1, col);
    if (e) AppendMenuW(hm, MF_OWNERDRAW | extra_flags, id, (LPCWSTR)e);
    else   AppendMenuW(hm, MF_STRING | extra_flags, id, text);
}

static void ctx_add_sub(AppState* app, HMENU hm, HMENU sub, const WCHAR* text) {
    MenuEntry* e = alloc_menu_entry(app->ctx_entries, &app->ctx_entry_count, CTX_ENTRY_MAX,
                                    text, 0, 0, 1, 0, 0);
    if (e) AppendMenuW(hm, MF_OWNERDRAW | MF_POPUP, (UINT_PTR)sub, (LPCWSTR)e);
    else   AppendMenuW(hm, MF_POPUP, (UINT_PTR)sub, text);
}

static void ctx_add_sep(AppState* app, HMENU hm) {
    MenuEntry* e = alloc_menu_entry(app->ctx_entries, &app->ctx_entry_count, CTX_ENTRY_MAX,
                                    L"", 0, 1, 0, 0, 0);
    if (e) AppendMenuW(hm, MF_OWNERDRAW | MF_SEPARATOR, 0, (LPCWSTR)e);
    else   AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
}

static void apply_menu_theme(AppState* app) {
    const Theme* th = theme_get(app->theme_id);
    MENUINFO mi;
    int i, cnt;

    if (app->hbr_menubar)   DeleteObject(app->hbr_menubar);
    if (app->hbr_menupopup) DeleteObject(app->hbr_menupopup);
    app->hbr_menubar   = CreateSolidBrush(th->status_bg);
    app->hbr_menupopup = CreateSolidBrush(th->sidebar_bg);

    if (!app->hmenu) return;
    memset(&mi, 0, sizeof(mi));
    mi.cbSize  = sizeof(mi);
    mi.fMask   = MIM_BACKGROUND;
    mi.hbrBack = app->hbr_menubar;
    SetMenuInfo(app->hmenu, &mi);

    mi.fMask   = MIM_BACKGROUND | MIM_APPLYTOSUBMENUS;
    mi.hbrBack = app->hbr_menupopup;
    cnt = GetMenuItemCount(app->hmenu);
    for (i = 0; i < cnt; i++) {
        HMENU sub = GetSubMenu(app->hmenu, i);
        if (sub) SetMenuInfo(sub, &mi);
    }
    if (app->hwnd_main) {
        DrawMenuBar(app->hwnd_main);
    }
}

static void paint_menubar_nc_chrome(const AppState* app, HWND hwnd) {
    MENUBARINFO mbi;
    RECT wrc;
    POINT c0;
    HDC wdc;
    const Theme* th;
    int bar_l, bar_r, bar_b, client_t;

    if (!app || !hwnd || !app->hmenu) return;
    memset(&mbi, 0, sizeof(mbi));
    mbi.cbSize = sizeof(mbi);
    if (!GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi)) return;
    if (!GetWindowRect(hwnd, &wrc)) return;

    c0.x = 0; c0.y = 0;
    ClientToScreen(hwnd, &c0);
    bar_l    = mbi.rcBar.left   - wrc.left;
    bar_r    = mbi.rcBar.right  - wrc.left;
    bar_b    = mbi.rcBar.bottom - wrc.top;
    client_t = c0.y - wrc.top;
    if (bar_r <= bar_l) return;

    th = theme_get(app->theme_id);
    wdc = GetWindowDC(hwnd);
    if (!wdc) return;

    /* Cover the bright 1px OS separator strip directly below the menu bar on Win7/10/11 & XP */
    {
        RECT lrc;
        HBRUSH br = CreateSolidBrush(th->status_border);
        lrc.left   = bar_l;
        lrc.right  = bar_r;
        lrc.top    = (client_t > bar_b) ? bar_b : (bar_b - 1);
        lrc.bottom = (client_t > bar_b) ? client_t : bar_b;
        if (lrc.bottom > lrc.top) FillRect(wdc, &lrc, br);
        DeleteObject(br);
    }
    ReleaseDC(hwnd, wdc);
}

static HFONT get_menu_font(const AppState* app) {
    return app->hfont_ctrl ? app->hfont_ctrl : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
}

static void handle_menu_measure_item(AppState* app, HWND hwnd, MEASUREITEMSTRUCT* mis) {
    const MenuEntry* e = (const MenuEntry*)mis->itemData;
    HDC hdc;
    HGDIOBJ of;
    int dpi = app->dpi > 0 ? app->dpi : 96;
    if (!e) return;

    if (e->is_sep) {
        mis->itemWidth  = MulDiv(16, dpi, 96);
        mis->itemHeight = MulDiv(9, dpi, 96);
        return;
    }

    hdc = GetDC(hwnd);
    of = SelectObject(hdc, get_menu_font(app));
    if (e->is_top) {
        RECT r = { 0, 0, 0, 0 };
        int h = GetSystemMetrics(SM_CYMENU);
        DrawTextW(hdc, e->text, -1, &r, DT_CALCRECT | DT_SINGLELINE);
        mis->itemWidth  = (UINT)((r.right - r.left) + MulDiv(10, dpi, 96));
        mis->itemHeight = (UINT)(h > 18 ? h : MulDiv(22, dpi, 96));
    } else {
        const WCHAR* tab = NULL;
        const WCHAR* p;
        RECT r1 = { 0, 0, 0, 0 }, r2 = { 0, 0, 0, 0 };
        int w1 = 0, w2 = 0;
        for (p = e->text; *p; p++) {
            if (*p == L'\t') { tab = p; break; }
        }
        if (tab) {
            DrawTextW(hdc, e->text, (int)(tab - e->text), &r1, DT_CALCRECT | DT_SINGLELINE);
            DrawTextW(hdc, tab + 1, -1, &r2, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
            w1 = r1.right - r1.left;
            w2 = (r2.right - r2.left) + MulDiv(26, dpi, 96);
        } else {
            DrawTextW(hdc, e->text, -1, &r1, DT_CALCRECT | DT_SINGLELINE);
            w1 = r1.right - r1.left;
        }
        mis->itemWidth  = (UINT)(MulDiv(e->has_swatch ? 44 : 28, dpi, 96) + w1 + w2 + MulDiv(22, dpi, 96));
        mis->itemHeight = (UINT)MulDiv(24, dpi, 96);
    }
    SelectObject(hdc, of);
    ReleaseDC(hwnd, hdc);
}

static void handle_menu_draw_item(AppState* app, DRAWITEMSTRUCT* dis) {
    const MenuEntry* e = (const MenuEntry*)dis->itemData;
    const Theme* th = theme_get(app->theme_id);
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    int dpi = app->dpi > 0 ? app->dpi : 96;
    int selected = (dis->itemState & ODS_SELECTED) != 0;
    int hot      = (dis->itemState & ODS_HOTLIGHT) != 0;
    int disabled = (dis->itemState & (ODS_GRAYED | ODS_DISABLED)) != 0;
    int checked  = (dis->itemState & ODS_CHECKED) != 0;
    UINT accel_flag = (dis->itemState & ODS_NOACCEL) ? DT_HIDEPREFIX : 0;
    HGDIOBJ of;

    if (!e) return;
    SetBkMode(hdc, TRANSPARENT);

    if (e->is_top) {
        COLORREF bg = th->status_bg;
        COLORREF fg = disabled ? th->fg_muted : th->fg;
        HBRUSH br;
        if (selected && !disabled) {
            bg = th->sidebar_active_bg;
            fg = th->sidebar_active_fg;
        } else if (hot && !disabled) {
            bg = th->sidebar_hover_bg;
        }
        br = CreateSolidBrush(bg);
        FillRect(hdc, &rc, br);
        DeleteObject(br);

        of = SelectObject(hdc, get_menu_font(app));
        SetTextColor(hdc, fg);
        DrawTextW(hdc, e->text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | accel_flag);
        SelectObject(hdc, of);
        return;
    }

    /* Popup dropdown item background */
    {
        HBRUSH br = CreateSolidBrush(th->sidebar_bg);
        FillRect(hdc, &rc, br);
        DeleteObject(br);
    }

    if (e->is_sep) {
        int cy = (rc.top + rc.bottom) / 2;
        HPEN pen = CreatePen(PS_SOLID, 1, th->sidebar_border);
        HGDIOBJ op = SelectObject(hdc, pen);
        MoveToEx(hdc, rc.left + MulDiv(8, dpi, 96), cy, NULL);
        LineTo(hdc, rc.right - MulDiv(8, dpi, 96), cy);
        SelectObject(hdc, op);
        DeleteObject(pen);
        return;
    }

    if (selected && !disabled) {
        RECT hrc = { rc.left + 2, rc.top + 1, rc.right - 2, rc.bottom - 1 };
        HBRUSH br = CreateSolidBrush(th->sidebar_active_bg);
        FillRect(hdc, &hrc, br);
        DeleteObject(br);
    }

    /* Crisp vector checkmark in left gutter */
    if (checked) {
        int cx = rc.left + MulDiv(13, dpi, 96);
        int cy = (rc.top + rc.bottom) / 2;
        int s = MulDiv(4, dpi, 96);
        HPEN pen = CreatePen(PS_SOLID, dpi >= 144 ? 2 : 1,
                             (selected && !disabled) ? th->sidebar_active_fg : th->link);
        HGDIOBJ op = SelectObject(hdc, pen);
        MoveToEx(hdc, cx - s, cy, NULL);
        LineTo(hdc, cx - s / 3, cy + s - 1);
        LineTo(hdc, cx + s + 1, cy - s + 1);
        SelectObject(hdc, op);
        DeleteObject(pen);
    }

    /* Optional real color swatch square inside color menus */
    if (e->has_swatch) {
        int sw = MulDiv(12, dpi, 96);
        int sx = rc.left + MulDiv(24, dpi, 96);
        int sy = (rc.top + rc.bottom - sw) / 2;
        HBRUSH sbr = CreateSolidBrush(e->swatch_col);
        HPEN spen  = CreatePen(PS_SOLID, 1, th->fg_muted);
        HGDIOBJ ob = SelectObject(hdc, sbr);
        HGDIOBJ op = SelectObject(hdc, spen);
        RoundRect(hdc, sx, sy, sx + sw, sy + sw, 3, 3);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(sbr);
        DeleteObject(spen);
    }

    /* Left label + optional right-aligned shortcut */
    {
        const WCHAR* tab = NULL;
        const WCHAR* p;
        RECT trc = rc;
        COLORREF fg = disabled ? th->fg_muted : (selected ? th->sidebar_active_fg : th->fg);
        trc.left  += MulDiv(e->has_swatch ? 42 : 26, dpi, 96);
        trc.right -= MulDiv(20, dpi, 96);
        for (p = e->text; *p; p++) {
            if (*p == L'\t') { tab = p; break; }
        }
        of = SelectObject(hdc, get_menu_font(app));
        SetTextColor(hdc, fg);
        if (tab) {
            DrawTextW(hdc, e->text, (int)(tab - e->text), &trc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | accel_flag);
            SetTextColor(hdc, (selected && !disabled) ? th->sidebar_active_fg : th->fg_muted);
            DrawTextW(hdc, tab + 1, -1, &trc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        } else {
            DrawTextW(hdc, e->text, -1, &trc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | accel_flag);
        }
        SelectObject(hdc, of);
    }

    /* Submenu chevron + exclude clip rect so OS doesn't draw legacy black arrow over dark mode */
    if (e->is_popup) {
        int cx = rc.right - MulDiv(10, dpi, 96);
        int cy = (rc.top + rc.bottom) / 2;
        int r  = MulDiv(3, dpi, 96);
        HPEN pen = CreatePen(PS_SOLID, 1, (selected && !disabled) ? th->sidebar_active_fg : th->fg_muted);
        HGDIOBJ op = SelectObject(hdc, pen);
        POINT pts[3];
        pts[0].x = cx - r / 2; pts[0].y = cy - r;
        pts[1].x = cx + r / 2; pts[1].y = cy;
        pts[2].x = cx - r / 2; pts[2].y = cy + r;
        Polyline(hdc, pts, 3);
        SelectObject(hdc, op);
        DeleteObject(pen);
        ExcludeClipRect(hdc, rc.right - MulDiv(18, dpi, 96), rc.top, rc.right, rc.bottom);
    }
}

static LRESULT handle_menu_char(HMENU hmenu, WCHAR ch) {
    int cnt, i;
    WCHAR target = xp_towlower(ch);
    if (!hmenu) return 0;
    cnt = GetMenuItemCount(hmenu);
    for (i = 0; i < cnt; i++) {
        MENUITEMINFOW mii;
        const MenuEntry* e;
        const WCHAR* p;
        memset(&mii, 0, sizeof(mii));
        mii.cbSize = sizeof(mii);
        mii.fMask  = MIIM_DATA;
        if (!GetMenuItemInfoW(hmenu, (UINT)i, TRUE, &mii)) continue;
        e = (const MenuEntry*)mii.dwItemData;
        if (!e || e->is_sep) continue;
        for (p = e->text; *p; p++) {
            if (*p == L'&' && p[1] && p[1] != L'&') {
                if (xp_towlower(p[1]) == target) {
                    return MAKELRESULT(i, MNC_EXECUTE);
                }
                break;
            }
        }
    }
    return 0;
}

static void draw_themed_button(const AppState* app, DRAWITEMSTRUCT* dis, COLORREF parent_bg) {
    const Theme* th = theme_get(app->theme_id);
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    int pressed = (dis->itemState & ODS_SELECTED) != 0;
    COLORREF fill = pressed ? th->sidebar_active_bg : th->code_btn_bg;
    COLORREF bdr  = pressed ? th->link : th->code_border;
    COLORREF fg   = pressed ? th->sidebar_active_fg : th->fg;
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen  = CreatePen(PS_SOLID, 1, bdr);
    HGDIOBJ ob = SelectObject(hdc, br);
    HGDIOBJ op = SelectObject(hdc, pen);
    WCHAR txt[64];
    GetWindowTextW(dis->hwndItem, txt, 64);

    {
        HBRUSH bbg = CreateSolidBrush(parent_bg);
        FillRect(hdc, &rc, bbg);
        DeleteObject(bbg);
    }
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 4, 4);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(br);
    DeleteObject(pen);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, fg);
    {
        HGDIOBJ of = SelectObject(hdc, get_menu_font(app));
        DrawTextW(hdc, txt, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(hdc, of);
    }
}

static HMENU create_main_menu(AppState* app) {
    HMENU mb = CreateMenu();
    HMENU mf = CreatePopupMenu();
    HMENU me = CreatePopupMenu();
    HMENU mv = CreatePopupMenu();
    HMENU ma = CreatePopupMenu();
    HMENU ma_deco = CreatePopupMenu();
    HMENU ma_hlc = CreatePopupMenu();
    HMENU ma_fgc = CreatePopupMenu();
    HMENU ma_penc = CreatePopupMenu();
    HMENU ma_penw = CreatePopupMenu();
    HMENU ma_bg = CreatePopupMenu();
    HMENU ma_bgfit = CreatePopupMenu();
    HMENU ma_bgproc = CreatePopupMenu();
    HMENU mn = CreatePopupMenu();
    HMENU ml = CreatePopupMenu();
    HMENU mh = CreatePopupMenu();

    app->menu_entry_count = 0;

    menu_add_item(app, mf, IDM_FILE_NEW,         i18n_get(STR_FILE_NEW), 0, NULL);
    menu_add_item(app, mf, IDM_FILE_OPEN,        i18n_get(STR_FILE_OPEN), 0, NULL);
    menu_add_item(app, mf, IDM_FILE_SAVE,        i18n_get(STR_FILE_SAVE), 0, NULL);
    menu_add_item(app, mf, IDM_FILE_SAVE_AS,     i18n_get(STR_FILE_SAVE_AS), 0, NULL);
    menu_add_sep(app, mf);
    menu_add_item(app, mf, IDM_FILE_RELOAD,      i18n_get(STR_FILE_RELOAD), 0, NULL);
    menu_add_item(app, mf, IDM_FILE_EXPORT_HTML, i18n_get(STR_FILE_EXPORT_HTML), 0, NULL);
    menu_add_item(app, mf, IDM_FILE_PRINT,       i18n_get(STR_FILE_PRINT), 0, NULL);
    menu_add_item(app, mf, IDM_FILE_AUTORELOAD,  i18n_get(STR_FILE_AUTORELOAD), 0, NULL);
    menu_add_item(app, mf, IDM_FILE_DEMO,        i18n_get(STR_FILE_DEMO), 0, NULL);
    menu_add_sep(app, mf);
    menu_add_item(app, mf, IDM_FILE_EXIT,        i18n_get(STR_FILE_EXIT), 0, NULL);

    menu_add_item(app, me, IDM_EDIT_MODE_READ,   i18n_get(STR_EDIT_MODE_READ), 0, NULL);
    menu_add_item(app, me, IDM_EDIT_MODE_SPLIT,  i18n_get(STR_EDIT_MODE_SPLIT), 0, NULL);
    menu_add_item(app, me, IDM_EDIT_MODE_WRITE,  i18n_get(STR_EDIT_MODE_WRITE), 0, NULL);
    menu_add_sep(app, me);
    menu_add_item(app, me, IDM_EDIT_UNDO,        i18n_get(STR_EDIT_UNDO), 0, NULL);
    menu_add_item(app, me, IDM_EDIT_CUT,         i18n_get(STR_EDIT_CUT), 0, NULL);
    menu_add_item(app, me, IDM_EDIT_COPY,        i18n_get(STR_EDIT_COPY), 0, NULL);
    menu_add_item(app, me, IDM_EDIT_PASTE,       i18n_get(STR_EDIT_PASTE), 0, NULL);
    menu_add_item(app, me, IDM_EDIT_SELECT_ALL,  i18n_get(STR_EDIT_SELECT_ALL), 0, NULL);
    menu_add_sep(app, me);
    menu_add_item(app, me, IDM_EDIT_FIND,        i18n_get(STR_EDIT_FIND), 0, NULL);
    menu_add_item(app, me, IDM_EDIT_FIND_NEXT,   i18n_get(STR_EDIT_FIND_NEXT), 0, NULL);
    menu_add_item(app, me, IDM_EDIT_FIND_PREV,   i18n_get(STR_EDIT_FIND_PREV), 0, NULL);

    menu_add_item(app, mv, IDM_VIEW_SIDEBAR,     i18n_get(STR_VIEW_SIDEBAR), 0, NULL);
    menu_add_item(app, mv, IDM_VIEW_FOLD_ALL,    i18n_get(STR_VIEW_FOLD_ALL), 0, NULL);
    menu_add_item(app, mv, IDM_VIEW_EXPAND_ALL,  i18n_get(STR_VIEW_EXPAND_ALL), 0, NULL);
    menu_add_sep(app, mv);
    menu_add_item(app, mv, IDM_VIEW_WIDE,          i18n_get(STR_VIEW_WIDE), 0, NULL);
    menu_add_item(app, mv, IDM_VIEW_SOURCE,        i18n_get(STR_VIEW_SOURCE), 0, NULL);
    menu_add_item(app, mv, IDM_VIEW_SMOOTH_SCROLL, i18n_get(STR_VIEW_SMOOTH_SCROLL), 0, NULL);
    menu_add_sep(app, mv);
    menu_add_item(app, mv, IDM_VIEW_THEME_LIGHT, i18n_get(STR_VIEW_THEME_LIGHT), 0, NULL);
    menu_add_item(app, mv, IDM_VIEW_THEME_DARK,  i18n_get(STR_VIEW_THEME_DARK), 0, NULL);
    menu_add_item(app, mv, IDM_VIEW_THEME_SEPIA, i18n_get(STR_VIEW_THEME_SEPIA), 0, NULL);
    menu_add_item(app, mv, IDM_VIEW_THEME_CYCLE, i18n_get(STR_VIEW_THEME_CYCLE), 0, NULL);
    menu_add_sep(app, mv);
    menu_add_item(app, mv, IDM_VIEW_FONT_BUILTIN_MATH, i18n_get(STR_VIEW_FONT_BUILTIN_MATH), 0, NULL);
    menu_add_item(app, mv, IDM_VIEW_FONT_SYSTEM_MATH,  i18n_get(STR_VIEW_FONT_SYSTEM_MATH), 0, NULL);
    menu_add_item(app, mv, IDM_VIEW_FONT_RELOAD_DIR,   i18n_get(STR_VIEW_FONT_LOAD_DIR), 0, NULL);
    menu_add_sep(app, mv);
    menu_add_item(app, mv, IDM_VIEW_ZOOM_IN,     i18n_get(STR_VIEW_ZOOM_IN), 0, NULL);
    menu_add_item(app, mv, IDM_VIEW_ZOOM_OUT,    i18n_get(STR_VIEW_ZOOM_OUT), 0, NULL);
    menu_add_item(app, mv, IDM_VIEW_ZOOM_RESET,  i18n_get(STR_VIEW_ZOOM_RESET), 0, NULL);

    menu_add_color(app, ma_hlc, IDM_ANNO_HL_YELLOW, i18n_get(STR_ANNO_HL_YELLOW), RGB(255, 243, 163));
    menu_add_color(app, ma_hlc, IDM_ANNO_HL_GREEN,  i18n_get(STR_ANNO_HL_GREEN),  RGB(198, 246, 213));
    menu_add_color(app, ma_hlc, IDM_ANNO_HL_BLUE,   i18n_get(STR_ANNO_HL_BLUE),   RGB(190, 227, 248));
    menu_add_color(app, ma_hlc, IDM_ANNO_HL_PINK,   i18n_get(STR_ANNO_HL_PINK),   RGB(254, 215, 226));
    menu_add_color(app, ma_hlc, IDM_ANNO_HL_PURPLE, i18n_get(STR_ANNO_HL_PURPLE), RGB(233, 216, 253));
    menu_add_sep(app, ma_hlc);
    menu_add_item(app, ma_hlc, IDM_ANNO_HL_CUSTOM, i18n_get(STR_ANNO_COLOR_CUSTOM), 0, NULL);

    menu_add_color(app, ma_fgc, IDM_ANNO_FG_RED,    i18n_get(STR_ANNO_FG_RED),    RGB(201, 42, 42));
    menu_add_color(app, ma_fgc, IDM_ANNO_FG_BLUE,   i18n_get(STR_ANNO_FG_BLUE),   RGB(24, 100, 171));
    menu_add_color(app, ma_fgc, IDM_ANNO_FG_GREEN,  i18n_get(STR_ANNO_FG_GREEN),  RGB(43, 138, 62));
    menu_add_color(app, ma_fgc, IDM_ANNO_FG_ORANGE, i18n_get(STR_ANNO_FG_ORANGE), RGB(217, 72, 15));
    menu_add_color(app, ma_fgc, IDM_ANNO_FG_PURPLE, i18n_get(STR_ANNO_FG_PURPLE), RGB(134, 46, 156));
    menu_add_color(app, ma_fgc, IDM_ANNO_FG_GRAY,   i18n_get(STR_ANNO_FG_GRAY),   RGB(108, 117, 125));
    menu_add_sep(app, ma_fgc);
    menu_add_item(app, ma_fgc, IDM_ANNO_FG_CUSTOM_TEXT, i18n_get(STR_ANNO_COLOR_CUSTOM), 0, NULL);

    menu_add_item(app, ma_deco, IDM_ANNO_HL_APPLY,        i18n_get(STR_ANNO_HL_APPLY), 0, NULL);
    menu_add_item(app, ma_deco, IDM_ANNO_FG_APPLY,        i18n_get(STR_ANNO_FG_APPLY), 0, NULL);
    menu_add_sep(app, ma_deco);
    menu_add_item(app, ma_deco, IDM_ANNO_UNDERLINE_APPLY, i18n_get(STR_ANNO_UNDERLINE_APPLY), 0, NULL);
    menu_add_item(app, ma_deco, IDM_ANNO_WAVY_APPLY,      i18n_get(STR_ANNO_WAVY_APPLY), 0, NULL);
    menu_add_item(app, ma_deco, IDM_ANNO_STRIKE_APPLY,    i18n_get(STR_ANNO_STRIKE_APPLY), 0, NULL);
    menu_add_sep(app, ma_deco);
    menu_add_item(app, ma_deco, IDM_ANNO_HL_REMOVE,       i18n_get(STR_ANNO_HL_REMOVE), 0, NULL);

    menu_add_color(app, ma_penc, IDM_ANNO_PEN_RED,    i18n_get(STR_ANNO_PEN_RED),    RGB(224, 49, 49));
    menu_add_color(app, ma_penc, IDM_ANNO_PEN_ORANGE, i18n_get(STR_ANNO_PEN_ORANGE), RGB(247, 103, 7));
    menu_add_color(app, ma_penc, IDM_ANNO_PEN_YELLOW, i18n_get(STR_ANNO_PEN_YELLOW), RGB(250, 176, 5));
    menu_add_color(app, ma_penc, IDM_ANNO_PEN_GREEN,  i18n_get(STR_ANNO_PEN_GREEN),  RGB(47, 158, 68));
    menu_add_color(app, ma_penc, IDM_ANNO_PEN_BLUE,   i18n_get(STR_ANNO_PEN_BLUE),   RGB(25, 113, 194));
    menu_add_color(app, ma_penc, IDM_ANNO_PEN_PURPLE, i18n_get(STR_ANNO_PEN_PURPLE), RGB(156, 54, 181));
    menu_add_sep(app, ma_penc);
    menu_add_item(app, ma_penc, IDM_ANNO_PEN_CUSTOM, i18n_get(STR_ANNO_COLOR_CUSTOM), 0, NULL);

    menu_add_item(app, ma_penw, IDM_ANNO_WIDTH_THIN,   i18n_get(STR_ANNO_WIDTH_THIN), 0, NULL);
    menu_add_item(app, ma_penw, IDM_ANNO_WIDTH_MED,    i18n_get(STR_ANNO_WIDTH_MED), 0, NULL);
    menu_add_item(app, ma_penw, IDM_ANNO_WIDTH_THICK,  i18n_get(STR_ANNO_WIDTH_THICK), 0, NULL);
    menu_add_item(app, ma_penw, IDM_ANNO_WIDTH_MARKER, i18n_get(STR_ANNO_WIDTH_MARKER), 0, NULL);

    menu_add_item(app, ma_bgfit, IDM_ANNO_BGFIT_COVER,   i18n_get(STR_ANNO_BGFIT_COVER), 0, NULL);
    menu_add_item(app, ma_bgfit, IDM_ANNO_BGFIT_CONTAIN, i18n_get(STR_ANNO_BGFIT_CONTAIN), 0, NULL);
    menu_add_item(app, ma_bgfit, IDM_ANNO_BGFIT_STRETCH, i18n_get(STR_ANNO_BGFIT_STRETCH), 0, NULL);
    menu_add_item(app, ma_bgfit, IDM_ANNO_BGFIT_TILE,    i18n_get(STR_ANNO_BGFIT_TILE), 0, NULL);
    menu_add_item(app, ma_bgfit, IDM_ANNO_BGFIT_CENTER,  i18n_get(STR_ANNO_BGFIT_CENTER), 0, NULL);

    menu_add_item(app, ma_bgproc, IDM_ANNO_BG_AUTO_PROC, i18n_get(STR_ANNO_BG_AUTO_PROC), 0, NULL);
    menu_add_sep(app, ma_bgproc);
    menu_add_item(app, ma_bgproc, IDM_ANNO_BG_OP_20,     i18n_get(STR_ANNO_BG_OP_20), 0, NULL);
    menu_add_item(app, ma_bgproc, IDM_ANNO_BG_OP_35,     i18n_get(STR_ANNO_BG_OP_35), 0, NULL);
    menu_add_item(app, ma_bgproc, IDM_ANNO_BG_OP_55,     i18n_get(STR_ANNO_BG_OP_55), 0, NULL);
    menu_add_item(app, ma_bgproc, IDM_ANNO_BG_OP_80,     i18n_get(STR_ANNO_BG_OP_80), 0, NULL);
    menu_add_item(app, ma_bgproc, IDM_ANNO_BG_OP_100,    i18n_get(STR_ANNO_BG_OP_100), 0, NULL);

    menu_add_item(app, ma_bg, IDM_ANNO_BG_IMG_PICK,  i18n_get(STR_ANNO_BG_IMG_PICK), 0, NULL);
    menu_add_item(app, ma_bg, IDM_ANNO_BG_IMG_CLEAR, i18n_get(STR_ANNO_BG_IMG_CLEAR), 0, NULL);
    menu_add_item(app, ma_bg, 0, i18n_get(STR_ANNO_SUB_BG_FIT),  0, ma_bgfit);
    menu_add_item(app, ma_bg, 0, i18n_get(STR_ANNO_SUB_BG_PROC), 0, ma_bgproc);
    menu_add_sep(app, ma_bg);
    menu_add_item(app, ma_bg, IDM_ANNO_BG_CUSTOM, i18n_get(STR_ANNO_BG_CUSTOM), 0, NULL);
    menu_add_item(app, ma_bg, IDM_ANNO_FG_CUSTOM, i18n_get(STR_ANNO_FG_CUSTOM), 0, NULL);
    menu_add_sep(app, ma_bg);
    menu_add_color(app, ma_bg, IDM_ANNO_BG_GREEN,  i18n_get(STR_ANNO_BG_GREEN), RGB(199, 237, 204));
    menu_add_color(app, ma_bg, IDM_ANNO_BG_CREAM,  i18n_get(STR_ANNO_BG_CREAM), RGB(251, 240, 217));
    menu_add_color(app, ma_bg, IDM_ANNO_BG_GRAY,   i18n_get(STR_ANNO_BG_GRAY),  RGB(236, 239, 241));
    menu_add_color(app, ma_bg, IDM_ANNO_BG_NAVY,   i18n_get(STR_ANNO_BG_NAVY),  RGB(22, 32, 42));
    menu_add_sep(app, ma_bg);
    menu_add_item(app, ma_bg, IDM_ANNO_BG_RESET,  i18n_get(STR_ANNO_BG_RESET), 0, NULL);

    menu_add_item(app, ma, IDM_ANNO_TOOL_SELECT,     i18n_get(STR_ANNO_TOOL_SELECT), 0, NULL);
    menu_add_item(app, ma, IDM_ANNO_TOOL_HIGHLIGHT,  i18n_get(STR_ANNO_TOOL_HIGHLIGHT), 0, NULL);
    menu_add_item(app, ma, IDM_ANNO_TOOL_PEN,        i18n_get(STR_ANNO_TOOL_PEN), 0, NULL);
    menu_add_item(app, ma, IDM_ANNO_TOOL_MARKER,     i18n_get(STR_ANNO_TOOL_MARKER), 0, NULL);
    menu_add_item(app, ma, IDM_ANNO_TOOL_ERASER,     i18n_get(STR_ANNO_TOOL_ERASER), 0, NULL);
    menu_add_item(app, ma, IDM_ANNO_TOOL_EYEDROPPER, i18n_get(STR_ANNO_TOOL_EYEDROP), 0, NULL);
    menu_add_item(app, ma, IDM_ANNO_AUTO_ALIGN,      i18n_get(STR_ANNO_AUTO_ALIGN), 0, NULL);
    menu_add_sep(app, ma);
    menu_add_item(app, ma, 0, i18n_get(STR_ANNO_SUB_TEXT_DECO), 0, ma_deco);
    menu_add_item(app, ma, 0, i18n_get(STR_ANNO_SUB_HL_COLOR),  0, ma_hlc);
    menu_add_item(app, ma, 0, i18n_get(STR_ANNO_SUB_FG_COLOR),  0, ma_fgc);
    menu_add_item(app, ma, 0, i18n_get(STR_ANNO_SUB_PEN_COLOR), 0, ma_penc);
    menu_add_item(app, ma, 0, i18n_get(STR_ANNO_SUB_PEN_WIDTH), 0, ma_penw);
    menu_add_item(app, ma, 0, i18n_get(STR_ANNO_SUB_READ_BG),   0, ma_bg);
    menu_add_sep(app, ma);
    menu_add_item(app, ma, IDM_ANNO_UNDO,           i18n_get(STR_ANNO_UNDO), 0, NULL);
    menu_add_item(app, ma, IDM_ANNO_REDO,           i18n_get(STR_ANNO_REDO), 0, NULL);
    menu_add_item(app, ma, IDM_ANNO_CLEAR_STROKES,  i18n_get(STR_ANNO_CLEAR_STROKES), 0, NULL);
    menu_add_item(app, ma, IDM_ANNO_CLEAR_HL,       i18n_get(STR_ANNO_CLEAR_HL), 0, NULL);
    menu_add_item(app, ma, IDM_ANNO_CLEAR_ALL,      i18n_get(STR_ANNO_CLEAR_ALL), 0, NULL);
    menu_add_sep(app, ma);
    menu_add_item(app, ma, IDM_ANNO_SAVE_NOTE,      i18n_get(STR_ANNO_SAVE_NOTE), 0, NULL);
    menu_add_item(app, ma, IDM_ANNO_IMPORT_NOTE,    i18n_get(STR_ANNO_IMPORT_NOTE), 0, NULL);
    menu_add_item(app, ma, IDM_ANNO_EXPORT_NOTES,   i18n_get(STR_ANNO_EXPORT_NOTES), 0, NULL);

    menu_add_item(app, mn, IDM_NAV_BACK,         i18n_get(STR_NAV_BACK), 0, NULL);
    menu_add_item(app, mn, IDM_NAV_FORWARD,      i18n_get(STR_NAV_FORWARD), 0, NULL);
    menu_add_sep(app, mn);
    menu_add_item(app, mn, IDM_NAV_TOP,          i18n_get(STR_NAV_TOP), 0, NULL);
    menu_add_item(app, mn, IDM_NAV_BOTTOM,       i18n_get(STR_NAV_BOTTOM), 0, NULL);

    menu_add_item(app, ml, IDM_LANG_ZH_CN,       i18n_get(STR_LANG_ZH_CN), 0, NULL);
    menu_add_item(app, ml, IDM_LANG_ZH_TW,       i18n_get(STR_LANG_ZH_TW), 0, NULL);
    menu_add_item(app, ml, IDM_LANG_EN_US,       i18n_get(STR_LANG_EN_US), 0, NULL);
    menu_add_item(app, ml, IDM_LANG_JA_JP,       i18n_get(STR_LANG_JA_JP), 0, NULL);
    menu_add_sep(app, ml);
    menu_add_item(app, ml, IDM_LANG_LOAD_PACK,   i18n_get(STR_LANG_LOAD_PACK), 0, NULL);
    menu_add_item(app, ml, IDM_LANG_EXPORT_TPL,  i18n_get(STR_LANG_EXPORT_TEMPLATE), 0, NULL);

    menu_add_item(app, mh, IDM_HELP_ABOUT,       i18n_get(STR_HELP_ABOUT), 0, NULL);

    /* Strictly left-aligned single-row themed Win32 menu bar */
    menu_add_item(app, mb, 0, i18n_get(STR_MENU_FILE), 1, mf);
    menu_add_item(app, mb, 0, i18n_get(STR_MENU_EDIT), 1, me);
    menu_add_item(app, mb, 0, i18n_get(STR_MENU_VIEW), 1, mv);
    menu_add_item(app, mb, 0, i18n_get(STR_MENU_ANNO), 1, ma);
    menu_add_item(app, mb, 0, i18n_get(STR_MENU_NAV),  1, mn);
    menu_add_item(app, mb, 0, i18n_get(STR_MENU_LANG), 1, ml);
    menu_add_item(app, mb, 0, i18n_get(STR_MENU_HELP), 1, mh);
    return mb;
}

static void refresh_localized_ui(AppState* app) {
    HMENU old_menu = app->hmenu;
    app->hmenu = create_main_menu(app);
    SetMenu(app->hwnd_main, app->hmenu);
    if (old_menu) DestroyMenu(old_menu);
    apply_menu_theme(app);

    if (app->hwnd_find_prev) SetWindowTextW(app->hwnd_find_prev, i18n_get(STR_FIND_PREV_BTN));
    if (app->hwnd_find_next) SetWindowTextW(app->hwnd_find_next, i18n_get(STR_FIND_NEXT_BTN));

    update_menu_checks(app);
    update_title(app);
    if (app->hwnd_sidebar) InvalidateRect(app->hwnd_sidebar, NULL, FALSE);
    invalidate_doc_full(app);
    RedrawWindow(app->hwnd_main, NULL, NULL, RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
}

/* =========================================================================
 * Scrollbar, Smooth Scrolling & Interactive Sizing Helpers
 * ========================================================================= */
static int is_interactive_sizing(const AppState* app) {
    return (app->in_size_move || app->dragging_split || app->zoom_interactive) ? 1 : 0;
}

static void schedule_save_config(AppState* app) {
    if (!app || !app->config_ready || !app->hwnd_main) return;
    app->config_save_pending = 1;
    SetTimer(app->hwnd_main, TIMER_SAVE_CFG, 500, NULL);
}

static void stop_doc_smooth_scroll(AppState* app) {
    app->scroll_anim_active = 0;
    app->scroll_vel16       = 0;
    app->scroll_pos16       = app->scroll_y << 4;
    app->scroll_target_y    = app->scroll_y;
    if (!app->side_scroll_anim_active && app->hwnd_main) {
        KillTimer(app->hwnd_main, TIMER_SMOOTH_SCROLL);
    }
}

static void stop_side_smooth_scroll(AppState* app) {
    app->side_scroll_anim_active = 0;
    app->side_scroll_vel16       = 0;
    app->side_scroll_pos16       = app->side_scroll_y << 4;
    app->side_scroll_target_y    = app->side_scroll_y;
    if (!app->scroll_anim_active && app->hwnd_main) {
        KillTimer(app->hwnd_main, TIMER_SMOOTH_SCROLL);
    }
}

static int get_doc_max_scroll(const AppState* app) {
    RECT rc;
    int view_h, max_scroll;
    if (!app->hwnd_doc) return 0;
    GetClientRect(app->hwnd_doc, &rc);
    view_h = rc.bottom - rc.top;
    if (view_h < 1) view_h = 1;
    max_scroll = app->layout.total_height - view_h;
    return max_scroll > 0 ? max_scroll : 0;
}

static void apply_doc_scroll_pos(AppState* app, int new_y) {
    if (new_y != app->scroll_y) {
        app->scroll_y = new_y;
        invalidate_doc_scroll(app);
        if (app->show_sidebar && app->hwnd_sidebar) {
            int new_toc = layout_active_toc_index(&app->layout, app->doc, app->scroll_y);
            if (new_toc != app->last_active_toc) {
                app->last_active_toc = new_toc;
                InvalidateRect(app->hwnd_sidebar, NULL, FALSE);
            }
        }
    }
}

static void sync_doc_scrollbar(AppState* app) {
    int max_scroll;
    if (!app->hwnd_doc) return;
    max_scroll = get_doc_max_scroll(app);
    if (app->scroll_y > max_scroll) app->scroll_y = max_scroll;
    if (app->scroll_y < 0) app->scroll_y = 0;
    if (app->scroll_target_y > max_scroll) app->scroll_target_y = max_scroll;
    if (app->scroll_target_y < 0) app->scroll_target_y = 0;
    if (!app->scroll_anim_active) {
        app->scroll_target_y = app->scroll_y;
        app->scroll_pos16    = app->scroll_y << 4;
        app->scroll_vel16    = 0;
    }
}

static void scroll_doc_to(AppState* app, int new_y) {
    int max_scroll;
    if (!app->hwnd_doc) return;
    max_scroll = get_doc_max_scroll(app);
    if (new_y < 0) new_y = 0;
    if (new_y > max_scroll) new_y = max_scroll;
    app->scroll_anim_active = 0;
    app->scroll_vel16       = 0;
    app->scroll_pos16       = new_y << 4;
    app->scroll_target_y    = new_y;
    if (!app->side_scroll_anim_active && app->hwnd_main) {
        KillTimer(app->hwnd_main, TIMER_SMOOTH_SCROLL);
    }
    apply_doc_scroll_pos(app, new_y);
}

static void scroll_doc_smooth_to(AppState* app, int target_y) {
    int max_scroll, diff;
    if (!app->hwnd_doc) return;
    if (!app->smooth_scroll) {
        scroll_doc_to(app, target_y);
        return;
    }
    max_scroll = get_doc_max_scroll(app);
    if (target_y < 0) target_y = 0;
    if (target_y > max_scroll) target_y = max_scroll;
    app->scroll_target_y = target_y;
    diff = target_y - app->scroll_y;
    if (diff == 0 && !app->scroll_anim_active) {
        return;
    }
    if (!app->scroll_anim_active) {
        app->scroll_pos16       = app->scroll_y << 4;
        app->scroll_vel16       = 0;
        app->scroll_anim_active = 1;
        xp_perf_start(&app->scroll_last_qpc);
    }
}

static void scroll_doc_smooth_by(AppState* app, int delta_y) {
    int base = (app->smooth_scroll && app->scroll_anim_active) ? app->scroll_target_y : app->scroll_y;
    scroll_doc_smooth_to(app, base + delta_y);
}

static void scroll_side_smooth_by(AppState* app, int delta_y, int max_s) {
    int base, target, diff;
    if (!app->hwnd_sidebar) return;
    if (!app->smooth_scroll) {
        int ny = app->side_scroll_y + delta_y;
        if (ny < 0) ny = 0;
        if (ny > max_s) ny = max_s;
        stop_side_smooth_scroll(app);
        if (ny != app->side_scroll_y) {
            app->side_scroll_y = ny;
            app->side_scroll_pos16 = ny << 4;
            app->side_scroll_target_y = ny;
            InvalidateRect(app->hwnd_sidebar, NULL, FALSE);
        }
        return;
    }
    base = app->side_scroll_anim_active ? app->side_scroll_target_y : app->side_scroll_y;
    target = base + delta_y;
    if (target < 0) target = 0;
    if (target > max_s) target = max_s;
    app->side_scroll_target_y = target;
    diff = target - app->side_scroll_y;
    if (diff == 0 && !app->side_scroll_anim_active) {
        return;
    }
    if (!app->side_scroll_anim_active) {
        app->side_scroll_pos16       = app->side_scroll_y << 4;
        app->side_scroll_vel16       = 0;
        app->side_scroll_anim_active = 1;
        xp_perf_start(&app->side_scroll_last_qpc);
    }
}

/* Critically damped spring integrator in 1/16-px fixed point (100% Zero-CRT MulDiv,
 * zero overshoot, silky acceleration + deceleration at 60/120/144/165/240 Hz!) */
static int spring_step_16(int* pos16, int* vel16, int target_y, int max_y, int dt_us, int omega) {
    int target16 = target_y << 4;
    int max16 = max_y << 4;
    int x = *pos16 - target16;
    int odt = MulDiv(omega, dt_us, 1000);
    int odt2 = MulDiv(odt, odt, 2000);
    int odt3 = MulDiv(odt2, odt, 3000);
    int denom = 1000 + odt + odt2 + odt3;
    int v_dt = MulDiv(*vel16, dt_us, 1000000);
    int wx_dt = MulDiv(x, odt, 1000);
    int temp = v_dt + wx_dt;
    int new_x = MulDiv(x + temp, 1000, denom);
    int new_v = MulDiv(*vel16 - MulDiv(temp, omega, 1), 1000, denom);
    int abs_nx = new_x < 0 ? -new_x : new_x;
    int abs_nv = new_v < 0 ? -new_v : new_v;

    if (abs_nx < 8 && abs_nv < 192) {
        *pos16 = target16;
        *vel16 = 0;
        return 0; /* settled */
    }
    *pos16 = target16 + new_x;
    *vel16 = new_v;
    if (*pos16 < 0) {
        *pos16 = 0;
        *vel16 = 0;
        return (target_y > 0) ? 1 : 0;
    }
    if (*pos16 > max16) {
        *pos16 = max16;
        *vel16 = 0;
        return (target_y < max_y) ? 1 : 0;
    }
    return 1; /* still moving */
}

static void tick_smooth_scroll(AppState* app) {
    if (app->scroll_anim_active) {
        int dt_us = xp_perf_elapsed_us(&app->scroll_last_qpc);
        int max_scroll = get_doc_max_scroll(app);
        int dx, omega, moving;
        xp_perf_start(&app->scroll_last_qpc);
        if (dt_us < 2000) dt_us = 2000;
        if (dt_us > 33333) dt_us = 33333;
        if (app->scroll_target_y < 0) app->scroll_target_y = 0;
        if (app->scroll_target_y > max_scroll) app->scroll_target_y = max_scroll;
        dx = app->scroll_target_y - app->scroll_y;
        if (dx < 0) dx = -dx;
        omega = (dx > 400) ? 23 : 19;
        moving = spring_step_16(&app->scroll_pos16, &app->scroll_vel16,
                                app->scroll_target_y, max_scroll, dt_us, omega);
        if (!moving) {
            app->scroll_anim_active = 0;
            apply_doc_scroll_pos(app, app->scroll_target_y);
        } else {
            int ny = (app->scroll_pos16 + 8) >> 4;
            if (ny < 0) ny = 0;
            if (ny > max_scroll) ny = max_scroll;
            apply_doc_scroll_pos(app, ny);
        }
    }

    if (app->side_scroll_anim_active && app->hwnd_sidebar) {
        int dt_us = xp_perf_elapsed_us(&app->side_scroll_last_qpc);
        int max_s = app->side_scroll_target_y > app->side_scroll_y ? app->side_scroll_target_y : app->side_scroll_y;
        int moving;
        if (max_s < 100000) max_s = 100000;
        xp_perf_start(&app->side_scroll_last_qpc);
        if (dt_us < 2000) dt_us = 2000;
        if (dt_us > 33333) dt_us = 33333;
        moving = spring_step_16(&app->side_scroll_pos16, &app->side_scroll_vel16,
                                app->side_scroll_target_y, max_s, dt_us, 22);
        if (!moving) {
            app->side_scroll_anim_active = 0;
            if (app->side_scroll_y != app->side_scroll_target_y) {
                app->side_scroll_y = app->side_scroll_target_y;
                InvalidateRect(app->hwnd_sidebar, NULL, FALSE);
            }
        } else {
            int ny = (app->side_scroll_pos16 + 8) >> 4;
            if (ny < 0) ny = 0;
            if (ny != app->side_scroll_y) {
                app->side_scroll_y = ny;
                InvalidateRect(app->hwnd_sidebar, NULL, FALSE);
            }
        }
    }
}

static void update_menu_checks(AppState* app) {
    LangId lid = i18n_get_lang();
    if (!app->hmenu) return;
    CheckMenuItem(app->hmenu, IDM_FILE_AUTORELOAD,  MF_BYCOMMAND | (app->auto_reload ? MF_CHECKED : MF_UNCHECKED));
    EnableMenuItem(app->hmenu, IDM_FILE_SAVE,       MF_BYCOMMAND | (app->is_demo ? MF_GRAYED : MF_ENABLED));
    EnableMenuItem(app->hmenu, IDM_FILE_SAVE_AS,    MF_BYCOMMAND | (app->is_demo ? MF_GRAYED : MF_ENABLED));
    CheckMenuItem(app->hmenu, IDM_EDIT_MODE_READ,   MF_BYCOMMAND | (app->edit_mode == MODE_READ ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_EDIT_MODE_SPLIT,  MF_BYCOMMAND | (app->edit_mode == MODE_SPLIT ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_EDIT_MODE_WRITE,  MF_BYCOMMAND | (app->edit_mode == MODE_EDIT ? MF_CHECKED : MF_UNCHECKED));
    EnableMenuItem(app->hmenu, IDM_EDIT_MODE_SPLIT, MF_BYCOMMAND | (app->is_demo ? MF_GRAYED : MF_ENABLED));
    EnableMenuItem(app->hmenu, IDM_EDIT_MODE_WRITE, MF_BYCOMMAND | (app->is_demo ? MF_GRAYED : MF_ENABLED));
    EnableMenuItem(app->hmenu, IDM_EDIT_CUT,        MF_BYCOMMAND | (app->is_demo ? MF_GRAYED : MF_ENABLED));
    EnableMenuItem(app->hmenu, IDM_EDIT_PASTE,      MF_BYCOMMAND | (app->is_demo ? MF_GRAYED : MF_ENABLED));
    CheckMenuItem(app->hmenu, IDM_VIEW_SIDEBAR,     MF_BYCOMMAND | (app->show_sidebar ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_WIDE,          MF_BYCOMMAND | (app->wide_mode ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_SOURCE,        MF_BYCOMMAND | (app->source_mode ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_SMOOTH_SCROLL, MF_BYCOMMAND | (app->smooth_scroll ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_THEME_LIGHT, MF_BYCOMMAND | (app->theme_id == THEME_LIGHT ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_THEME_DARK,  MF_BYCOMMAND | (app->theme_id == THEME_DARK ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_THEME_SEPIA, MF_BYCOMMAND | (app->theme_id == THEME_SEPIA ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_FONT_BUILTIN_MATH, MF_BYCOMMAND | (app->fc.use_builtin_math ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_FONT_SYSTEM_MATH,  MF_BYCOMMAND | (!app->fc.use_builtin_math ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_LANG_ZH_CN, MF_BYCOMMAND | (lid == LANG_ZH_CN ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_LANG_ZH_TW, MF_BYCOMMAND | (lid == LANG_ZH_TW ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_LANG_EN_US, MF_BYCOMMAND | (lid == LANG_EN_US ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_LANG_JA_JP, MF_BYCOMMAND | (lid == LANG_JA_JP ? MF_CHECKED : MF_UNCHECKED));

    /* Annotation menu checks */
    CheckMenuItem(app->hmenu, IDM_ANNO_TOOL_SELECT,    MF_BYCOMMAND | (app->anno.active_tool == ANNO_TOOL_SELECT ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_TOOL_HIGHLIGHT, MF_BYCOMMAND | (app->anno.active_tool == ANNO_TOOL_HIGHLIGHT ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_TOOL_PEN,       MF_BYCOMMAND | (app->anno.active_tool == ANNO_TOOL_PEN ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_TOOL_MARKER,    MF_BYCOMMAND | (app->anno.active_tool == ANNO_TOOL_MARKER ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_TOOL_ERASER,     MF_BYCOMMAND | (app->anno.active_tool == ANNO_TOOL_ERASER ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_TOOL_EYEDROPPER, MF_BYCOMMAND | (app->anno.active_tool == ANNO_TOOL_EYEDROPPER ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_AUTO_ALIGN,      MF_BYCOMMAND | (app->anno.auto_align ? MF_CHECKED : MF_UNCHECKED));
    EnableMenuItem(app->hmenu, IDM_ANNO_UNDO, MF_BYCOMMAND | (anno_can_undo(&app->anno) ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(app->hmenu, IDM_ANNO_REDO, MF_BYCOMMAND | (anno_can_redo(&app->anno) ? MF_ENABLED : MF_GRAYED));

    CheckMenuItem(app->hmenu, IDM_ANNO_HL_YELLOW, MF_BYCOMMAND | (app->anno.hl_color == RGB(255, 243, 163) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_HL_GREEN,  MF_BYCOMMAND | (app->anno.hl_color == RGB(198, 246, 213) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_HL_BLUE,   MF_BYCOMMAND | (app->anno.hl_color == RGB(190, 227, 248) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_HL_PINK,   MF_BYCOMMAND | (app->anno.hl_color == RGB(254, 215, 226) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_HL_PURPLE, MF_BYCOMMAND | (app->anno.hl_color == RGB(233, 216, 253) ? MF_CHECKED : MF_UNCHECKED));

    CheckMenuItem(app->hmenu, IDM_ANNO_FG_RED,    MF_BYCOMMAND | (app->anno.fg_color == RGB(201, 42, 42) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_FG_BLUE,   MF_BYCOMMAND | (app->anno.fg_color == RGB(24, 100, 171) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_FG_GREEN,  MF_BYCOMMAND | (app->anno.fg_color == RGB(43, 138, 62) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_FG_ORANGE, MF_BYCOMMAND | (app->anno.fg_color == RGB(217, 72, 15) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_FG_PURPLE, MF_BYCOMMAND | (app->anno.fg_color == RGB(134, 46, 156) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_FG_GRAY,   MF_BYCOMMAND | (app->anno.fg_color == RGB(108, 117, 125) ? MF_CHECKED : MF_UNCHECKED));

    CheckMenuItem(app->hmenu, IDM_ANNO_PEN_RED,    MF_BYCOMMAND | (app->anno.pen_color == RGB(224, 49, 49) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_PEN_ORANGE, MF_BYCOMMAND | (app->anno.pen_color == RGB(247, 103, 7) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_PEN_YELLOW, MF_BYCOMMAND | (app->anno.pen_color == RGB(250, 176, 5) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_PEN_GREEN,  MF_BYCOMMAND | (app->anno.pen_color == RGB(47, 158, 68) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_PEN_BLUE,   MF_BYCOMMAND | (app->anno.pen_color == RGB(25, 113, 194) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_PEN_PURPLE, MF_BYCOMMAND | (app->anno.pen_color == RGB(156, 54, 181) ? MF_CHECKED : MF_UNCHECKED));

    CheckMenuItem(app->hmenu, IDM_ANNO_WIDTH_THIN,   MF_BYCOMMAND | (app->anno.pen_width <= 2 ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_WIDTH_MED,    MF_BYCOMMAND | (app->anno.pen_width > 2 && app->anno.pen_width <= 5 ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_WIDTH_THICK,  MF_BYCOMMAND | (app->anno.pen_width > 5 && app->anno.pen_width <= 10 ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_WIDTH_MARKER, MF_BYCOMMAND | (app->anno.pen_width > 10 ? MF_CHECKED : MF_UNCHECKED));

    CheckMenuItem(app->hmenu, IDM_ANNO_BG_GREEN, MF_BYCOMMAND | (app->anno.has_custom_bg && app->anno.custom_bg == RGB(199, 237, 204) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BG_CREAM, MF_BYCOMMAND | (app->anno.has_custom_bg && app->anno.custom_bg == RGB(251, 240, 217) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BG_GRAY,  MF_BYCOMMAND | (app->anno.has_custom_bg && app->anno.custom_bg == RGB(236, 239, 241) ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BG_NAVY,  MF_BYCOMMAND | (app->anno.has_custom_bg && app->anno.custom_bg == RGB(22, 32, 42) ? MF_CHECKED : MF_UNCHECKED));

    EnableMenuItem(app->hmenu, IDM_ANNO_BG_IMG_CLEAR, MF_BYCOMMAND | (app->anno.has_bg_img ? MF_ENABLED : MF_GRAYED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BGFIT_COVER,   MF_BYCOMMAND | (app->anno.bg_img_fit == ANNO_BGFIT_COVER ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BGFIT_CONTAIN, MF_BYCOMMAND | (app->anno.bg_img_fit == ANNO_BGFIT_CONTAIN ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BGFIT_STRETCH, MF_BYCOMMAND | (app->anno.bg_img_fit == ANNO_BGFIT_STRETCH ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BGFIT_TILE,    MF_BYCOMMAND | (app->anno.bg_img_fit == ANNO_BGFIT_TILE ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BGFIT_CENTER,  MF_BYCOMMAND | (app->anno.bg_img_fit == ANNO_BGFIT_CENTER ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BG_AUTO_PROC,  MF_BYCOMMAND | (app->anno.bg_img_auto ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BG_OP_20,      MF_BYCOMMAND | (app->anno.bg_img_opacity == 20 ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BG_OP_35,      MF_BYCOMMAND | (app->anno.bg_img_opacity == 35 ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BG_OP_55,      MF_BYCOMMAND | (app->anno.bg_img_opacity == 55 ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BG_OP_80,      MF_BYCOMMAND | (app->anno.bg_img_opacity == 80 ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_ANNO_BG_OP_100,     MF_BYCOMMAND | (app->anno.bg_img_opacity == 100 ? MF_CHECKED : MF_UNCHECKED));
}

static void update_title(AppState* app) {
    WCHAR title[MAX_PATH + 96];
    title[0] = 0;
    if (app->is_dirty) xp_wcscat_s(title, MAX_PATH + 96, L"* ");

    if (app->is_demo) {
        xp_wcscat_s(title, MAX_PATH + 96, i18n_get(STR_SHOWCASE_TITLE));
        xp_wcscat_s(title, MAX_PATH + 96, L" [");
        xp_wcscat_s(title, MAX_PATH + 96, i18n_get(STR_STAT_READONLY));
        xp_wcscat_s(title, MAX_PATH + 96, L"]");
    } else if (!app->file_path[0]) {
        xp_wcscat_s(title, MAX_PATH + 96, i18n_get(STR_UNTITLED));
        xp_wcscat_s(title, MAX_PATH + 96, L" - ");
        xp_wcscat_s(title, MAX_PATH + 96, i18n_get(STR_APP_NAME));
    } else {
        const WCHAR* name = app->file_path;
        const WCHAR* p = app->file_path;
        while (*p) {
            if (*p == L'\\' || *p == L'/') name = p + 1;
            p++;
        }
        xp_wcscat_s(title, MAX_PATH + 96, name);
        if (app->source_mode) {
            xp_wcscat_s(title, MAX_PATH + 96, L" ");
            xp_wcscat_s(title, MAX_PATH + 96, i18n_get(STR_STAT_SOURCE_TAG));
        }
        xp_wcscat_s(title, MAX_PATH + 96, L" - ");
        xp_wcscat_s(title, MAX_PATH + 96, i18n_get(STR_APP_NAME));
    }
    SetWindowTextW(app->hwnd_main, title);
}

static void update_find_count_label(AppState* app) {
    WCHAR buf[64], n1[16], n2[16];
    if (!app->hwnd_find_count) return;
    if (app->find_query[0] == 0) {
        SetWindowTextW(app->hwnd_find_count, L"");
        return;
    }
    if (app->match_count == 0) {
        SetWindowTextW(app->hwnd_find_count, L"0 / 0");
    } else {
        xp_int_to_wstr(app->cur_match + 1, n1, 16);
        xp_int_to_wstr(app->match_count, n2, 16);
        xp_wcscpy_s(buf, 64, n1);
        xp_wcscat_s(buf, 64, L" / ");
        xp_wcscat_s(buf, 64, n2);
        SetWindowTextW(app->hwnd_find_count, buf);
    }
}

static void run_find_query(AppState* app, int jump_to_first) {
    xp_free(app->matches);
    app->matches = NULL;
    app->match_count = 0;
    app->cur_match = -1;

    if (app->find_query[0] != 0) {
        layout_find_all(&app->layout, app->find_query, xp_wcslen(app->find_query),
                        &app->matches, &app->match_count);
        if (app->match_count > 0) {
            int i;
            app->cur_match = 0;
            for (i = 0; i < app->match_count; i++) {
                if (app->matches[i].doc_y >= app->scroll_y) {
                    app->cur_match = i;
                    break;
                }
            }
            if (jump_to_first) {
                scroll_doc_to(app, app->matches[app->cur_match].doc_y - 80);
            }
        }
    }
    update_find_count_label(app);
    invalidate_doc_full(app);
}

static void find_step(AppState* app, int delta) {
    if (app->match_count <= 0) return;
    app->cur_match += delta;
    if (app->cur_match >= app->match_count) app->cur_match = 0;
    if (app->cur_match < 0) app->cur_match = app->match_count - 1;
    update_find_count_label(app);
    scroll_doc_smooth_to(app, app->matches[app->cur_match].doc_y - 80);
    invalidate_doc_full(app);
}

static void relayout_document(AppState* app, int force) {
    RECT rc;
    int view_w, sb_w, new_cx = 0, new_cw = 0;
    if (!app->hwnd_doc || !app->doc) return;
    GetClientRect(app->hwnd_doc, &rc);
    sb_w = get_doc_scrollbar_w(app);
    view_w = (rc.right - rc.left) - sb_w;
    if (view_w < 100) view_w = 100;

    if (!force && app->layout_valid && app->wide_mode == app->layout_wide_mode) {
        if (view_w == app->layout.viewport_w) {
            /* Height-only resize: layout geometry is 100% unchanged! */
            sync_doc_scrollbar(app);
            invalidate_doc_full(app);
            InvalidateRect(app->hwnd_main, NULL, FALSE);
            return;
        }
        layout_compute_metrics(&app->fc, view_w, app->wide_mode, &new_cx, &new_cw);
        if (new_cw == app->layout.content_w) {
            /* Horizontal centering shift only (e.g. normal reading width on wide monitor):
             * < 0.1ms integer X shift, zero GDI, zero text re-wrap! */
            layout_shift_x(&app->layout, view_w, new_cx);
            sync_doc_scrollbar(app);
            invalidate_doc_full(app);
            InvalidateRect(app->hwnd_main, NULL, FALSE);
            return;
        }
        /* Live resize / splitter drag where content_w actually changes: throttle heavy relayouts */
        if (app->in_size_move || app->dragging_split) {
            DWORD now = GetTickCount();
            DWORD min_iv = (app->layout.layout_us > 15000) ? 75u
                         : ((app->layout.layout_us > 5000) ? 45u : 20u);
            if ((DWORD)(now - app->last_relayout_tick) < min_iv) {
                app->relayout_pending = 1;
                if (app->hwnd_main) SetTimer(app->hwnd_main, TIMER_RELAYOUT, min_iv, NULL);
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
                return;
            }
        }
    }

    if (force || !app->layout_valid || view_w != app->layout.viewport_w ||
        app->wide_mode != app->layout_wide_mode) {
        HDC hdc = GetDC(app->hwnd_doc);
        if (hdc) {
            diagram_set_default_theme(theme_get(app->theme_id));
            layout_build(&app->layout, app->doc, hdc, &app->fc, view_w, app->wide_mode);
            ReleaseDC(app->hwnd_doc, hdc);
        }
        app->layout_valid       = 1;
        app->layout_wide_mode   = app->wide_mode;
        app->layout_zoom_pct    = app->zoom_pct;
        app->relayout_pending   = 0;
        app->last_relayout_tick = GetTickCount();
        if (app->doc_text_dirty && app->layout.flat_text.data && app->layout.flat_text.len > 0) {
            anno_relocate_anchors(&app->anno, app->layout.flat_text.data, app->layout.flat_text.len);
            app->doc_text_dirty = 0;
        }
        app->last_active_toc  = layout_active_toc_index(&app->layout, app->doc, app->scroll_y);
        if (app->show_find && app->find_query[0] && !is_interactive_sizing(app)) {
            run_find_query(app, 0);
        }
        if (app->hwnd_sidebar) InvalidateRect(app->hwnd_sidebar, NULL, FALSE);
    }
    sync_doc_scrollbar(app);
    invalidate_doc_full(app);
    InvalidateRect(app->hwnd_main, NULL, FALSE);
}

static void finish_interactive_resize(AppState* app) {
    if (!app->hwnd_main) return;
    KillTimer(app->hwnd_main, TIMER_RELAYOUT);
    KillTimer(app->hwnd_main, TIMER_SETTLE);
    app->zoom_interactive = 0;
    if (app->editor_font_dirty) {
        recreate_editor_font(app);
    }
    if (app->relayout_pending) {
        app->relayout_pending = 0;
        relayout_document(app, 0);
    } else {
        if (app->show_find && app->find_query[0]) {
            run_find_query(app, 0);
        }
        /* Trigger one crisp non-interactive paint (HALFTONE bg/images + crisp GDI+ diagrams) */
        invalidate_doc_full(app);
        InvalidateRect(app->hwnd_main, NULL, FALSE);
    }
}

static void arrange_children(AppState* app) {
    RECT rc;
    int w, h, status_h, body_y, body_h;
    int side_w, split_w, work_x, work_w;
    int find_h = 0, pane_y, pane_h;
    HDWP hdwp;

    if (!app->hwnd_main) return;
    GetClientRect(app->hwnd_main, &rc);
    w = rc.right - rc.left;
    h = rc.bottom - rc.top;
    status_h = get_status_h(app);
    body_y = 0;
    body_h = h - status_h;
    if (body_h < 0) body_h = 0;

    if (app->show_sidebar) {
        side_w = app->sidebar_w;
        if (side_w < MulDiv(140, app->dpi, 96)) side_w = MulDiv(140, app->dpi, 96);
        if (side_w > w / 2) side_w = w / 2;
        split_w = get_splitter_w(app);
        work_x = side_w + split_w;
    } else {
        /* Slim collapsed sidebar rail with 1-click expand button */
        side_w = get_rail_w(app);
        split_w = 0;
        work_x = side_w;
    }
    work_w = w - work_x;
    if (work_w < 0) work_w = 0;

    if (app->show_find && app->edit_mode != MODE_EDIT) {
        find_h = get_find_h(app);
    }
    pane_y = body_y + find_h;
    pane_h = body_h - find_h;
    if (pane_h < 0) pane_h = 0;

    /* Batch all child window moves into a single atomic DeferWindowPos commit */
    hdwp = BeginDeferWindowPos(4);
    if (app->hwnd_sidebar) {
        UINT fl = SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW;
        if (hdwp) hdwp = DeferWindowPos(hdwp, app->hwnd_sidebar, NULL, 0, body_y, side_w, body_h, fl);
        else SetWindowPos(app->hwnd_sidebar, NULL, 0, body_y, side_w, body_h, fl);
    }

    if (app->edit_mode == MODE_READ) {
        app->ed_split_x = -1;
        if (app->hwnd_editor) {
            UINT fl = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_HIDEWINDOW;
            if (hdwp) hdwp = DeferWindowPos(hdwp, app->hwnd_editor, NULL, 0, 0, 0, 0, fl);
            else ShowWindow(app->hwnd_editor, SW_HIDE);
        }
        if (app->hwnd_doc) {
            UINT fl = SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW;
            if (hdwp) hdwp = DeferWindowPos(hdwp, app->hwnd_doc, NULL, work_x, pane_y, work_w, pane_h, fl);
            else SetWindowPos(app->hwnd_doc, NULL, work_x, pane_y, work_w, pane_h, fl);
        }
        if (app->hwnd_find) {
            UINT fl = SWP_NOZORDER | SWP_NOACTIVATE | (app->show_find ? SWP_SHOWWINDOW : (SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE));
            if (hdwp) hdwp = DeferWindowPos(hdwp, app->hwnd_find, NULL, work_x, body_y, work_w, find_h, fl);
            else SetWindowPos(app->hwnd_find, NULL, work_x, body_y, work_w, find_h, fl);
        }
    } else if (app->edit_mode == MODE_EDIT) {
        app->ed_split_x = -1;
        if (app->hwnd_find) {
            UINT fl = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_HIDEWINDOW;
            if (hdwp) hdwp = DeferWindowPos(hdwp, app->hwnd_find, NULL, 0, 0, 0, 0, fl);
            else ShowWindow(app->hwnd_find, SW_HIDE);
        }
        if (app->hwnd_doc) {
            UINT fl = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_HIDEWINDOW;
            if (hdwp) hdwp = DeferWindowPos(hdwp, app->hwnd_doc, NULL, 0, 0, 0, 0, fl);
            else ShowWindow(app->hwnd_doc, SW_HIDE);
        }
        if (app->hwnd_editor) {
            UINT fl = SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW;
            if (hdwp) hdwp = DeferWindowPos(hdwp, app->hwnd_editor, NULL, work_x, body_y, work_w, body_h, fl);
            else SetWindowPos(app->hwnd_editor, NULL, work_x, body_y, work_w, body_h, fl);
        }
    } else {
        int sw = get_splitter_w(app);
        int ed_w = MulDiv(work_w - sw, app->edit_split_pct, 100);
        int doc_x, doc_w;
        if (ed_w < 120) ed_w = 120;
        if (ed_w > work_w - sw - 120) ed_w = work_w - sw - 120;
        if (ed_w < 0) ed_w = 0;
        app->ed_split_x = work_x + ed_w;
        doc_x = app->ed_split_x + sw;
        doc_w = w - doc_x;
        if (doc_w < 0) doc_w = 0;

        if (app->hwnd_editor) {
            UINT fl = SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW;
            if (hdwp) hdwp = DeferWindowPos(hdwp, app->hwnd_editor, NULL, work_x, body_y, ed_w, body_h, fl);
            else SetWindowPos(app->hwnd_editor, NULL, work_x, body_y, ed_w, body_h, fl);
        }
        if (app->hwnd_find) {
            UINT fl = SWP_NOZORDER | SWP_NOACTIVATE | (app->show_find ? SWP_SHOWWINDOW : (SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE));
            if (hdwp) hdwp = DeferWindowPos(hdwp, app->hwnd_find, NULL, doc_x, body_y, doc_w, find_h, fl);
            else SetWindowPos(app->hwnd_find, NULL, doc_x, body_y, doc_w, find_h, fl);
        }
        if (app->hwnd_doc) {
            UINT fl = SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW;
            if (hdwp) hdwp = DeferWindowPos(hdwp, app->hwnd_doc, NULL, doc_x, pane_y, doc_w, pane_h, fl);
            else SetWindowPos(app->hwnd_doc, NULL, doc_x, pane_y, doc_w, pane_h, fl);
        }
    }
    if (hdwp) EndDeferWindowPos(hdwp);

    /* Arrange Find Bar child controls inside hwnd_find */
    if (app->show_find && app->hwnd_find && IsWindowVisible(app->hwnd_find)) {
        RECT frc;
        int fw, pad, btn_w, close_w, cnt_w, edit_w, ch, cx;
        GetClientRect(app->hwnd_find, &frc);
        fw      = frc.right - frc.left;
        pad     = MulDiv(5, app->dpi, 96);
        btn_w   = MulDiv(58, app->dpi, 96);
        close_w = MulDiv(28, app->dpi, 96);
        cnt_w   = MulDiv(66, app->dpi, 96);
        edit_w  = fw - pad * 6 - btn_w * 2 - close_w - cnt_w;
        ch      = find_h - pad * 2;
        cx      = pad;
        if (edit_w < 60) edit_w = 60;
        MoveWindow(app->hwnd_find_edit,  cx, pad, edit_w, ch, TRUE); cx += edit_w + pad;
        MoveWindow(app->hwnd_find_count, cx, pad + 2, cnt_w, ch - 2, TRUE); cx += cnt_w + pad;
        MoveWindow(app->hwnd_find_prev,  cx, pad, btn_w, ch, TRUE); cx += btn_w + pad;
        MoveWindow(app->hwnd_find_next,  cx, pad, btn_w, ch, TRUE); cx += btn_w + pad;
        MoveWindow(app->hwnd_find_close, cx, pad, close_w, ch, TRUE);
    }

    relayout_document(app, 0);
}

/* =========================================================================
 * Editor <-> Buffer Synchronization & File Save/New/Open
 * ========================================================================= */
static void sync_editor_from_buffer(AppState* app) {
    size_t wlen = 0, i, extra = 0, out_n = 0;
    WCHAR* wide;
    WCHAR* out;
    if (!app->hwnd_editor) return;

    wide = xp_utf8_to_wide(app->raw_utf8 ? app->raw_utf8 : "", app->raw_len, &wlen);
    if (!wide) return;
    /* Single pre-scan + exact one-shot allocation for LF -> CRLF normalization */
    for (i = 0; i < wlen; i++) {
        if (wide[i] == L'\r') {
            if (!(i + 1 < wlen && wide[i + 1] == L'\n')) extra++;
        } else if (wide[i] == L'\n') {
            if (i == 0 || wide[i - 1] != L'\r') extra++;
        }
    }
    if (extra == 0) {
        out = wide;
    } else {
        out = (WCHAR*)xp_malloc((wlen + extra + 1) * sizeof(WCHAR));
        if (out) {
            for (i = 0; i < wlen; i++) {
                WCHAR c = wide[i];
                if (c == L'\r') {
                    out[out_n++] = L'\r';
                    if (i + 1 < wlen && wide[i + 1] == L'\n') {
                        out[out_n++] = L'\n';
                        i++;
                    } else {
                        out[out_n++] = L'\n';
                    }
                } else if (c == L'\n') {
                    out[out_n++] = L'\r';
                    out[out_n++] = L'\n';
                } else {
                    out[out_n++] = c;
                }
            }
            out[out_n] = 0;
        }
        xp_free(wide);
        if (!out) return;
    }

    app->syncing_editor = 1;
    SetWindowTextW(app->hwnd_editor, out);
    SendMessageW(app->hwnd_editor, EM_SETMODIFY, FALSE, 0);
    app->syncing_editor = 0;
    xp_free(out);
}

static int sync_buffer_from_editor(AppState* app) {
    int wlen, i;
    size_t out_n = 0, ulen = 0;
    WCHAR* wbuf;
    char* u8;

    if (!app->hwnd_editor || app->is_demo) return 0;
    wlen = GetWindowTextLengthW(app->hwnd_editor);
    wbuf = (WCHAR*)xp_malloc(((size_t)wlen + 2) * sizeof(WCHAR));
    if (!wbuf) return 0;
    GetWindowTextW(app->hwnd_editor, wbuf, wlen + 1);

    /* In-place CRLF -> LF compaction (zero secondary buffer or per-char realloc!) */
    for (i = 0; i < wlen; i++) {
        if (wbuf[i] == L'\r' && i + 1 < wlen && wbuf[i + 1] == L'\n') continue;
        wbuf[out_n++] = wbuf[i];
    }
    wbuf[out_n] = 0;

    u8 = xp_wide_to_utf8(wbuf, out_n, &ulen);
    xp_free(wbuf);
    if (!u8) return 0;

    xp_free(app->raw_utf8);
    app->raw_utf8 = u8;
    app->raw_len  = ulen;
    return 1;
}

static void record_file_stamp(AppState* app) {
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!app->is_demo && app->file_path[0] &&
        GetFileAttributesExW(app->file_path, GetFileExInfoStandard, &fad)) {
        app->file_mtime   = fad.ftLastWriteTime;
        app->file_size_lo = fad.nFileSizeLow;
    } else {
        app->file_mtime.dwLowDateTime = 0;
        app->file_mtime.dwHighDateTime = 0;
        app->file_size_lo = 0;
    }
}

static int save_current_file(AppState* app, int force_dialog) {
    WCHAR target[MAX_PATH];
    if (app->is_demo) {
        MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_DEMO_NO_SAVE),
                    i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
        return 0;
    }
    if (app->edit_mode != MODE_READ) {
        if (!sync_buffer_from_editor(app)) {
            MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_SAVE_FAIL),
                        i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
            return 0;
        }
    }
    target[0] = 0;
    if (!force_dialog && !app->is_demo && app->file_path[0]) {
        xp_wcscpy_s(target, MAX_PATH, app->file_path);
    } else {
        OPENFILENAMEW ofn;
        memset(&ofn, 0, sizeof(ofn));
        if (!app->is_demo && app->file_path[0]) xp_wcscpy_s(target, MAX_PATH, app->file_path);
        else xp_wcscpy_s(target, MAX_PATH, i18n_get(STR_UNTITLED));
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner   = app->hwnd_main;
        ofn.lpstrFilter = L"Markdown Files (*.md;*.markdown)\0*.md;*.markdown\0Text Files (*.txt)\0*.txt\0All Files (*.*)\0*.*\0\0";
        ofn.lpstrFile   = target;
        ofn.nMaxFile    = MAX_PATH;
        ofn.lpstrDefExt = L"md";
        ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
        if (!GetSaveFileNameW(&ofn)) return 0;
    }

    if (!xp_write_file_encoded(target, app->raw_utf8 ? app->raw_utf8 : "", app->raw_len,
                               app->encoding, app->has_crlf)) {
        WCHAR msg[MAX_PATH + 64];
        xp_wcscpy_s(msg, MAX_PATH + 64, i18n_get(STR_MSG_SAVE_FAIL));
        xp_wcscat_s(msg, MAX_PATH + 64, target);
        MessageBoxW(app->hwnd_main, msg, i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
        return 0;
    }

    xp_wcscpy_s(app->file_path, MAX_PATH, target);
    app->is_demo  = 0;
    app->is_dirty = 0;
    if (app->hwnd_editor) SendMessageW(app->hwnd_editor, EM_SETMODIFY, FALSE, 0);
    record_file_stamp(app);
    /* Update bound document hash without modifying .md or wiping live annotations */
    anno_bind_document(&app->anno, app->raw_utf8, app->raw_len, target, 0);
    update_title(app);
    InvalidateRect(app->hwnd_main, NULL, FALSE);
    save_app_config(app);
    return 1;
}

/* Returns 1 to proceed, 0 to cancel. Independently guards unsaved Markdown edits AND unsaved .mdnote annotations! */
static int confirm_discard_unsaved(AppState* app) {
    int res;
    if (!app->is_demo && app->is_dirty) {
        res = MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_UNSAVED_PROMPT),
                          i18n_get(STR_APP_NAME), MB_ICONQUESTION | MB_YESNOCANCEL);
        if (res == IDCANCEL) return 0;
        if (res == IDYES && !save_current_file(app, 0)) return 0;
    }
    if (anno_has_unsaved(&app->anno)) {
        res = MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_UNSAVED_ANNO_PROMPT),
                          i18n_get(STR_APP_NAME), MB_ICONQUESTION | MB_YESNOCANCEL);
        if (res == IDCANCEL) return 0;
        if (res == IDYES && !save_mdnote_dialog(app)) return 0;
    }
    return 1;
}

static void push_history(AppState* app) {
    if (app->hist_pos >= 0 && app->hist_pos < app->hist_count) {
        app->hist_count = app->hist_pos + 1;
    }
    if (app->hist_count >= HISTORY_MAX) {
        memmove(&app->history[0], &app->history[1], (HISTORY_MAX - 1) * sizeof(HistoryEntry));
        app->hist_count = HISTORY_MAX - 1;
    }
    xp_wcscpy_s(app->history[app->hist_count].path, MAX_PATH, app->file_path);
    app->history[app->hist_count].is_demo  = app->is_demo;
    app->history[app->hist_count].scroll_y = app->scroll_y;
    app->hist_pos = app->hist_count;
    app->hist_count++;
}

static void parse_current_buffer(AppState* app, int keep_scroll) {
    WCHAR dir[MAX_PATH];
    int old_scroll = keep_scroll ? app->scroll_y : 0;

    if (app->is_demo || !app->file_path[0]) dir[0] = 0;
    else xp_path_dirname(app->file_path, dir, MAX_PATH);

    render_img_cache_clear();
    if (!keep_scroll) {
        render_cleanup_resources();
        math_cache_clear();
    }
    md_doc_free(app->doc);
    if (app->source_mode) {
        app->doc = md_doc_parse_raw_source(app->raw_utf8, app->raw_len, dir);
    } else {
        app->doc = md_doc_parse(app->raw_utf8, app->raw_len, dir);
    }
    if (app->doc) {
        ensure_toc_collapsed_cap(app, app->doc->toc_count);
        if (!keep_scroll && app->toc_collapsed && app->toc_collapsed_cap > 0) {
            memset(app->toc_collapsed, 0, app->toc_collapsed_cap);
        }
    }

    app->has_selection = 0;
    app->selecting = 0;
    app->hover_link_idx = -1;
    app->hover_copy_blk = -1;
    app->copied_blk = -1;
    app->hover_diag_blk = -1;
    app->hover_diag_btn = DIAG_BTN_NONE;
    if (!keep_scroll) {
        app->side_scroll_y = 0;
        app->side_scroll_target_y = 0;
        app->side_scroll_anim_active = 0;
    }
    app->scroll_y = old_scroll;
    app->scroll_target_y = old_scroll;
    app->scroll_anim_active = 0;
    app->doc_text_dirty = 1;

    anno_bind_document(&app->anno, app->raw_utf8, app->raw_len,
                       app->is_demo ? L"demo.md" : (app->file_path[0] ? app->file_path : i18n_get(STR_UNTITLED)),
                       0);
    if (!app->anno.has_bg_img) {
        render_bg_cache_free(&app->bg_cache);
    }
    update_title(app);
    relayout_document(app, 1);
    scroll_doc_to(app, old_scroll);
}

static int new_document(AppState* app) {
    if (!confirm_discard_unsaved(app)) return 0;
    push_history(app);
    xp_free(app->raw_utf8);
    app->raw_utf8 = xp_strdup_n("# New Document\n\n", 16);
    app->raw_len  = 16;
    app->file_path[0] = 0;
    app->is_demo  = 0;
    app->is_dirty = 0;
    app->encoding = XP_ENC_UTF8;
    app->has_crlf = 0;
    if (app->hwnd_editor) SendMessageW(app->hwnd_editor, EM_SETREADONLY, FALSE, 0);
    anno_bind_document(&app->anno, app->raw_utf8, app->raw_len, i18n_get(STR_UNTITLED), 1);
    record_file_stamp(app);
    sync_editor_from_buffer(app);
    if (app->edit_mode == MODE_READ) app->edit_mode = MODE_SPLIT;
    parse_current_buffer(app, 0);
    arrange_children(app);
    if (app->hwnd_editor) SetFocus(app->hwnd_editor);
    return 1;
}

static int load_demo(AppState* app, int record_hist) {
    int was_editing;
    if (record_hist && !confirm_discard_unsaved(app)) return 0;
    if (record_hist) push_history(app);
    KillTimer(app->hwnd_main, TIMER_PREVIEW);
    xp_free(app->raw_utf8);
    app->raw_len  = xp_strlen(DEMO_MARKDOWN_UTF8);
    app->raw_utf8 = xp_strdup_n(DEMO_MARKDOWN_UTF8, app->raw_len);
    app->file_path[0] = 0;
    app->is_demo  = 1;
    app->is_dirty = 0;
    app->encoding = XP_ENC_UTF8;
    app->has_crlf = 0;
    was_editing = (app->edit_mode != MODE_READ);
    app->edit_mode = MODE_READ;
    if (app->hwnd_editor) SendMessageW(app->hwnd_editor, EM_SETREADONLY, TRUE, 0);
    anno_bind_document(&app->anno, app->raw_utf8, app->raw_len, L"demo.md", 1);
    record_file_stamp(app);
    sync_editor_from_buffer(app);
    parse_current_buffer(app, 0);
    if (was_editing) arrange_children(app);
    if (app->hwnd_doc) SetFocus(app->hwnd_doc);
    save_app_config(app);
    return 1;
}

static int load_file(AppState* app, const WCHAR* path, int keep_scroll, int record_hist) {
    size_t len = 0;
    XpEncoding enc = XP_ENC_UTF8;
    char* data;
    int switching_doc;

    if (!path || !path[0]) return 0;
    if (record_hist && !confirm_discard_unsaved(app)) return 0;

    data = xp_read_file_as_utf8(path, &len, &enc);
    if (!data) {
        WCHAR msg[MAX_PATH + 64];
        xp_wcscpy_s(msg, MAX_PATH + 64, i18n_get(STR_MSG_OPEN_FAIL));
        xp_wcscat_s(msg, MAX_PATH + 64, path);
        MessageBoxW(app->hwnd_main, msg, i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
        return 0;
    }

    switching_doc = (!keep_scroll || app->is_demo || xp_wcsicmp(path, app->file_path) != 0);
    if (record_hist) push_history(app);
    xp_free(app->raw_utf8);
    app->raw_utf8 = data;
    app->raw_len  = len;
    app->encoding = enc;
    app->has_crlf = xp_detect_crlf(data, len);
    app->is_demo  = 0;
    app->is_dirty = 0;
    xp_wcscpy_s(app->file_path, MAX_PATH, path);
    if (app->hwnd_editor) SendMessageW(app->hwnd_editor, EM_SETREADONLY, FALSE, 0);
    anno_bind_document(&app->anno, app->raw_utf8, app->raw_len, path, switching_doc);
    record_file_stamp(app);
    /* Lazy editor sync: skip pushing huge buffers into hidden Win32 EDIT control while in Read Mode */
    if (app->edit_mode != MODE_READ) {
        sync_editor_from_buffer(app);
    }
    parse_current_buffer(app, keep_scroll);
    save_app_config(app);
    return 1;
}

static void set_edit_mode(AppState* app, EditMode mode) {
    if (app->is_demo && mode != MODE_READ) {
        MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_DEMO_READONLY),
                    i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
        return;
    }
    if (app->edit_mode == mode) return;
    if (app->edit_mode != MODE_READ && mode == MODE_READ) {
        KillTimer(app->hwnd_main, TIMER_PREVIEW);
        sync_buffer_from_editor(app);
        parse_current_buffer(app, 1);
    } else if (app->edit_mode == MODE_EDIT && mode == MODE_SPLIT) {
        KillTimer(app->hwnd_main, TIMER_PREVIEW);
        sync_buffer_from_editor(app);
        parse_current_buffer(app, 1);
    } else if (app->edit_mode == MODE_READ && mode != MODE_READ) {
        sync_editor_from_buffer(app);
    }
    app->edit_mode = mode;
    update_menu_checks(app);
    arrange_children(app);
    if (mode != MODE_READ && app->hwnd_editor) SetFocus(app->hwnd_editor);
    else if (app->hwnd_doc) SetFocus(app->hwnd_doc);
}

static void navigate_history(AppState* app, int delta) {
    int target;
    if (app->hist_count <= 0) return;
    if (delta < 0) {
        if (app->hist_pos < 0) return;
        target = app->hist_pos;
        if (app->hist_pos + 1 >= app->hist_count && app->hist_count < HISTORY_MAX) {
            xp_wcscpy_s(app->history[app->hist_count].path, MAX_PATH, app->file_path);
            app->history[app->hist_count].is_demo  = app->is_demo;
            app->history[app->hist_count].scroll_y = app->scroll_y;
            app->hist_count++;
        }
        app->hist_pos--;
    } else {
        if (app->hist_pos + 2 >= app->hist_count) return;
        app->hist_pos++;
        target = app->hist_pos + 1;
    }
    if (target >= 0 && target < app->hist_count) {
        HistoryEntry he = app->history[target];
        if (he.is_demo) {
            if (!app->is_demo) load_demo(app, 0);
        } else if (he.path[0] && xp_wcsicmp(he.path, app->file_path) != 0) {
            load_file(app, he.path, 0, 0);
        }
        scroll_doc_to(app, he.scroll_y);
    }
}

static void open_file_dialog(AppState* app) {
    OPENFILENAMEW ofn;
    WCHAR buf[MAX_PATH];
    memset(&ofn, 0, sizeof(ofn));
    buf[0] = 0;
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = app->hwnd_main;
    ofn.lpstrFilter = L"Markdown Files (*.md;*.markdown;*.mdown;*.mkd)\0*.md;*.markdown;*.mdown;*.mkd\0Text Files (*.txt)\0*.txt\0All Files (*.*)\0*.*\0\0";
    ofn.lpstrFile   = buf;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (GetOpenFileNameW(&ofn)) {
        load_file(app, buf, 0, 1);
    }
}

static void export_html_dialog(AppState* app) {
    OPENFILENAMEW ofn;
    WCHAR buf[MAX_PATH];
    size_t hlen = 0;
    char* html;

    if (!app->doc) return;
    memset(&ofn, 0, sizeof(ofn));
    xp_wcscpy_s(buf, MAX_PATH, L"export.html");
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = app->hwnd_main;
    ofn.lpstrFilter = L"HTML Files (*.html;*.htm)\0*.html;*.htm\0All Files (*.*)\0*.*\0\0";
    ofn.lpstrFile   = buf;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = L"html";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (GetSaveFileNameW(&ofn)) {
        html = md_doc_export_html(app->doc, app->file_path[0] ? app->file_path : i18n_get(STR_APP_NAME),
                                  (int)app->theme_id, &hlen);
        if (html) {
            if (xp_write_file_atomic(buf, html, hlen)) {
                MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_HTML_OK), i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
            } else {
                MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_HTML_FAIL), i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
            }
            xp_free(html);
        }
    }
}

static void load_lang_pack_dialog(AppState* app) {
    OPENFILENAMEW ofn;
    WCHAR buf[MAX_PATH];
    memset(&ofn, 0, sizeof(ofn));
    buf[0] = 0;
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = app->hwnd_main;
    ofn.lpstrFilter = L"Language Pack (*.lang;*.ini)\0*.lang;*.ini\0All Files (*.*)\0*.*\0\0";
    ofn.lpstrFile   = buf;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        if (i18n_load_file(buf) > 0) {
            xp_wcscpy_s(app->custom_lang_path, MAX_PATH, buf);
            refresh_localized_ui(app);
            save_app_config(app);
            MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_LANG_LOADED), i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
        } else {
            MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_LANG_FAIL), i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
        }
    }
}

static void export_lang_template_dialog(AppState* app) {
    OPENFILENAMEW ofn;
    WCHAR buf[MAX_PATH];
    memset(&ofn, 0, sizeof(ofn));
    xp_wcscpy_s(buf, MAX_PATH, L"custom.lang");
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = app->hwnd_main;
    ofn.lpstrFilter = L"Language Pack (*.lang)\0*.lang\0All Files (*.*)\0*.*\0\0";
    ofn.lpstrFile   = buf;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = L"lang";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (GetSaveFileNameW(&ofn)) {
        if (i18n_export_template(buf)) {
            MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_LANG_EXPORTED), i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
        }
    }
}

static void get_doc_theme(const AppState* app, Theme* out);

static void diag_open_viewer_block(AppState* app, uint32_t blk_idx) {
    Theme doc_th;
    const DocBlock* db;
    const WCHAR* lang_s;
    const WCHAR* src_s;
    if (!app->doc || blk_idx >= app->doc->block_count) return;
    db = &app->doc->blocks[blk_idx];
    if (db->type != BLK_DIAGRAM) return;
    lang_s = db->extra_len > 0 ? (app->doc->pool.data + db->extra_off) : L"mermaid";
    src_s  = db->diag_src_len > 0 ? (app->doc->pool.data + db->diag_src_off) : L"";
    get_doc_theme(app, &doc_th);
    viewer_open_diagram(app->hwnd_main, app->hinst, lang_s, db->extra_len, src_s, db->diag_src_len, &doc_th, app->dpi);
}

static void diag_copy_image_block(AppState* app, uint32_t blk_idx) {
    Theme doc_th;
    DiagTheme dth;
    const DocBlock* db;
    const WCHAR* lang_s;
    const WCHAR* src_s;
    HDC hdc;
    const DiagScene* sc;
    int bw = 0, bh = 0;
    HBITMAP bmp;
    if (!app->doc || blk_idx >= app->doc->block_count) return;
    db = &app->doc->blocks[blk_idx];
    if (db->type != BLK_DIAGRAM) return;
    lang_s = db->extra_len > 0 ? (app->doc->pool.data + db->extra_off) : L"mermaid";
    src_s  = db->diag_src_len > 0 ? (app->doc->pool.data + db->diag_src_off) : L"";
    get_doc_theme(app, &doc_th);
    diagram_theme_from_app(&dth, &doc_th);
    hdc = GetDC(app->hwnd_doc);
    sc  = diagram_cache_get(lang_s, db->extra_len, src_s, db->diag_src_len, &doc_th, hdc, &app->fc);
    if (sc && !sc->has_error && !sc->unsupported) {
        bmp = diagram_render_bitmap(hdc, sc, &dth, &app->fc, 200, &bw, &bh);
        if (bmp) {
            if (xp_img_copy_clipboard(app->hwnd_main, hdc, bmp, bw, bh)) {
                MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_DIAG_IMG_COPIED), i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
            }
            DeleteObject(bmp);
        }
    }
    if (hdc) ReleaseDC(app->hwnd_doc, hdc);
}

static void diag_export_svg_block(AppState* app, uint32_t blk_idx) {
    OPENFILENAMEW ofn;
    WCHAR path[MAX_PATH];
    Theme doc_th;
    DiagTheme dth;
    const DocBlock* db;
    const WCHAR* lang_s;
    const WCHAR* src_s;
    HDC hdc;
    const DiagScene* sc;
    if (!app->doc || blk_idx >= app->doc->block_count) return;
    db = &app->doc->blocks[blk_idx];
    if (db->type != BLK_DIAGRAM) return;

    memset(&ofn, 0, sizeof(ofn));
    xp_wcscpy_s(path, MAX_PATH, L"diagram.svg");
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = app->hwnd_main;
    ofn.lpstrFilter = L"SVG Vector (*.svg)\0*.svg\0All Files (*.*)\0*.*\0\0";
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = L"svg";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return;

    lang_s = db->extra_len > 0 ? (app->doc->pool.data + db->extra_off) : L"mermaid";
    src_s  = db->diag_src_len > 0 ? (app->doc->pool.data + db->diag_src_off) : L"";
    get_doc_theme(app, &doc_th);
    diagram_theme_from_app(&dth, &doc_th);
    hdc = GetDC(app->hwnd_doc);
    sc  = diagram_cache_get(lang_s, db->extra_len, src_s, db->diag_src_len, &doc_th, hdc, &app->fc);
    if (hdc) ReleaseDC(app->hwnd_doc, hdc);
    if (sc && !sc->has_error && !sc->unsupported) {
        size_t slen = 0;
        char* svg = diagram_export_svg(sc, &dth, &slen);
        int ok = (svg && xp_write_file_atomic(path, svg, slen));
        xp_free(svg);
        MessageBoxW(app->hwnd_main, i18n_get(ok ? STR_MSG_DIAG_EXPORT_OK : STR_MSG_DIAG_EXPORT_FAIL),
                    i18n_get(STR_APP_NAME), (ok ? MB_ICONINFORMATION : MB_ICONERROR) | MB_OK);
    }
}

static void diag_export_png_block(AppState* app, uint32_t blk_idx) {
    OPENFILENAMEW ofn;
    WCHAR path[MAX_PATH];
    Theme doc_th;
    DiagTheme dth;
    const DocBlock* db;
    const WCHAR* lang_s;
    const WCHAR* src_s;
    HDC hdc;
    const DiagScene* sc;
    if (!app->doc || blk_idx >= app->doc->block_count) return;
    db = &app->doc->blocks[blk_idx];
    if (db->type != BLK_DIAGRAM) return;

    memset(&ofn, 0, sizeof(ofn));
    xp_wcscpy_s(path, MAX_PATH, L"diagram.png");
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = app->hwnd_main;
    ofn.lpstrFilter = L"PNG Image (*.png)\0*.png\0JPEG Image (*.jpg)\0*.jpg\0Bitmap (*.bmp)\0*.bmp\0\0";
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = L"png";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return;

    lang_s = db->extra_len > 0 ? (app->doc->pool.data + db->extra_off) : L"mermaid";
    src_s  = db->diag_src_len > 0 ? (app->doc->pool.data + db->diag_src_off) : L"";
    get_doc_theme(app, &doc_th);
    diagram_theme_from_app(&dth, &doc_th);
    hdc = GetDC(app->hwnd_doc);
    sc  = diagram_cache_get(lang_s, db->extra_len, src_s, db->diag_src_len, &doc_th, hdc, &app->fc);
    if (sc && !sc->has_error && !sc->unsupported) {
        int bw = 0, bh = 0, ok = 0;
        HBITMAP bmp = diagram_render_bitmap(hdc, sc, &dth, &app->fc, 200, &bw, &bh);
        if (bmp) {
            size_t pl = xp_wcslen(path);
            if (pl >= 4 && xp_wcsicmp(path + pl - 4, L".bmp") == 0) ok = xp_img_save_bmp(hdc, bmp, bw, bh, path);
            else ok = xp_img_save_png(hdc, bmp, bw, bh, path);
            DeleteObject(bmp);
        }
        MessageBoxW(app->hwnd_main, i18n_get(ok ? STR_MSG_DIAG_EXPORT_OK : STR_MSG_DIAG_EXPORT_FAIL),
                    i18n_get(STR_APP_NAME), (ok ? MB_ICONINFORMATION : MB_ICONERROR) | MB_OK);
    }
    if (hdc) ReleaseDC(app->hwnd_doc, hdc);
}

static void img_open_viewer_idx(AppState* app, int32_t img_idx) {
    Theme doc_th;
    const DocImage* im;
    HBITMAP hbmp;
    int w = 0, h = 0;
    if (!app->doc || img_idx < 0 || (uint32_t)img_idx >= app->doc->image_count) return;
    im = &app->doc->images[img_idx];
    hbmp = md_doc_load_image_full(app->doc, img_idx, &w, &h);
    if (!hbmp || w <= 0 || h <= 0) {
        if (hbmp) DeleteObject(hbmp);
        return;
    }
    get_doc_theme(app, &doc_th);
    viewer_open_image(app->hwnd_main, app->hinst, hbmp, w, h,
                      app->doc->pool.data + im->src_off, &doc_th, app->dpi);
    DeleteObject(hbmp);
}

static void img_copy_idx(AppState* app, int32_t img_idx) {
    HBITMAP hbmp;
    int w = 0, h = 0;
    HDC hdc;
    if (!app->doc || img_idx < 0 || (uint32_t)img_idx >= app->doc->image_count) return;
    hbmp = md_doc_load_image_full(app->doc, img_idx, &w, &h);
    if (!hbmp || w <= 0 || h <= 0) {
        if (hbmp) DeleteObject(hbmp);
        return;
    }
    hdc = GetDC(app->hwnd_doc);
    if (xp_img_copy_clipboard(app->hwnd_main, hdc, hbmp, w, h)) {
        MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_DIAG_IMG_COPIED), i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
    }
    if (hdc) ReleaseDC(app->hwnd_doc, hdc);
    DeleteObject(hbmp);
}

static void img_save_as_idx(AppState* app, int32_t img_idx) {
    OPENFILENAMEW ofn;
    WCHAR path[MAX_PATH];
    HBITMAP hbmp;
    int w = 0, h = 0;
    HDC hdc;
    int ok = 0;
    if (!app->doc || img_idx < 0 || (uint32_t)img_idx >= app->doc->image_count) return;
    hbmp = md_doc_load_image_full(app->doc, img_idx, &w, &h);
    if (!hbmp || w <= 0 || h <= 0) {
        if (hbmp) DeleteObject(hbmp);
        return;
    }

    memset(&ofn, 0, sizeof(ofn));
    xp_wcscpy_s(path, MAX_PATH, L"image.png");
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = app->hwnd_main;
    ofn.lpstrFilter = L"PNG Image (*.png)\0*.png\0JPEG Image (*.jpg)\0*.jpg\0Bitmap (*.bmp)\0*.bmp\0\0";
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = L"png";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) {
        DeleteObject(hbmp);
        return;
    }

    hdc = GetDC(app->hwnd_doc);
    {
        size_t pl = xp_wcslen(path);
        if (pl >= 4 && xp_wcsicmp(path + pl - 4, L".bmp") == 0) ok = xp_img_save_bmp(hdc, hbmp, w, h, path);
        else ok = xp_img_save_png(hdc, hbmp, w, h, path);
    }
    if (hdc) ReleaseDC(app->hwnd_doc, hdc);
    DeleteObject(hbmp);
    MessageBoxW(app->hwnd_main, i18n_get(ok ? STR_MSG_DIAG_EXPORT_OK : STR_MSG_DIAG_EXPORT_FAIL),
                i18n_get(STR_APP_NAME), (ok ? MB_ICONINFORMATION : MB_ICONERROR) | MB_OK);
}

static void get_doc_theme(const AppState* app, Theme* out) {
    theme_build_effective(out, app->theme_id,
                          app->anno.has_custom_bg, app->anno.custom_bg,
                          app->anno.has_custom_fg, app->anno.custom_fg);
}

static void format_hex_w(COLORREF col, WCHAR out[10]) {
    static const WCHAR HEXW[] = L"0123456789ABCDEF";
    BYTE r = GetRValue(col), g = GetGValue(col), b = GetBValue(col);
    out[0] = L'#';
    out[1] = HEXW[r >> 4]; out[2] = HEXW[r & 15];
    out[3] = HEXW[g >> 4]; out[4] = HEXW[g & 15];
    out[5] = HEXW[b >> 4]; out[6] = HEXW[b & 15];
    out[7] = 0;
}

static void remember_custom_color(AppState* app, COLORREF col) {
    int i;
    for (i = 0; i < 16; i++) {
        if (app->custom_colors[i] == col) return;
    }
    memmove(&app->custom_colors[1], &app->custom_colors[0], 15 * sizeof(COLORREF));
    app->custom_colors[0] = col;
}

static int pick_color_dialog(AppState* app, COLORREF init_col, COLORREF* out_col) {
    CHOOSECOLORW cc;
    memset(&cc, 0, sizeof(cc));
    cc.lStructSize  = sizeof(cc);
    cc.hwndOwner    = app->hwnd_main;
    cc.lpCustColors = app->custom_colors;
    cc.rgbResult    = init_col;
    cc.Flags        = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&cc)) {
        *out_col = cc.rgbResult;
        remember_custom_color(app, cc.rgbResult);
        return 1;
    }
    return 0;
}

static void apply_ctx_menu_bg(const AppState* app, HMENU pop) {
    if (app->hbr_menupopup) {
        MENUINFO mi;
        memset(&mi, 0, sizeof(mi));
        mi.cbSize  = sizeof(mi);
        mi.fMask   = MIM_BACKGROUND | MIM_APPLYTOSUBMENUS;
        mi.hbrBack = app->hbr_menupopup;
        SetMenuInfo(pop, &mi);
    }
}

static void show_eyedropper_assign_menu(AppState* app, HWND hwnd, int x, int y, COLORREF col) {
    HMENU pop = CreatePopupMenu();
    POINT pt = { x, y };
    WCHAR hex[10];
    WCHAR lbl[96];

    format_hex_w(col, hex);
    app->picked_col = col;
    remember_custom_color(app, col);
    app->ctx_entry_count = 0;

    xp_wcscpy_s(lbl, 96, i18n_get(STR_EYEDROP_SET_PEN)); xp_wcscat_s(lbl, 96, L"  "); xp_wcscat_s(lbl, 96, hex);
    ctx_add_color(app, pop, IDM_EYEDROP_SET_PEN, lbl, col, 0);

    xp_wcscpy_s(lbl, 96, i18n_get(STR_EYEDROP_SET_HL)); xp_wcscat_s(lbl, 96, L"  "); xp_wcscat_s(lbl, 96, hex);
    ctx_add_color(app, pop, IDM_EYEDROP_SET_HL, lbl, col, 0);

    xp_wcscpy_s(lbl, 96, i18n_get(STR_EYEDROP_SET_FG)); xp_wcscat_s(lbl, 96, L"  "); xp_wcscat_s(lbl, 96, hex);
    ctx_add_color(app, pop, IDM_EYEDROP_SET_FG, lbl, col, 0);

    xp_wcscpy_s(lbl, 96, i18n_get(STR_EYEDROP_SET_BG)); xp_wcscat_s(lbl, 96, L"  "); xp_wcscat_s(lbl, 96, hex);
    ctx_add_color(app, pop, IDM_EYEDROP_SET_BG, lbl, col, 0);

    ctx_add_sep(app, pop);
    xp_wcscpy_s(lbl, 96, i18n_get(STR_EYEDROP_COPY_HEX)); xp_wcscat_s(lbl, 96, L"  "); xp_wcscat_s(lbl, 96, hex);
    ctx_add_item(app, pop, IDM_EYEDROP_COPY_HEX, lbl, 0);

    apply_ctx_menu_bg(app, pop);
    ClientToScreen(hwnd, &pt);
    TrackPopupMenu(pop, TPM_RIGHTBUTTON, pt.x, pt.y, 0, app->hwnd_main, NULL);
    DestroyMenu(pop);
}

static int save_mdnote_dialog(AppState* app) {
    OPENFILENAMEW ofn;
    WCHAR buf[MAX_PATH];
    if (app->edit_mode != MODE_READ) {
        if (!sync_buffer_from_editor(app)) return 0;
        anno_bind_document(&app->anno, app->raw_utf8, app->raw_len,
                           app->is_demo ? L"demo.md" : (app->file_path[0] ? app->file_path : i18n_get(STR_UNTITLED)),
                           0);
    }
    memset(&ofn, 0, sizeof(ofn));
    if (app->anno.mdnote_path[0]) {
        xp_wcscpy_s(buf, MAX_PATH, app->anno.mdnote_path);
    } else if (!app->is_demo && app->file_path[0]) {
        xp_wcscpy_s(buf, MAX_PATH, app->file_path);
        xp_wcscat_s(buf, MAX_PATH, L".mdnote");
    } else {
        xp_wcscpy_s(buf, MAX_PATH, L"notes.mdnote");
    }
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = app->hwnd_main;
    ofn.lpstrFilter = L"Shinkou MDNote (*.mdnote)\0*.mdnote\0All Files (*.*)\0*.*\0\0";
    ofn.lpstrFile   = buf;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = L"mdnote";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (GetSaveFileNameW(&ofn)) {
        if (anno_save_file(&app->anno, buf)) {
            InvalidateRect(app->hwnd_main, NULL, FALSE);
            MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_NOTE_SAVED), i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
            return 1;
        } else {
            WCHAR msg[MAX_PATH + 96];
            xp_wcscpy_s(msg, MAX_PATH + 96, i18n_get(STR_MSG_NOTE_SAVE_FAIL));
            xp_wcscat_s(msg, MAX_PATH + 96, buf);
            MessageBoxW(app->hwnd_main, msg, i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
            return 0;
        }
    }
    return 0;
}

static void export_anno_notes_dialog(AppState* app) {
    OPENFILENAMEW ofn;
    WCHAR buf[MAX_PATH];
    memset(&ofn, 0, sizeof(ofn));
    if (!app->is_demo && app->file_path[0]) {
        xp_wcscpy_s(buf, MAX_PATH, app->file_path);
        xp_wcscat_s(buf, MAX_PATH, L"_notes.md");
    } else {
        xp_wcscpy_s(buf, MAX_PATH, L"review_notes.md");
    }
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = app->hwnd_main;
    ofn.lpstrFilter = L"Markdown Files (*.md)\0*.md\0All Files (*.*)\0*.*\0\0";
    ofn.lpstrFile   = buf;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = L"md";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (GetSaveFileNameW(&ofn)) {
        size_t mlen = 0;
        const WCHAR* title = app->is_demo ? L"Shinkou Showcase" : (app->file_path[0] ? app->anno.doc_name : i18n_get(STR_UNTITLED));
        char* md = anno_export_markdown(&app->anno, app->layout.flat_text.data, app->layout.flat_text.len, title, &mlen);
        if (md && xp_write_file_atomic(buf, md, mlen)) {
            MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_NOTES_EXPORT_OK), i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
        } else {
            MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_NOTES_EXPORT_FAIL), i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
        }
        xp_free(md);
    }
}

static void import_mdnote_path(AppState* app, const WCHAR* buf) {
    WCHAR exp_name[MAX_PATH];
    char exp_hash[65];
    AnnoImportResult res;
    if (app->edit_mode != MODE_READ) {
        sync_buffer_from_editor(app);
        anno_bind_document(&app->anno, app->raw_utf8, app->raw_len,
                           app->is_demo ? L"demo.md" : (app->file_path[0] ? app->file_path : i18n_get(STR_UNTITLED)),
                           0);
    }
    res = anno_import_file(&app->anno, buf, exp_name, MAX_PATH, exp_hash);
    if (res == ANNO_IMPORT_OK) {
        invalidate_doc_full(app);
        InvalidateRect(app->hwnd_main, NULL, FALSE);
        MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_NOTE_IMPORT_OK), i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
    } else if (res == ANNO_IMPORT_ERR_MISMATCH) {
        WCHAR msg[MAX_PATH + 384];
        xp_wcscpy_s(msg, MAX_PATH + 384, i18n_get(STR_MSG_NOTE_MISMATCH));
        xp_wcscat_s(msg, MAX_PATH + 384, exp_name[0] ? exp_name : L"(unknown)");
        xp_wcscat_s(msg, MAX_PATH + 384, i18n_get(STR_MSG_NOTE_MISMATCH_TAIL));
        MessageBoxW(app->hwnd_main, msg, i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
    } else if (res == ANNO_IMPORT_ERR_FORMAT) {
        MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_NOTE_FORMAT_ERR), i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
    } else {
        WCHAR msg[MAX_PATH + 96];
        xp_wcscpy_s(msg, MAX_PATH + 96, i18n_get(STR_MSG_NOTE_OPEN_FAIL));
        xp_wcscat_s(msg, MAX_PATH + 96, buf);
        MessageBoxW(app->hwnd_main, msg, i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
    }
}

static void import_mdnote_dialog(AppState* app) {
    OPENFILENAMEW ofn;
    WCHAR buf[MAX_PATH];
    memset(&ofn, 0, sizeof(ofn));
    buf[0] = 0;
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = app->hwnd_main;
    ofn.lpstrFilter = L"Shinkou MDNote (*.mdnote)\0*.mdnote\0All Files (*.*)\0*.*\0\0";
    ofn.lpstrFile   = buf;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (GetOpenFileNameW(&ofn)) {
        import_mdnote_path(app, buf);
    }
}

static int set_bg_image_path(AppState* app, const WCHAR* path) {
    int iw = 0, ih = 0;
    HBITMAP probe;
    if (!path || !path[0]) return 0;
    probe = xp_img_load_file(path, &iw, &ih);
    if (!probe || iw <= 0 || ih <= 0) {
        WCHAR msg[MAX_PATH + 96];
        if (probe) DeleteObject(probe);
        xp_wcscpy_s(msg, MAX_PATH + 96, i18n_get(STR_MSG_BG_IMG_FAIL));
        xp_wcscat_s(msg, MAX_PATH + 96, path);
        MessageBoxW(app->hwnd_main, msg, i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
        return 0;
    }
    render_bg_cache_adopt_raw(&app->bg_cache, path, probe, iw, ih);
    anno_push_undo(&app->anno);
    app->anno.has_bg_img = 1;
    xp_wcscpy_s(app->anno.bg_img_path, MAX_PATH, path);
    app->anno.dirty = 1;
    invalidate_doc_full(app);
    InvalidateRect(app->hwnd_main, NULL, FALSE);
    save_app_config(app);
    return 1;
}

static void choose_bg_image_dialog(AppState* app) {
    OPENFILENAMEW ofn;
    WCHAR buf[MAX_PATH];
    memset(&ofn, 0, sizeof(ofn));
    buf[0] = 0;
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = app->hwnd_main;
    ofn.lpstrFilter = L"Image Files (*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif)\0*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif\0All Files (*.*)\0*.*\0\0";
    ofn.lpstrFile   = buf;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (GetOpenFileNameW(&ofn)) {
        set_bg_image_path(app, buf);
    }
}

static void activate_link(AppState* app, int32_t link_idx) {
    const DocLink* lk;
    const WCHAR* href;
    if (!app->doc || link_idx < 0 || (uint32_t)link_idx >= app->doc->link_count) return;
    lk = &app->doc->links[link_idx];
    href = app->doc->pool.data + lk->href_off;
    if (!href || lk->href_len == 0) return;

    if (lk->is_internal || href[0] == L'#') {
        int bi = md_doc_find_anchor(app->doc, href, lk->href_len);
        if (bi >= 0) {
            push_history(app);
            scroll_doc_smooth_to(app, layout_get_block_y(&app->layout, (uint32_t)bi) - 16);
        }
        return;
    }
    if (xp_wcsnicmp(href, L"http://", 7) == 0 ||
        xp_wcsnicmp(href, L"https://", 8) == 0 ||
        xp_wcsnicmp(href, L"mailto:", 7) == 0) {
        ShellExecuteW(app->hwnd_main, L"open", href, NULL, NULL, SW_SHOWNORMAL);
        return;
    }
    {
        WCHAR resolved[MAX_PATH];
        WCHAR dir[MAX_PATH];
        xp_path_dirname(app->file_path, dir, MAX_PATH);
        xp_path_resolve_relative(dir, href, resolved, MAX_PATH);
        if (GetFileAttributesW(resolved) != INVALID_FILE_ATTRIBUTES) {
            size_t rl = xp_wcslen(resolved);
            if ((rl > 3 && xp_wcsicmp(resolved + rl - 3, L".md") == 0) ||
                (rl > 9 && xp_wcsicmp(resolved + rl - 9, L".markdown") == 0) ||
                (rl > 4 && xp_wcsicmp(resolved + rl - 4, L".txt") == 0)) {
                load_file(app, resolved, 0, 1);
                return;
            }
            ShellExecuteW(app->hwnd_main, L"open", resolved, NULL, NULL, SW_SHOWNORMAL);
        } else {
            ShellExecuteW(app->hwnd_main, L"open", href, NULL, NULL, SW_SHOWNORMAL);
        }
    }
}

static void apply_theme(AppState* app, ThemeId id) {
    const Theme* th;
    app->theme_id = id;
    th = theme_get(id);
    diagram_set_default_theme(th);
    xp_set_dark_titlebar(app->hwnd_main, th->is_dark);
    xp_set_control_dark_theme(app->hwnd_editor, th->is_dark);
    xp_set_control_dark_theme(app->hwnd_find_edit, th->is_dark);
    if (app->hbr_editor)    { DeleteObject(app->hbr_editor); app->hbr_editor = NULL; }
    if (app->hbr_find_edit) { DeleteObject(app->hbr_find_edit); app->hbr_find_edit = NULL; }
    apply_menu_theme(app);
    invalidate_doc_full(app);
    RedrawWindow(app->hwnd_main, NULL, NULL, RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
    save_app_config(app);
}

static void commit_zoom(AppState* app) {
    int old_total, old_scroll, old_z, ay, old_doc_y, new_doc_y;
    if (!app->zoom_commit_pending) return;
    if (app->hwnd_main) KillTimer(app->hwnd_main, TIMER_ZOOM_COMMIT);

    old_total  = app->layout.total_height;
    old_scroll = app->scroll_y;
    old_z      = app->layout_zoom_pct > 0 ? app->layout_zoom_pct : 100;
    ay         = app->zoom_anchor_y;

    app->zoom_commit_pending = 0;
    app->zoom_interactive    = 0;
    font_cache_reset(&app->fc, app->dpi, app->zoom_pct);
    app->layout_zoom_pct = app->zoom_pct;
    relayout_document(app, 1);

    old_doc_y = old_scroll + ay;
    if (old_total > 0 && app->layout.total_height > 0) {
        new_doc_y = MulDiv(old_doc_y, app->layout.total_height, old_total);
    } else {
        new_doc_y = MulDiv(old_doc_y, app->zoom_pct, old_z);
    }
    scroll_doc_to(app, new_doc_y - ay);

    if (app->editor_font_dirty) {
        recreate_editor_font(app);
    }
    if (app->hwnd_doc) UpdateWindow(app->hwnd_doc);
}

static void set_zoom_at(AppState* app, int new_zoom, int anchor_y) {
    RECT rc;
    if (new_zoom < 60) new_zoom = 60;
    if (new_zoom > 250) new_zoom = 250;
    if (new_zoom == app->zoom_pct) return;

    stop_doc_smooth_scroll(app);
    if (app->hwnd_doc) {
        GetClientRect(app->hwnd_doc, &rc);
        if (anchor_y < 0) anchor_y = rc.bottom / 2;
        if (anchor_y > rc.bottom) anchor_y = rc.bottom;
    } else {
        anchor_y = 0;
    }

    app->zoom_pct          = new_zoom;
    app->zoom_anchor_y     = anchor_y;

    if (app->zoom_commit_pending && app->zoom_pct == app->layout_zoom_pct) {
        if (app->hwnd_main) KillTimer(app->hwnd_main, TIMER_ZOOM_COMMIT);
        app->zoom_commit_pending = 0;
        app->zoom_interactive    = 0;
        app->editor_font_dirty   = 0;
        if (app->hwnd_doc) InvalidateRect(app->hwnd_doc, NULL, FALSE);
        if (app->hwnd_main) InvalidateRect(app->hwnd_main, NULL, FALSE);
        schedule_save_config(app);
        return;
    }

    app->editor_font_dirty = 1;

    if (app->surf_doc_valid && app->surf_doc.mem_dc && app->layout_zoom_pct > 0 && app->hwnd_doc) {
        /* Instant < 0.3ms visual scale preview + 85ms coalesced crisp relayout! */
        app->zoom_commit_pending = 1;
        app->zoom_interactive    = 1;
        InvalidateRect(app->hwnd_doc, NULL, FALSE);
        InvalidateRect(app->hwnd_main, NULL, FALSE);
        UpdateWindow(app->hwnd_doc);
        if (app->hwnd_main) SetTimer(app->hwnd_main, TIMER_ZOOM_COMMIT, 85, NULL);
    } else {
        app->zoom_commit_pending = 1;
        commit_zoom(app);
    }
    schedule_save_config(app);
}

static void set_zoom(AppState* app, int new_zoom) {
    set_zoom_at(app, new_zoom, -1);
}

static void open_find_bar(AppState* app) {
    if (app->edit_mode == MODE_EDIT) set_edit_mode(app, MODE_SPLIT);
    app->show_find = 1;
    arrange_children(app);
    SetFocus(app->hwnd_find_edit);
    SendMessageW(app->hwnd_find_edit, EM_SETSEL, 0, -1);
}

static void close_find_bar(AppState* app) {
    if (!app->show_find) return;
    app->show_find = 0;
    xp_free(app->matches);
    app->matches = NULL;
    app->match_count = 0;
    app->cur_match = -1;
    arrange_children(app);
    SetFocus(app->hwnd_doc);
}

/* =========================================================================
 * Subclassed Find Edit Box & Main Markdown Editor Proc
 * ========================================================================= */
static LRESULT CALLBACK find_edit_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppState* app = g_app;
    if (msg == WM_KEYDOWN) {
        if (wp == VK_RETURN) {
            int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            find_step(app, shift ? -1 : 1);
            return 0;
        }
        if (wp == VK_ESCAPE) {
            close_find_bar(app);
            return 0;
        }
        if (wp == VK_F3) {
            int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            find_step(app, shift ? -1 : 1);
            return 0;
        }
    }
    if (msg == WM_CHAR && (wp == '\r' || wp == 27)) return 0;
    return CallWindowProcW(app->orig_find_proc, hwnd, msg, wp, lp);
}

static LRESULT CALLBACK editor_edit_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppState* app = g_app;
    if (msg == WM_KEYDOWN) {
        int ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        if (wp == VK_TAB && !ctrl) {
            if (!app->is_demo) SendMessageW(hwnd, EM_REPLACESEL, TRUE, (LPARAM)L"    ");
            return 0;
        }
        if (wp == VK_F2) {
            handle_command(app, app->edit_mode == MODE_READ ? IDM_EDIT_MODE_SPLIT : IDM_EDIT_MODE_READ);
            return 0;
        }
        if (ctrl) {
            if (wp == 'S') { handle_command(app, shift ? IDM_FILE_SAVE_AS : IDM_FILE_SAVE); return 0; }
            if (wp == 'N') { handle_command(app, IDM_FILE_NEW); return 0; }
            if (wp == 'O') { handle_command(app, IDM_FILE_OPEN); return 0; }
            if (wp == 'M') { handle_command(app, app->edit_mode == MODE_SPLIT ? IDM_EDIT_MODE_READ : IDM_EDIT_MODE_SPLIT); return 0; }
            if (wp == 'B') { handle_command(app, IDM_VIEW_SIDEBAR); return 0; }
            if (wp == 'T') { handle_command(app, IDM_VIEW_THEME_CYCLE); return 0; }
            if (wp == 'F') { handle_command(app, IDM_EDIT_FIND); return 0; }
            if (wp == 'A') { SendMessageW(hwnd, EM_SETSEL, 0, -1); return 0; }
            if (wp == VK_OEM_PLUS || wp == VK_ADD)      { handle_command(app, IDM_VIEW_ZOOM_IN); return 0; }
            if (wp == VK_OEM_MINUS || wp == VK_SUBTRACT){ handle_command(app, IDM_VIEW_ZOOM_OUT); return 0; }
            if (wp == '0' || wp == VK_NUMPAD0)          { handle_command(app, IDM_VIEW_ZOOM_RESET); return 0; }
        }
    }
    if (msg == WM_CHAR && wp == '\t') return 0;
    return CallWindowProcW(app->orig_editor_proc, hwnd, msg, wp, lp);
}

/* =========================================================================
 * Find Bar Window Proc
 * ========================================================================= */
static LRESULT CALLBACK find_bar_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppState* app = g_app;
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            const Theme* th = theme_get(app->theme_id);
            HBRUSH br = CreateSolidBrush(th->status_bg);
            HPEN pen = CreatePen(PS_SOLID, 1, th->status_border);
            HGDIOBJ op;
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, br);
            op = SelectObject(hdc, pen);
            MoveToEx(hdc, 0, rc.bottom - 1, NULL);
            LineTo(hdc, rc.right, rc.bottom - 1);
            SelectObject(hdc, op);
            DeleteObject(pen);
            DeleteObject(br);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_CTLCOLOREDIT: {
            if ((HWND)lp == app->hwnd_find_edit) {
                HDC hdc = (HDC)wp;
                const Theme* th = theme_get(app->theme_id);
                SetTextColor(hdc, th->fg);
                SetBkColor(hdc, th->code_bg);
                if (!app->hbr_find_edit || app->find_edit_bg_col != th->code_bg) {
                    if (app->hbr_find_edit) DeleteObject(app->hbr_find_edit);
                    app->hbr_find_edit = CreateSolidBrush(th->code_bg);
                    app->find_edit_bg_col = th->code_bg;
                }
                return (LRESULT)app->hbr_find_edit;
            }
            break;
        }
        case WM_DRAWITEM: {
            DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lp;
            if (dis && dis->CtlType == ODT_BUTTON) {
                draw_themed_button(app, dis, theme_get(app->theme_id)->status_bg);
                return TRUE;
            }
            break;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wp;
            const Theme* th = theme_get(app->theme_id);
            SetTextColor(hdc, th->status_fg);
            SetBkColor(hdc, th->status_bg);
            if (!app->hbr_find_static || app->find_static_bg_col != th->status_bg) {
                if (app->hbr_find_static) DeleteObject(app->hbr_find_static);
                app->hbr_find_static = CreateSolidBrush(th->status_bg);
                app->find_static_bg_col = th->status_bg;
            }
            return (LRESULT)app->hbr_find_static;
        }
        case WM_COMMAND: {
            int id = LOWORD(wp);
            int code = HIWORD(wp);
            if (id == IDC_FIND_EDIT && code == EN_CHANGE) {
                GetWindowTextW(app->hwnd_find_edit, app->find_query, 256);
                run_find_query(app, 1);
                return 0;
            }
            if (id == IDC_FIND_NEXT)  { find_step(app, 1);  SetFocus(app->hwnd_find_edit); return 0; }
            if (id == IDC_FIND_PREV)  { find_step(app, -1); SetFocus(app->hwnd_find_edit); return 0; }
            if (id == IDC_FIND_CLOSE) { close_find_bar(app); return 0; }
            break;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* =========================================================================
 * Collapsible Sidebar + Collapsed Rail Window Proc
 * ========================================================================= */
static int sidebar_hit_vis_row(const AppState* app, int y) {
    int hdr_h = font_scale_px(&app->fc, 34);
    int item_h = get_sidebar_item_h(app);
    int rel;
    if (!app->show_sidebar || !app->doc || app->doc->toc_count == 0 || y < hdr_h) return -1;
    rel = y - hdr_h - font_scale_px(&app->fc, 6) + app->side_scroll_y;
    if (rel < 0) return -1;
    return rel / item_h;
}

static LRESULT CALLBACK sidebar_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppState* app = g_app;
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            HDC mem;
            GetClientRect(hwnd, &rc);
            mem = render_surface_begin(&app->surf_side, hdc, rc.right, rc.bottom);
            if (!app->show_sidebar) {
                render_sidebar_rail(mem, rc.right, rc.bottom, theme_get(app->theme_id), &app->fc, app->hover_side_btn);
            } else {
                RenderSidebarState sst;
                sst.scroll_y           = app->side_scroll_y;
                sst.active_toc         = layout_active_toc_index(&app->layout, app->doc, app->scroll_y);
                sst.hover_vis_row      = app->hover_vis_toc;
                sst.hover_collapse_btn = app->hover_side_btn;
                sst.item_height        = get_sidebar_item_h(app);
                sst.toc_collapsed      = app->toc_collapsed;
                sst.toc_collapsed_cap  = app->toc_collapsed_cap;
                render_sidebar(mem, rc.right, rc.bottom, app->doc, theme_get(app->theme_id), &app->fc, &sst);
            }
            render_surface_present(&app->surf_side, hdc, 0, 0, rc.right, rc.bottom);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            RECT rc;
            GetClientRect(hwnd, &rc);
            if (!app->show_sidebar) {
                int over = (y < font_scale_px(&app->fc, 40)) ? 1 : 0;
                if (over != app->hover_side_btn) {
                    app->hover_side_btn = over;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                SetCursor(LoadCursorW(NULL, over ? IDC_HAND : IDC_ARROW));
                return 0;
            }
            {
                RECT brc;
                int over_btn, row;
                sidebar_get_collapse_btn_rect(&app->fc, rc.right, &brc);
                over_btn = (x >= brc.left && x <= brc.right && y >= brc.top && y <= brc.bottom) ? 1 : 0;
                row = over_btn ? -1 : sidebar_hit_vis_row(app, y);
                if (over_btn != app->hover_side_btn || row != app->hover_vis_toc) {
                    app->hover_side_btn = over_btn;
                    app->hover_vis_toc  = row;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                SetCursor(LoadCursorW(NULL, (over_btn || row >= 0) ? IDC_HAND : IDC_ARROW));
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            RECT rc;
            GetClientRect(hwnd, &rc);

            if (!app->show_sidebar) {
                handle_command(app, IDM_VIEW_SIDEBAR);
                return 0;
            }

            /* Header collapse button («) */
            {
                RECT brc;
                sidebar_get_collapse_btn_rect(&app->fc, rc.right, &brc);
                if (x >= brc.left && x <= brc.right && y >= brc.top && y <= brc.bottom) {
                    handle_command(app, IDM_VIEW_SIDEBAR);
                    return 0;
                }
            }

            /* Visible TOC item click (chevron toggles subtree fold; text jumps!) */
            if (app->doc && app->doc->toc_count > 0) {
                int row = sidebar_hit_vis_row(app, y);
                if (row >= 0) {
                    int* vis_idx = (int*)xp_malloc(app->doc->toc_count * sizeof(int));
                    uint8_t* has_ch = (uint8_t*)xp_malloc(app->doc->toc_count * sizeof(uint8_t));
                    int vis_cnt = 0;
                    if (vis_idx && has_ch) {
                        vis_cnt = sidebar_collect_visible(app->doc, app->toc_collapsed, app->toc_collapsed_cap,
                                                          vis_idx, has_ch, (int)app->doc->toc_count);
                    }
                    if (row < vis_cnt) {
                        int ti_i = vis_idx[row];
                        const DocTocItem* ti = &app->doc->toc[ti_i];
                        int indent = ((ti->level > 1 ? (int)ti->level - 1 : 0) * font_scale_px(&app->fc, 11)) + font_scale_px(&app->fc, 10);
                        int chev_right = indent + font_scale_px(&app->fc, 16);
                        if (has_ch[row] && x <= chev_right) {
                            ensure_toc_collapsed_cap(app, app->doc->toc_count);
                            app->toc_collapsed[ti_i] = app->toc_collapsed[ti_i] ? 0 : 1;
                            InvalidateRect(hwnd, NULL, FALSE);
                        } else {
                            if (app->edit_mode == MODE_EDIT) set_edit_mode(app, MODE_SPLIT);
                            push_history(app);
                            scroll_doc_smooth_to(app, layout_get_block_y(&app->layout, ti->block_idx) - 16);
                            SetFocus(app->hwnd_doc);
                        }
                    }
                    xp_free(vis_idx);
                    xp_free(has_ch);
                }
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            int item_h = get_sidebar_item_h(app);
            RECT rc;
            int vis_cnt = 0, max_s;
            if (!app->show_sidebar || !app->doc) return 0;
            GetClientRect(hwnd, &rc);
            vis_cnt = sidebar_collect_visible(app->doc, app->toc_collapsed, app->toc_collapsed_cap,
                                              NULL, NULL, (int)app->doc->toc_count);
            max_s = vis_cnt * item_h + font_scale_px(&app->fc, 48) - rc.bottom;
            if (max_s < 0) max_s = 0;
            scroll_side_smooth_by(app, -MulDiv(delta, item_h * 3, 120), max_s);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* Find closest laid-out document text line vertically near a finished stroke (for auto-align!) */
static int find_nearest_text_line_for_stroke(const AppState* app,
                                             int32_t* out_top10, int32_t* out_base10, int32_t* out_bot10) {
    const AnnoStroke* s;
    int32_t dy_sum = 0, avg_y10;
    int avg_y, best_dist = 0x7FFFFFFF;
    int found = 0;
    uint32_t i, bi, li, ci;
    const LayoutLine* best_ln = NULL;

    if (app->anno.stroke_count == 0 || !app->doc || app->layout.block_count == 0) return 0;
    s = &app->anno.strokes[app->anno.stroke_count - 1];
    if (s->pt_count == 0) return 0;
    for (i = 0; i < s->pt_count; i++) dy_sum += (s->pts[i].y - s->pts[0].y);
    avg_y10 = s->pts[0].y + (dy_sum / (int32_t)s->pt_count);
    avg_y = anno_from_logical10(avg_y10, app->dpi, app->zoom_pct);

    bi = layout_first_visible_block(&app->layout, avg_y > 48 ? avg_y - 48 : 0);
    for (; bi < app->layout.block_count; bi++) {
        const LayoutBlock* lb = &app->layout.blocks[bi];
        if (lb->y_top > avg_y + 48) break;
        for (li = 0; li < lb->line_count; li++) {
            const LayoutLine* ln = &app->layout.lines[lb->line_start + li];
            int mid = ln->y + ln->height / 2;
            int d = avg_y > mid ? (avg_y - mid) : (mid - avg_y);
            if (d <= ln->height + 8 && d < best_dist) {
                best_dist = d;
                best_ln = ln;
                found = 1;
            }
        }
        for (ci = 0; ci < lb->cell_count; ci++) {
            const LayoutCellBox* cb = &app->layout.cells[lb->cell_start + ci];
            for (li = 0; li < cb->line_count; li++) {
                const LayoutLine* ln = &app->layout.lines[cb->line_start + li];
                int mid = ln->y + ln->height / 2;
                int d = avg_y > mid ? (avg_y - mid) : (mid - avg_y);
                if (d <= ln->height + 8 && d < best_dist) {
                    best_dist = d;
                    best_ln = ln;
                    found = 1;
                }
            }
        }
    }
    if (found && best_ln) {
        *out_top10  = anno_to_logical10(best_ln->y, app->dpi, app->zoom_pct);
        *out_base10 = anno_to_logical10(best_ln->y + best_ln->baseline, app->dpi, app->zoom_pct);
        *out_bot10  = anno_to_logical10(best_ln->y + best_ln->height, app->dpi, app->zoom_pct);
        return 1;
    }
    return 0;
}

/* =========================================================================
 * Document Viewport Window Proc
 * ========================================================================= */
static LRESULT CALLBACK doc_view_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppState* app = g_app;
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            HDC mem;
            Theme doc_th;
            int need_full = 0;
            GetClientRect(hwnd, &rc);
            get_doc_theme(app, &doc_th);

            /* Instant < 0.3ms visual scale preview during rapid Ctrl+Wheel / Ctrl+-/+ zoom! */
            if (app->zoom_commit_pending && app->surf_doc_valid && app->surf_doc.mem_dc &&
                app->layout_zoom_pct > 0 && app->surf_doc.w > 0 && app->surf_doc.h > 0) {
                int sb_w = get_doc_scrollbar_w(app);
                int cw = rc.right - sb_w;
                int vh = rc.bottom;
                int sw = app->surf_doc.w - sb_w;
                int sh = app->surf_doc.h;
                int cx, cy, dw, dh, dx, dy, sv, old_mode;
                if (sw < 1) sw = app->surf_doc.w;
                if (cw < 1) cw = rc.right;
                cx = cw / 2;
                cy = app->zoom_anchor_y;
                if (cy < 0) cy = vh / 2;
                if (cy > vh) cy = vh;
                dw = MulDiv(sw, app->zoom_pct, app->layout_zoom_pct);
                dh = MulDiv(sh, app->zoom_pct, app->layout_zoom_pct);
                if (dw < 1) dw = 1;
                if (dh < 1) dh = 1;
                dx = cx - MulDiv(cx, app->zoom_pct, app->layout_zoom_pct);
                dy = cy - MulDiv(cy, app->zoom_pct, app->layout_zoom_pct);

                /* Fill exposed margin outside scaled content (zero flicker!) */
                sv = SaveDC(hdc);
                IntersectClipRect(hdc, 0, 0, cw, vh);
                ExcludeClipRect(hdc, dx, dy, dx + dw, dy + dh);
                {
                    RECT bg_rc = { 0, 0, cw, vh };
                    SetBkColor(hdc, doc_th.bg);
                    ExtTextOutW(hdc, 0, 0, ETO_OPAQUE, &bg_rc, NULL, 0, NULL);
                }
                RestoreDC(hdc, sv);

                sv = SaveDC(hdc);
                IntersectClipRect(hdc, 0, 0, cw, vh);
                old_mode = SetStretchBltMode(hdc, COLORONCOLOR);
                StretchBlt(hdc, dx, dy, dw, dh, app->surf_doc.mem_dc, 0, 0, sw, sh, SRCCOPY);
                SetStretchBltMode(hdc, old_mode);
                RestoreDC(hdc, sv);

                /* Keep scrollbar strip crisp 1:1 */
                if (sb_w > 0 && cw < rc.right) {
                    BitBlt(hdc, cw, 0, sb_w, vh, app->surf_doc.mem_dc, app->surf_doc.w - sb_w, 0, SRCCOPY);
                }
                EndPaint(hwnd, &ps);
                return 0;
            }

            if (!app->surf_doc.mem_dc || app->surf_doc.w != rc.right || app->surf_doc.h != rc.bottom) {
                need_full = 1;
                app->surf_doc_valid = 0;
            }
            mem = render_surface_begin(&app->surf_doc, hdc, rc.right, rc.bottom);

            /* Ultra-fast surface self-scroll blit (< 0.2ms/frame during 144Hz smooth scrolling!) */
            if (!need_full && !app->doc_dirty && app->doc_scroll_dirty && app->surf_doc_valid &&
                !app->anno.has_bg_img) {
                int dy = app->scroll_y - app->surf_doc_scroll_y;
                int sb_w = get_doc_scrollbar_w(app);
                int cw = rc.right - sb_w;
                int vh = rc.bottom;
                int ady = dy < 0 ? -dy : dy;
                if (dy == 0) {
                    app->doc_scroll_dirty = 0;
                } else if (cw > 0 && vh > 0 && ady < vh - 16) {
                    RenderViewState vst;
                    RECT strip_rc, sb_rc;
                    memset(&vst, 0, sizeof(vst));
                    vst.scroll_y         = app->scroll_y;
                    vst.has_selection    = app->has_selection;
                    vst.sel_start        = app->sel_anchor;
                    vst.sel_end          = app->sel_end;
                    vst.hover_link_idx   = app->hover_link_idx;
                    vst.hover_copy_blk   = app->hover_copy_blk;
                    vst.copied_blk       = app->copied_blk;
                    vst.hover_diag_blk   = app->hover_diag_blk;
                    vst.hover_diag_btn   = app->hover_diag_btn;
                    vst.matches          = app->matches;
                    vst.match_count      = app->match_count;
                    vst.cur_match        = app->cur_match;
                    vst.anno             = &app->anno;
                    vst.bg_cache         = &app->bg_cache;
                    vst.scroll_w         = sb_w;
                    vst.sb_hover         = app->hover_vscroll;
                    vst.sb_dragging      = app->dragging_vscroll;
                    vst.eyedrop_active   = 0;
                    vst.fast_interactive = is_interactive_sizing(app);

                    if (dy > 0) {
                        BitBlt(mem, 0, 0, cw, vh - dy, mem, 0, dy, SRCCOPY);
                        strip_rc.left = 0; strip_rc.top = vh - dy - 2;
                        strip_rc.right = cw; strip_rc.bottom = vh;
                    } else {
                        BitBlt(mem, 0, ady, cw, vh - ady, mem, 0, 0, SRCCOPY);
                        strip_rc.left = 0; strip_rc.top = 0;
                        strip_rc.right = cw; strip_rc.bottom = ady + 2;
                    }
                    vst.has_clip = 1;
                    vst.clip_rc  = strip_rc;
                    render_document(mem, rc.right, rc.bottom, app->doc, &app->layout,
                                    &doc_th, &app->fc, &vst);

                    if (sb_w > 0) {
                        sb_rc.left = cw; sb_rc.top = 0; sb_rc.right = rc.right; sb_rc.bottom = vh;
                        vst.has_clip = 1;
                        vst.clip_rc  = sb_rc;
                        render_document(mem, rc.right, rc.bottom, app->doc, &app->layout,
                                        &doc_th, &app->fc, &vst);
                    }
                    app->surf_doc_scroll_y = app->scroll_y;
                    app->doc_scroll_dirty  = 0;
                } else {
                    need_full = 1;
                }
            }

            if (need_full || app->doc_dirty) {
                RenderViewState vst;
                memset(&vst, 0, sizeof(vst));
                vst.scroll_y       = app->scroll_y;
                vst.has_selection  = app->has_selection;
                vst.sel_start      = app->sel_anchor;
                vst.sel_end        = app->sel_end;
                vst.hover_link_idx = app->hover_link_idx;
                vst.hover_copy_blk = app->hover_copy_blk;
                vst.copied_blk     = app->copied_blk;
                vst.hover_diag_blk = app->hover_diag_blk;
                vst.hover_diag_btn = app->hover_diag_btn;
                vst.matches        = app->matches;
                vst.match_count    = app->match_count;
                vst.cur_match      = app->cur_match;
                vst.anno           = &app->anno;
                vst.bg_cache       = &app->bg_cache;
                vst.scroll_w       = get_doc_scrollbar_w(app);
                vst.sb_hover         = app->hover_vscroll;
                vst.sb_dragging      = app->dragging_vscroll;
                vst.eyedrop_active   = 0; /* Keep retained surf_doc 100% pure document pixels! */
                vst.fast_interactive = is_interactive_sizing(app);
                if (!need_full && !app->doc_dirty_full) {
                    vst.has_clip = 1;
                    vst.clip_rc  = app->doc_dirty_rc;
                }
                render_document(mem, rc.right, rc.bottom, app->doc, &app->layout,
                                &doc_th, &app->fc, &vst);
                app->doc_dirty         = 0;
                app->doc_dirty_full    = 0;
                app->doc_scroll_dirty  = 0;
                app->surf_doc_valid    = 1;
                app->surf_doc_scroll_y = app->scroll_y;
            }

            /* Present ONLY ps.rcPaint from retained surf_doc (0.05ms on menu close / expose / eyedropper!) */
            {
                int px = ps.rcPaint.left;
                int py = ps.rcPaint.top;
                int pw = ps.rcPaint.right - px;
                int ph = ps.rcPaint.bottom - py;
                int show_ed = (app->anno.active_tool == ANNO_TOOL_EYEDROPPER && app->eyedrop_hover);
                if (show_ed) {
                    RECT brc;
                    int bw, bh;
                    render_eyedropper_rect(rc.right, rc.bottom, get_doc_scrollbar_w(app),
                                           &app->fc, app->eyedrop_x, app->eyedrop_y, &brc);
                    bw = brc.right - brc.left;
                    bh = brc.bottom - brc.top;
                    if (pw > 0 && ph > 0) {
                        int sv = SaveDC(hdc);
                        ExcludeClipRect(hdc, brc.left, brc.top, brc.right, brc.bottom);
                        BitBlt(hdc, px, py, pw, ph, app->surf_doc.mem_dc, px, py, SRCCOPY);
                        RestoreDC(hdc, sv);
                    }
                    if (bw > 0 && bh > 0) {
                        HDC bdc = render_surface_begin(&app->surf_badge, hdc, bw, bh);
                        BitBlt(bdc, 0, 0, bw, bh, app->surf_doc.mem_dc, brc.left, brc.top, SRCCOPY);
                        SetViewportOrgEx(bdc, -brc.left, -brc.top, NULL);
                        render_eyedropper_badge(bdc, rc.right, rc.bottom, get_doc_scrollbar_w(app),
                                                &doc_th, &app->fc,
                                                app->eyedrop_x, app->eyedrop_y, app->eyedrop_col);
                        SetViewportOrgEx(bdc, 0, 0, NULL);
                        BitBlt(hdc, brc.left, brc.top, bw, bh, bdc, 0, 0, SRCCOPY);
                    }
                } else if (pw > 0 && ph > 0) {
                    BitBlt(hdc, px, py, pw, ph, app->surf_doc.mem_dc, px, py, SRCCOPY);
                }
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_VSCROLL: {
            RECT rc;
            int view_h, line_step = font_scale_px(&app->fc, 36);
            GetClientRect(hwnd, &rc);
            view_h = rc.bottom - rc.top;
            switch (LOWORD(wp)) {
                case SB_LINEUP:    scroll_doc_smooth_by(app, -line_step); break;
                case SB_LINEDOWN:  scroll_doc_smooth_by(app, line_step); break;
                case SB_PAGEUP:    scroll_doc_smooth_by(app, -(view_h - line_step)); break;
                case SB_PAGEDOWN:  scroll_doc_smooth_by(app, view_h - line_step); break;
                case SB_TOP:       scroll_doc_smooth_to(app, 0); break;
                case SB_BOTTOM:    scroll_doc_smooth_to(app, app->layout.total_height); break;
                case SB_THUMBTRACK:
                case SB_THUMBPOSITION: {
                    SCROLLINFO si;
                    memset(&si, 0, sizeof(si));
                    si.cbSize = sizeof(si);
                    si.fMask  = SIF_TRACKPOS;
                    GetScrollInfo(hwnd, SB_VERT, &si);
                    scroll_doc_to(app, si.nTrackPos);
                    break;
                }
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
                ScreenToClient(hwnd, &pt);
                set_zoom_at(app, app->zoom_pct + (delta > 0 ? 10 : -10), pt.y);
            } else {
                int abs_d = delta < 0 ? -delta : delta;
                int step = MulDiv(delta, font_scale_px(&app->fc, 112), 120);
                if (app->zoom_commit_pending) commit_zoom(app);
                if (abs_d < 60) {
                    /* Precision Touchpad high-res micro-delta: 1:1 native response */
                    if (step == 0 && delta != 0) step = (delta > 0) ? 1 : -1;
                    scroll_doc_to(app, app->scroll_y - step);
                } else {
                    scroll_doc_smooth_by(app, -step);
                }
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            int x = (short)LOWORD(lp);
            int y = (short)HIWORD(lp);
            HDC hdc;
            HitResult hit;
            RECT rc;
            int sb_w = get_doc_scrollbar_w(app);
            int ty = 0, th_px = 0;

            SetFocus(hwnd);
            if (app->zoom_commit_pending) commit_zoom(app);
            app->down_pt.x = x;
            app->down_pt.y = y;

            /* Custom themed vertical scrollbar hit test (right strip of doc viewport) */
            GetClientRect(hwnd, &rc);
            if (x >= rc.right - sb_w &&
                render_doc_scrollbar_metrics(rc.bottom, app->layout.total_height, app->scroll_y, app->dpi, &ty, &th_px)) {
                if (y >= ty && y <= ty + th_px) {
                    RECT sbrc = { rc.right - sb_w, 0, rc.right, rc.bottom };
                    app->dragging_vscroll = 1;
                    app->vscroll_drag_off = y - ty;
                    SetCapture(hwnd);
                    invalidate_doc_rect(app, &sbrc);
                } else if (y < ty) {
                    scroll_doc_smooth_by(app, -(rc.bottom - font_scale_px(&app->fc, 48)));
                } else {
                    scroll_doc_smooth_by(app, rc.bottom - font_scale_px(&app->fc, 48));
                }
                return 0;
            }

            if (app->anno.active_tool == ANNO_TOOL_EYEDROPPER) {
                COLORREF col = app->eyedrop_col;
                if (app->surf_doc.mem_dc) {
                    COLORREF px = GetPixel(app->surf_doc.mem_dc, x, y);
                    if (px != CLR_INVALID) col = px;
                }
                app->eyedrop_hover = 0;
                if (app->has_last_eyedrop_rc) {
                    InvalidateRect(hwnd, &app->last_eyedrop_rc, FALSE);
                    app->has_last_eyedrop_rc = 0;
                }
                show_eyedropper_assign_menu(app, hwnd, x, y, col);
                return 0;
            }

            if (app->anno.active_tool == ANNO_TOOL_PEN || app->anno.active_tool == ANNO_TOOL_MARKER) {
                int32_t x10 = anno_to_logical10(x - app->layout.content_x, app->dpi, app->zoom_pct);
                int32_t y10 = anno_to_logical10(y + app->scroll_y, app->dpi, app->zoom_pct);
                int is_marker = (app->anno.active_tool == ANNO_TOOL_MARKER);
                int wpx = is_marker ? (app->anno.pen_width < 10 ? 14 : app->anno.pen_width) : app->anno.pen_width;
                uint8_t alpha = is_marker ? 96 : 255;
                int pad = font_scale_px(&app->fc, wpx) / 2 + 6;
                RECT drc = { x - pad, y - pad, x + pad + 1, y + pad + 1 };
                anno_push_undo(&app->anno);
                anno_stroke_begin(&app->anno, app->anno.pen_color, wpx, alpha, x10, y10);
                app->drawing_stroke = 1;
                app->active_stroke_rc = drc;
                app->has_active_stroke_rc = 1;
                SetCapture(hwnd);
                invalidate_doc_rect(app, &drc);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
                return 0;
            }

            if (app->anno.active_tool == ANNO_TOOL_ERASER) {
                int32_t x10 = anno_to_logical10(x - app->layout.content_x, app->dpi, app->zoom_pct);
                int32_t y10 = anno_to_logical10(y + app->scroll_y, app->dpi, app->zoom_pct);
                int has_hit = 0;
                hit.valid = 0;
                if (app->anno.hl_count > 0) {
                    hdc = GetDC(hwnd);
                    layout_hit_test(&app->layout, app->doc, hdc, &app->fc, x, y + app->scroll_y, &hit);
                    ReleaseDC(hwnd, hdc);
                }
                app->erasing_anno = 1;
                app->erased_in_drag = 0;
                SetCapture(hwnd);
                /* Push undo snapshot lazily right before first actual erase in this swipe */
                if (!app->erased_in_drag) {
                    anno_push_undo(&app->anno);
                }
                if (anno_erase_stroke_at(&app->anno, x10, y10, 100)) has_hit = 1;
                if (hit.valid && anno_remove_highlight_at(&app->anno, hit.flat_pos)) has_hit = 1;
                if (has_hit) {
                    app->erased_in_drag = 1;
                    invalidate_doc_full(app);
                    InvalidateRect(app->hwnd_main, NULL, FALSE);
                } else {
                    anno_discard_top_undo(&app->anno);
                }
                return 0;
            }

            hdc = GetDC(hwnd);
            layout_hit_test(&app->layout, app->doc, hdc, &app->fc, x, y + app->scroll_y, &hit);
            ReleaseDC(hwnd, hdc);

            if (app->anno.active_tool == ANNO_TOOL_SELECT && hit.diag_block_idx >= 0 && hit.diag_btn != DIAG_BTN_NONE) {
                uint32_t dbi = (uint32_t)hit.diag_block_idx;
                if (hit.diag_btn == DIAG_BTN_COPY) {
                    size_t clen = 0;
                    WCHAR* code = layout_copy_code_block(app->doc, dbi, &clen);
                    if (code) {
                        copy_wstr_to_clipboard(app->hwnd_main, code, clen);
                        xp_free(code);
                        app->copied_blk = hit.diag_block_idx;
                        SetTimer(app->hwnd_main, TIMER_COPIED, 1400, NULL);
                        invalidate_doc_full(app);
                    }
                } else if (hit.diag_btn == DIAG_BTN_SOURCE && app->doc && dbi < app->doc->block_count) {
                    app->doc->blocks[dbi].diag_show_source = !app->doc->blocks[dbi].diag_show_source;
                    relayout_document(app, 1);
                } else if (hit.diag_btn == DIAG_BTN_ZOOM) {
                    diag_open_viewer_block(app, dbi);
                } else if (hit.diag_btn == DIAG_BTN_SVG) {
                    diag_export_svg_block(app, dbi);
                }
                return 0;
            }

            if (app->anno.active_tool == ANNO_TOOL_SELECT && hit.copy_block_idx >= 0) {
                size_t clen = 0;
                WCHAR* code = layout_copy_code_block(app->doc, (uint32_t)hit.copy_block_idx, &clen);
                if (code) {
                    copy_wstr_to_clipboard(app->hwnd_main, code, clen);
                    xp_free(code);
                    app->copied_blk = hit.copy_block_idx;
                    SetTimer(app->hwnd_main, TIMER_COPIED, 1400, NULL);
                    invalidate_doc_full(app);
                }
                return 0;
            }

            if (hit.valid) {
                app->selecting     = 1;
                app->has_selection = 1;
                app->sel_anchor    = hit.flat_pos;
                app->sel_end       = hit.flat_pos;
                SetCapture(hwnd);
                invalidate_doc_full(app);
            }
            return 0;
        }

        case WM_LBUTTONDBLCLK: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            HDC hdc;
            HitResult hit;
            if (app->anno.active_tool == ANNO_TOOL_PEN ||
                app->anno.active_tool == ANNO_TOOL_MARKER ||
                app->anno.active_tool == ANNO_TOOL_ERASER ||
                app->anno.active_tool == ANNO_TOOL_EYEDROPPER) {
                return 0;
            }
            hdc = GetDC(hwnd);
            layout_hit_test(&app->layout, app->doc, hdc, &app->fc, x, y + app->scroll_y, &hit);
            ReleaseDC(hwnd, hdc);
            if (app->anno.active_tool == ANNO_TOOL_SELECT && hit.diag_block_idx >= 0) {
                diag_open_viewer_block(app, (uint32_t)hit.diag_block_idx);
                return 0;
            }
            if (app->anno.active_tool == ANNO_TOOL_SELECT && hit.img_idx >= 0) {
                img_open_viewer_idx(app, hit.img_idx);
                return 0;
            }
            if (hit.valid && app->layout.flat_text.len > 0) {
                uint32_t p = hit.flat_pos;
                uint32_t len = (uint32_t)app->layout.flat_text.len;
                const WCHAR* s = app->layout.flat_text.data;
                uint32_t a, b;
                if (p >= len) p = len - 1;
                a = p; b = p;
                while (a > 0 && s[a - 1] != L' ' && s[a - 1] != L'\n' && s[a - 1] != L'\t') a--;
                while (b < len && s[b] != L' ' && s[b] != L'\n' && s[b] != L'\t') b++;
                if (app->anno.active_tool == ANNO_TOOL_HIGHLIGHT && a < b) {
                    anno_push_undo(&app->anno);
                    anno_add_highlight(&app->anno, a, b, app->anno.hl_color);
                    app->has_selection = 0;
                    InvalidateRect(app->hwnd_main, NULL, FALSE);
                } else {
                    app->has_selection = 1;
                    app->sel_anchor = a;
                    app->sel_end    = b;
                }
                invalidate_doc_full(app);
            }
            return 0;
        }

        case WM_MOUSEMOVE: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            HDC hdc;
            HitResult hit;
            RECT rc;
            int sb_w = get_doc_scrollbar_w(app);

            GetClientRect(hwnd, &rc);
            if (app->dragging_vscroll) {
                int ty = 0, th_px = 0;
                if (render_doc_scrollbar_metrics(rc.bottom, app->layout.total_height, app->scroll_y, app->dpi, &ty, &th_px)) {
                    int max_scroll = app->layout.total_height - rc.bottom;
                    int travel = (rc.bottom - 4) - th_px;
                    if (max_scroll > 0 && travel > 0) {
                        int nty = y - app->vscroll_drag_off;
                        int ny = MulDiv(nty - 2, max_scroll, travel);
                        scroll_doc_to(app, ny);
                    }
                }
                SetCursor(LoadCursorW(NULL, IDC_ARROW));
                return 0;
            }

            if (!app->drawing_stroke && !app->erasing_anno && !app->selecting) {
                int ty = 0, th_px = 0;
                int over_sb = (x >= rc.right - sb_w &&
                               render_doc_scrollbar_metrics(rc.bottom, app->layout.total_height, app->scroll_y, app->dpi, &ty, &th_px)) ? 1 : 0;
                if (over_sb != app->hover_vscroll) {
                    RECT sbrc = { rc.right - sb_w, 0, rc.right, rc.bottom };
                    app->hover_vscroll = over_sb;
                    invalidate_doc_rect(app, &sbrc);
                }
                if (over_sb) {
                    SetCursor(LoadCursorW(NULL, IDC_ARROW));
                    return 0;
                }
            }

            if (app->drawing_stroke) {
                int32_t x10 = anno_to_logical10(x - app->layout.content_x, app->dpi, app->zoom_pct);
                int32_t y10 = anno_to_logical10(y + app->scroll_y, app->dpi, app->zoom_pct);
                int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                int changed = 0;
                if (shift) {
                    changed = anno_stroke_set_straight(&app->anno, x10, y10);
                } else {
                    changed = anno_stroke_add_point(&app->anno, x10, y10);
                }
                if (changed && app->anno.stroke_count > 0) {
                    const AnnoStroke* s = &app->anno.strokes[app->anno.stroke_count - 1];
                    int pad = font_scale_px(&app->fc, s->width_px) / 2 + 8;
                    RECT cur_rc, dirty_rc;
                    cur_rc.left   = app->layout.content_x + anno_from_logical10(s->min_x, app->dpi, app->zoom_pct) - pad;
                    cur_rc.right  = app->layout.content_x + anno_from_logical10(s->max_x, app->dpi, app->zoom_pct) + pad + 1;
                    cur_rc.top    = anno_from_logical10(s->min_y, app->dpi, app->zoom_pct) - app->scroll_y - pad;
                    cur_rc.bottom = anno_from_logical10(s->max_y, app->dpi, app->zoom_pct) - app->scroll_y + pad + 1;
                    if (app->has_active_stroke_rc) {
                        UnionRect(&dirty_rc, &app->active_stroke_rc, &cur_rc);
                    } else {
                        dirty_rc = cur_rc;
                    }
                    app->active_stroke_rc = cur_rc;
                    app->has_active_stroke_rc = 1;
                    invalidate_doc_rect(app, &dirty_rc);
                }
                if (y < 0) scroll_doc_to(app, app->scroll_y - 24);
                else if (y > rc.bottom) scroll_doc_to(app, app->scroll_y + 24);
                SetCursor(LoadCursorW(NULL, IDC_CROSS));
                return 0;
            }

            if (app->erasing_anno) {
                int32_t x10 = anno_to_logical10(x - app->layout.content_x, app->dpi, app->zoom_pct);
                int32_t y10 = anno_to_logical10(y + app->scroll_y, app->dpi, app->zoom_pct);
                int changed = 0;
                if (!app->erased_in_drag) anno_push_undo(&app->anno);
                if (anno_erase_stroke_at(&app->anno, x10, y10, 100)) changed = 1;
                if (app->anno.hl_count > 0) {
                    hdc = GetDC(hwnd);
                    layout_hit_test(&app->layout, app->doc, hdc, &app->fc, x, y + app->scroll_y, &hit);
                    ReleaseDC(hwnd, hdc);
                    if (hit.valid && anno_remove_highlight_at(&app->anno, hit.flat_pos)) changed = 1;
                }
                if (changed) {
                    app->erased_in_drag = 1;
                    invalidate_doc_full(app);
                    InvalidateRect(app->hwnd_main, NULL, FALSE);
                } else if (!app->erased_in_drag) {
                    anno_discard_top_undo(&app->anno);
                }
                SetCursor(LoadCursorW(NULL, IDC_CROSS));
                return 0;
            }

            if (app->anno.active_tool == ANNO_TOOL_EYEDROPPER) {
                RECT new_rc;
                if (app->surf_doc.mem_dc && x >= 0 && y >= 0 && x < rc.right - sb_w && y < rc.bottom) {
                    COLORREF px = GetPixel(app->surf_doc.mem_dc, x, y);
                    if (px != CLR_INVALID) app->eyedrop_col = px;
                }
                app->eyedrop_x = x;
                app->eyedrop_y = y;
                app->eyedrop_hover = 1;
                render_eyedropper_rect(rc.right, rc.bottom, sb_w, &app->fc, x, y, &new_rc);
                /* Do NOT set doc_dirty! Blit only old+new badge rects directly from retained surf_doc! */
                if (app->has_last_eyedrop_rc) InvalidateRect(hwnd, &app->last_eyedrop_rc, FALSE);
                InvalidateRect(hwnd, &new_rc, FALSE);
                app->last_eyedrop_rc = new_rc;
                app->has_last_eyedrop_rc = 1;
                SetCursor(LoadCursorW(NULL, IDC_CROSS));
                return 0;
            }

            if (app->anno.active_tool == ANNO_TOOL_PEN ||
                app->anno.active_tool == ANNO_TOOL_MARKER ||
                app->anno.active_tool == ANNO_TOOL_ERASER) {
                SetCursor(LoadCursorW(NULL, IDC_CROSS));
                return 0;
            }

            if (app->selecting) {
                hdc = GetDC(hwnd);
                layout_hit_test(&app->layout, app->doc, hdc, &app->fc, x, y + app->scroll_y, &hit);
                ReleaseDC(hwnd, hdc);
                if (hit.valid && hit.flat_pos != app->sel_end) {
                    app->sel_end = hit.flat_pos;
                    invalidate_doc_full(app);
                }
                if (y < 0) scroll_doc_to(app, app->scroll_y - 24);
                else if (y > rc.bottom) scroll_doc_to(app, app->scroll_y + 24);
                return 0;
            }

            if (app->anno.active_tool == ANNO_TOOL_HIGHLIGHT) {
                SetCursor(LoadCursorW(NULL, IDC_IBEAM));
                return 0;
            }

            /* Zero-GDI O(log B) hover check for links, code [Copy] & diagram toolbar buttons! */
            {
                int32_t h_link = -1, h_copy = -1, h_dblk = -1;
                int h_dbtn = DIAG_BTN_NONE;
                layout_hover_test_ex(&app->layout, app->doc, x, y + app->scroll_y,
                                     &h_link, &h_copy, &h_dblk, &h_dbtn);
                if (h_link != app->hover_link_idx || h_copy != app->hover_copy_blk ||
                    h_dblk != app->hover_diag_blk || h_dbtn != app->hover_diag_btn) {
                    app->hover_link_idx = h_link;
                    app->hover_copy_blk = h_copy;
                    app->hover_diag_blk = h_dblk;
                    app->hover_diag_btn = h_dbtn;
                    invalidate_doc_full(app);
                    InvalidateRect(app->hwnd_main, NULL, FALSE);
                }
                SetCursor(LoadCursorW(NULL, (h_link >= 0 || h_copy >= 0 || h_dbtn != DIAG_BTN_NONE) ? IDC_HAND : IDC_IBEAM));
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            if (app->dragging_vscroll) {
                RECT rc, sbrc;
                GetClientRect(hwnd, &rc);
                sbrc.left = rc.right - get_doc_scrollbar_w(app); sbrc.top = 0;
                sbrc.right = rc.right; sbrc.bottom = rc.bottom;
                app->dragging_vscroll = 0;
                ReleaseCapture();
                invalidate_doc_rect(app, &sbrc);
                return 0;
            }
            if (app->drawing_stroke) {
                int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                app->drawing_stroke = 0;
                app->has_active_stroke_rc = 0;
                if (app->anno.auto_align || shift) {
                    int32_t top10 = 0, base10 = 0, bot10 = 0;
                    int has_ln = find_nearest_text_line_for_stroke(app, &top10, &base10, &bot10);
                    anno_stroke_auto_align(&app->anno, has_ln, top10, base10, bot10, shift);
                }
                anno_stroke_end(&app->anno);
                ReleaseCapture();
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
                return 0;
            }
            if (app->erasing_anno) {
                app->erasing_anno = 0;
                ReleaseCapture();
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
                return 0;
            }
            if (app->selecting) {
                int dx = x - app->down_pt.x;
                int dy = y - app->down_pt.y;
                app->selecting = 0;
                ReleaseCapture();
                if (app->anno.active_tool == ANNO_TOOL_HIGHLIGHT) {
                    if (app->sel_anchor != app->sel_end) {
                        anno_push_undo(&app->anno);
                        anno_add_highlight(&app->anno, app->sel_anchor, app->sel_end, app->anno.hl_color);
                        anno_capture_anchors(&app->anno, app->layout.flat_text.data, app->layout.flat_text.len);
                        InvalidateRect(app->hwnd_main, NULL, FALSE);
                    }
                    app->has_selection = 0;
                    invalidate_doc_full(app);
                } else if (app->sel_anchor == app->sel_end && dx * dx + dy * dy <= 25) {
                    HDC hdc = GetDC(hwnd);
                    HitResult hit;
                    layout_hit_test(&app->layout, app->doc, hdc, &app->fc, x, y + app->scroll_y, &hit);
                    ReleaseDC(hwnd, hdc);
                    app->has_selection = 0;
                    if (hit.link_idx >= 0) {
                        activate_link(app, hit.link_idx);
                    }
                    invalidate_doc_full(app);
                }
            }
            return 0;
        }

        case WM_RBUTTONUP: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            POINT pt = { x, y };
            HDC hdc = GetDC(hwnd);
            HitResult hit;
            HMENU pop;
            int has_sel = (app->has_selection && app->sel_anchor != app->sel_end);
            int32_t code_blk = -1;
            UINT undo_fl = anno_can_undo(&app->anno) ? 0 : MF_GRAYED;
            UINT redo_fl = anno_can_redo(&app->anno) ? 0 : MF_GRAYED;

            layout_hit_test(&app->layout, app->doc, hdc, &app->fc, x, y + app->scroll_y, &hit);
            ReleaseDC(hwnd, hdc);

            if (app->doc && hit.layout_blk_idx >= 0 && (uint32_t)hit.layout_blk_idx < app->layout.block_count) {
                uint32_t dbi = app->layout.blocks[hit.layout_blk_idx].doc_block_idx;
                if (dbi < app->doc->block_count && app->doc->blocks[dbi].type == BLK_CODE) {
                    code_blk = (int32_t)dbi;
                }
            }

            app->ctx_link_idx   = hit.link_idx;
            app->ctx_code_blk   = code_blk;
            app->ctx_diag_blk   = hit.diag_block_idx;
            app->ctx_img_idx    = hit.img_idx;
            app->ctx_flat_valid = hit.valid;
            app->ctx_flat_pos   = hit.flat_pos;

            pop = CreatePopupMenu();
            app->ctx_entry_count = 0;

            if (has_sel) {
                HMENU sub_hl = CreatePopupMenu();
                HMENU sub_fg = CreatePopupMenu();
                HMENU sub_dc = CreatePopupMenu();

                ctx_add_item(app, pop, IDM_EDIT_COPY, i18n_get(STR_EDIT_COPY), 0);
                if (hit.link_idx >= 0) {
                    ctx_add_item(app, pop, IDM_CTX_OPEN_LINK,  i18n_get(STR_CTX_OPEN_LINK), 0);
                    ctx_add_item(app, pop, IDM_EDIT_COPY_LINK, i18n_get(STR_EDIT_COPY_LINK), 0);
                }
                ctx_add_item(app, pop, IDM_CTX_FIND_SEL, i18n_get(STR_CTX_FIND_SEL), 0);
                ctx_add_sep(app, pop);

                /* 1-click Text Background Swatch Submenu */
                ctx_add_color(app, sub_hl, IDM_CTX_HL_YELLOW, i18n_get(STR_ANNO_HL_YELLOW), RGB(255, 243, 163), 0);
                ctx_add_color(app, sub_hl, IDM_CTX_HL_GREEN,  i18n_get(STR_ANNO_HL_GREEN),  RGB(198, 246, 213), 0);
                ctx_add_color(app, sub_hl, IDM_CTX_HL_BLUE,   i18n_get(STR_ANNO_HL_BLUE),   RGB(190, 227, 248), 0);
                ctx_add_color(app, sub_hl, IDM_CTX_HL_PINK,   i18n_get(STR_ANNO_HL_PINK),   RGB(254, 215, 226), 0);
                ctx_add_color(app, sub_hl, IDM_CTX_HL_PURPLE, i18n_get(STR_ANNO_HL_PURPLE), RGB(233, 216, 253), 0);
                ctx_add_sep(app, sub_hl);
                ctx_add_item(app, sub_hl, IDM_CTX_HL_CUSTOM_APPLY, i18n_get(STR_CTX_CUSTOM_APPLY), 0);
                ctx_add_sub(app, pop, sub_hl, i18n_get(STR_ANNO_SUB_HL_COLOR));

                /* 1-click Text Font Color Swatch Submenu */
                ctx_add_color(app, sub_fg, IDM_CTX_FG_RED,    i18n_get(STR_ANNO_FG_RED),    RGB(201, 42, 42), 0);
                ctx_add_color(app, sub_fg, IDM_CTX_FG_BLUE,   i18n_get(STR_ANNO_FG_BLUE),   RGB(24, 100, 171), 0);
                ctx_add_color(app, sub_fg, IDM_CTX_FG_GREEN,  i18n_get(STR_ANNO_FG_GREEN),  RGB(43, 138, 62), 0);
                ctx_add_color(app, sub_fg, IDM_CTX_FG_ORANGE, i18n_get(STR_ANNO_FG_ORANGE), RGB(217, 72, 15), 0);
                ctx_add_color(app, sub_fg, IDM_CTX_FG_PURPLE, i18n_get(STR_ANNO_FG_PURPLE), RGB(134, 46, 156), 0);
                ctx_add_color(app, sub_fg, IDM_CTX_FG_GRAY,   i18n_get(STR_ANNO_FG_GRAY),   RGB(108, 117, 125), 0);
                ctx_add_sep(app, sub_fg);
                ctx_add_item(app, sub_fg, IDM_CTX_FG_CUSTOM_APPLY, i18n_get(STR_CTX_CUSTOM_APPLY), 0);
                ctx_add_sub(app, pop, sub_fg, i18n_get(STR_ANNO_SUB_FG_COLOR));

                /* Text Decoration Submenu */
                ctx_add_item(app, sub_dc, IDM_ANNO_WAVY_APPLY,      i18n_get(STR_ANNO_WAVY_APPLY), 0);
                ctx_add_item(app, sub_dc, IDM_ANNO_UNDERLINE_APPLY, i18n_get(STR_ANNO_UNDERLINE_APPLY), 0);
                ctx_add_item(app, sub_dc, IDM_ANNO_STRIKE_APPLY,    i18n_get(STR_ANNO_STRIKE_APPLY), 0);
                ctx_add_sep(app, sub_dc);
                ctx_add_item(app, sub_dc, IDM_ANNO_HL_REMOVE,       i18n_get(STR_ANNO_HL_REMOVE), 0);
                ctx_add_sub(app, pop, sub_dc, i18n_get(STR_ANNO_SUB_TEXT_DECO));

                ctx_add_sep(app, pop);
                ctx_add_item(app, pop, IDM_ANNO_UNDO,       i18n_get(STR_ANNO_UNDO), undo_fl);
                ctx_add_item(app, pop, IDM_ANNO_REDO,       i18n_get(STR_ANNO_REDO), redo_fl);
                ctx_add_sep(app, pop);
                ctx_add_item(app, pop, IDM_EDIT_SELECT_ALL, i18n_get(STR_EDIT_SELECT_ALL), 0);
            } else {
                HMENU sub_tool = CreatePopupMenu();
                HMENU sub_br   = CreatePopupMenu();
                HMENU sub_bg   = CreatePopupMenu();
                HMENU sub_note = CreatePopupMenu();

                if (hit.link_idx >= 0) {
                    ctx_add_item(app, pop, IDM_CTX_OPEN_LINK,  i18n_get(STR_CTX_OPEN_LINK), 0);
                    ctx_add_item(app, pop, IDM_EDIT_COPY_LINK, i18n_get(STR_EDIT_COPY_LINK), 0);
                    ctx_add_sep(app, pop);
                }
                if (code_blk >= 0) {
                    ctx_add_item(app, pop, IDM_CTX_COPY_CODE, i18n_get(STR_CTX_COPY_CODE), 0);
                    ctx_add_sep(app, pop);
                }
                if (hit.diag_block_idx >= 0) {
                    ctx_add_item(app, pop, IDM_CTX_DIAG_VIEWER,     i18n_get(STR_DIAG_CTX_VIEWER), 0);
                    ctx_add_item(app, pop, IDM_CTX_DIAG_TOGGLE_SRC, i18n_get(STR_DIAG_CTX_TOGGLE_SRC), 0);
                    ctx_add_item(app, pop, IDM_CTX_DIAG_COPY_SRC,   i18n_get(STR_DIAG_CTX_COPY_SRC), 0);
                    ctx_add_item(app, pop, IDM_CTX_DIAG_COPY_IMG,   i18n_get(STR_DIAG_CTX_COPY_IMG), 0);
                    ctx_add_item(app, pop, IDM_CTX_DIAG_EXPORT_SVG, i18n_get(STR_DIAG_CTX_EXPORT_SVG), 0);
                    ctx_add_item(app, pop, IDM_CTX_DIAG_EXPORT_PNG, i18n_get(STR_DIAG_CTX_EXPORT_PNG), 0);
                    ctx_add_sep(app, pop);
                }
                if (hit.img_idx >= 0) {
                    ctx_add_item(app, pop, IDM_CTX_IMG_VIEWER,  i18n_get(STR_IMG_CTX_VIEWER), 0);
                    ctx_add_item(app, pop, IDM_CTX_IMG_COPY,    i18n_get(STR_IMG_CTX_COPY), 0);
                    ctx_add_item(app, pop, IDM_CTX_IMG_SAVE_AS, i18n_get(STR_IMG_CTX_SAVE_AS), 0);
                    ctx_add_sep(app, pop);
                }
                if (hit.valid && anno_has_highlight_at(&app->anno, hit.flat_pos)) {
                    ctx_add_item(app, pop, IDM_ANNO_HL_REMOVE_HERE, i18n_get(STR_ANNO_HL_REMOVE_HERE), 0);
                    ctx_add_sep(app, pop);
                }

                /* Quick Annotation Tools Submenu */
                ctx_add_item(app, sub_tool, IDM_ANNO_TOOL_SELECT,     i18n_get(STR_ANNO_TOOL_SELECT),     app->anno.active_tool == ANNO_TOOL_SELECT ? MF_CHECKED : 0);
                ctx_add_item(app, sub_tool, IDM_ANNO_TOOL_HIGHLIGHT,  i18n_get(STR_ANNO_TOOL_HIGHLIGHT),  app->anno.active_tool == ANNO_TOOL_HIGHLIGHT ? MF_CHECKED : 0);
                ctx_add_item(app, sub_tool, IDM_ANNO_TOOL_PEN,        i18n_get(STR_ANNO_TOOL_PEN),        app->anno.active_tool == ANNO_TOOL_PEN ? MF_CHECKED : 0);
                ctx_add_item(app, sub_tool, IDM_ANNO_TOOL_MARKER,     i18n_get(STR_ANNO_TOOL_MARKER),     app->anno.active_tool == ANNO_TOOL_MARKER ? MF_CHECKED : 0);
                ctx_add_item(app, sub_tool, IDM_ANNO_TOOL_ERASER,     i18n_get(STR_ANNO_TOOL_ERASER),     app->anno.active_tool == ANNO_TOOL_ERASER ? MF_CHECKED : 0);
                ctx_add_item(app, sub_tool, IDM_ANNO_TOOL_EYEDROPPER, i18n_get(STR_ANNO_TOOL_EYEDROP),    app->anno.active_tool == ANNO_TOOL_EYEDROPPER ? MF_CHECKED : 0);
                ctx_add_sep(app, sub_tool);
                ctx_add_item(app, sub_tool, IDM_ANNO_AUTO_ALIGN,      i18n_get(STR_ANNO_AUTO_ALIGN),      app->anno.auto_align ? MF_CHECKED : 0);
                ctx_add_sub(app, pop, sub_tool, i18n_get(STR_CTX_SUB_TOOLS));

                /* Brush Color & Thickness Submenu */
                ctx_add_color(app, sub_br, IDM_ANNO_PEN_RED,    i18n_get(STR_ANNO_PEN_RED),    RGB(224, 49, 49),   app->anno.pen_color == RGB(224, 49, 49) ? MF_CHECKED : 0);
                ctx_add_color(app, sub_br, IDM_ANNO_PEN_ORANGE, i18n_get(STR_ANNO_PEN_ORANGE), RGB(247, 103, 7),   app->anno.pen_color == RGB(247, 103, 7) ? MF_CHECKED : 0);
                ctx_add_color(app, sub_br, IDM_ANNO_PEN_YELLOW, i18n_get(STR_ANNO_PEN_YELLOW), RGB(250, 176, 5),   app->anno.pen_color == RGB(250, 176, 5) ? MF_CHECKED : 0);
                ctx_add_color(app, sub_br, IDM_ANNO_PEN_GREEN,  i18n_get(STR_ANNO_PEN_GREEN),  RGB(47, 158, 68),   app->anno.pen_color == RGB(47, 158, 68) ? MF_CHECKED : 0);
                ctx_add_color(app, sub_br, IDM_ANNO_PEN_BLUE,   i18n_get(STR_ANNO_PEN_BLUE),   RGB(25, 113, 194),  app->anno.pen_color == RGB(25, 113, 194) ? MF_CHECKED : 0);
                ctx_add_color(app, sub_br, IDM_ANNO_PEN_PURPLE, i18n_get(STR_ANNO_PEN_PURPLE), RGB(156, 54, 181),  app->anno.pen_color == RGB(156, 54, 181) ? MF_CHECKED : 0);
                ctx_add_item(app, sub_br, IDM_ANNO_PEN_CUSTOM,  i18n_get(STR_ANNO_COLOR_CUSTOM), 0);
                ctx_add_sep(app, sub_br);
                ctx_add_item(app, sub_br, IDM_ANNO_WIDTH_THIN,   i18n_get(STR_ANNO_WIDTH_THIN),   app->anno.pen_width <= 2 ? MF_CHECKED : 0);
                ctx_add_item(app, sub_br, IDM_ANNO_WIDTH_MED,    i18n_get(STR_ANNO_WIDTH_MED),    (app->anno.pen_width > 2 && app->anno.pen_width <= 5) ? MF_CHECKED : 0);
                ctx_add_item(app, sub_br, IDM_ANNO_WIDTH_THICK,  i18n_get(STR_ANNO_WIDTH_THICK),  (app->anno.pen_width > 5 && app->anno.pen_width <= 10) ? MF_CHECKED : 0);
                ctx_add_item(app, sub_br, IDM_ANNO_WIDTH_MARKER, i18n_get(STR_ANNO_WIDTH_MARKER), app->anno.pen_width > 10 ? MF_CHECKED : 0);
                ctx_add_sub(app, pop, sub_br, i18n_get(STR_CTX_SUB_BRUSH));

                /* Reading Background Image, Crop Modes, Auto-Process & Themes Submenu */
                {
                    HMENU sub_fit  = CreatePopupMenu();
                    HMENU sub_proc = CreatePopupMenu();
                    ctx_add_item(app, sub_fit, IDM_ANNO_BGFIT_COVER,   i18n_get(STR_ANNO_BGFIT_COVER),   app->anno.bg_img_fit == ANNO_BGFIT_COVER ? MF_CHECKED : 0);
                    ctx_add_item(app, sub_fit, IDM_ANNO_BGFIT_CONTAIN, i18n_get(STR_ANNO_BGFIT_CONTAIN), app->anno.bg_img_fit == ANNO_BGFIT_CONTAIN ? MF_CHECKED : 0);
                    ctx_add_item(app, sub_fit, IDM_ANNO_BGFIT_STRETCH, i18n_get(STR_ANNO_BGFIT_STRETCH), app->anno.bg_img_fit == ANNO_BGFIT_STRETCH ? MF_CHECKED : 0);
                    ctx_add_item(app, sub_fit, IDM_ANNO_BGFIT_TILE,    i18n_get(STR_ANNO_BGFIT_TILE),    app->anno.bg_img_fit == ANNO_BGFIT_TILE ? MF_CHECKED : 0);
                    ctx_add_item(app, sub_fit, IDM_ANNO_BGFIT_CENTER,  i18n_get(STR_ANNO_BGFIT_CENTER),  app->anno.bg_img_fit == ANNO_BGFIT_CENTER ? MF_CHECKED : 0);

                    ctx_add_item(app, sub_proc, IDM_ANNO_BG_AUTO_PROC, i18n_get(STR_ANNO_BG_AUTO_PROC), app->anno.bg_img_auto ? MF_CHECKED : 0);
                    ctx_add_sep(app, sub_proc);
                    ctx_add_item(app, sub_proc, IDM_ANNO_BG_OP_20,     i18n_get(STR_ANNO_BG_OP_20),  app->anno.bg_img_opacity == 20 ? MF_CHECKED : 0);
                    ctx_add_item(app, sub_proc, IDM_ANNO_BG_OP_35,     i18n_get(STR_ANNO_BG_OP_35),  app->anno.bg_img_opacity == 35 ? MF_CHECKED : 0);
                    ctx_add_item(app, sub_proc, IDM_ANNO_BG_OP_55,     i18n_get(STR_ANNO_BG_OP_55),  app->anno.bg_img_opacity == 55 ? MF_CHECKED : 0);
                    ctx_add_item(app, sub_proc, IDM_ANNO_BG_OP_80,     i18n_get(STR_ANNO_BG_OP_80),  app->anno.bg_img_opacity == 80 ? MF_CHECKED : 0);
                    ctx_add_item(app, sub_proc, IDM_ANNO_BG_OP_100,    i18n_get(STR_ANNO_BG_OP_100), app->anno.bg_img_opacity == 100 ? MF_CHECKED : 0);

                    ctx_add_item(app, sub_bg, IDM_ANNO_BG_IMG_PICK,  i18n_get(STR_ANNO_BG_IMG_PICK), 0);
                    ctx_add_item(app, sub_bg, IDM_ANNO_BG_IMG_CLEAR, i18n_get(STR_ANNO_BG_IMG_CLEAR), app->anno.has_bg_img ? 0 : MF_GRAYED);
                    ctx_add_sub(app, sub_bg, sub_fit,  i18n_get(STR_ANNO_SUB_BG_FIT));
                    ctx_add_sub(app, sub_bg, sub_proc, i18n_get(STR_ANNO_SUB_BG_PROC));
                    ctx_add_sep(app, sub_bg);
                }
                ctx_add_item(app, sub_bg, IDM_ANNO_BG_CUSTOM, i18n_get(STR_ANNO_BG_CUSTOM), 0);
                ctx_add_item(app, sub_bg, IDM_ANNO_FG_CUSTOM, i18n_get(STR_ANNO_FG_CUSTOM), 0);
                ctx_add_sep(app, sub_bg);
                ctx_add_color(app, sub_bg, IDM_ANNO_BG_GREEN, i18n_get(STR_ANNO_BG_GREEN), RGB(199, 237, 204), (app->anno.has_custom_bg && app->anno.custom_bg == RGB(199, 237, 204)) ? MF_CHECKED : 0);
                ctx_add_color(app, sub_bg, IDM_ANNO_BG_CREAM, i18n_get(STR_ANNO_BG_CREAM), RGB(251, 240, 217), (app->anno.has_custom_bg && app->anno.custom_bg == RGB(251, 240, 217)) ? MF_CHECKED : 0);
                ctx_add_color(app, sub_bg, IDM_ANNO_BG_GRAY,  i18n_get(STR_ANNO_BG_GRAY),  RGB(236, 239, 241), (app->anno.has_custom_bg && app->anno.custom_bg == RGB(236, 239, 241)) ? MF_CHECKED : 0);
                ctx_add_color(app, sub_bg, IDM_ANNO_BG_NAVY,  i18n_get(STR_ANNO_BG_NAVY),  RGB(22, 32, 42),    (app->anno.has_custom_bg && app->anno.custom_bg == RGB(22, 32, 42)) ? MF_CHECKED : 0);
                ctx_add_item(app, sub_bg, IDM_ANNO_BG_RESET,  i18n_get(STR_ANNO_BG_RESET), 0);
                ctx_add_sep(app, sub_bg);
                ctx_add_item(app, sub_bg, IDM_VIEW_THEME_LIGHT, i18n_get(STR_VIEW_THEME_LIGHT), app->theme_id == THEME_LIGHT ? MF_CHECKED : 0);
                ctx_add_item(app, sub_bg, IDM_VIEW_THEME_DARK,  i18n_get(STR_VIEW_THEME_DARK),  app->theme_id == THEME_DARK ? MF_CHECKED : 0);
                ctx_add_item(app, sub_bg, IDM_VIEW_THEME_SEPIA, i18n_get(STR_VIEW_THEME_SEPIA), app->theme_id == THEME_SEPIA ? MF_CHECKED : 0);
                ctx_add_sub(app, pop, sub_bg, i18n_get(STR_ANNO_SUB_READ_BG));

                /* 1-click Eyedropper */
                ctx_add_item(app, pop, IDM_ANNO_TOOL_EYEDROPPER, i18n_get(STR_ANNO_TOOL_EYEDROP),
                             app->anno.active_tool == ANNO_TOOL_EYEDROPPER ? MF_CHECKED : 0);
                ctx_add_sep(app, pop);

                /* Undo / Redo + .mdnote File Submenu */
                ctx_add_item(app, pop, IDM_ANNO_UNDO, i18n_get(STR_ANNO_UNDO), undo_fl);
                ctx_add_item(app, pop, IDM_ANNO_REDO, i18n_get(STR_ANNO_REDO), redo_fl);

                ctx_add_item(app, sub_note, IDM_ANNO_SAVE_NOTE,     i18n_get(STR_ANNO_SAVE_NOTE), 0);
                ctx_add_item(app, sub_note, IDM_ANNO_IMPORT_NOTE,   i18n_get(STR_ANNO_IMPORT_NOTE), 0);
                ctx_add_sep(app, sub_note);
                ctx_add_item(app, sub_note, IDM_ANNO_CLEAR_STROKES, i18n_get(STR_ANNO_CLEAR_STROKES), 0);
                ctx_add_item(app, sub_note, IDM_ANNO_CLEAR_HL,      i18n_get(STR_ANNO_CLEAR_HL), 0);
                ctx_add_item(app, sub_note, IDM_ANNO_CLEAR_ALL,     i18n_get(STR_ANNO_CLEAR_ALL), 0);
                ctx_add_sub(app, pop, sub_note, i18n_get(STR_CTX_SUB_NOTE_FILE));

                ctx_add_sep(app, pop);
                ctx_add_item(app, pop, IDM_EDIT_SELECT_ALL, i18n_get(STR_EDIT_SELECT_ALL), 0);
                ctx_add_item(app, pop, IDM_EDIT_FIND,       i18n_get(STR_EDIT_FIND), 0);
                ctx_add_item(app, pop, IDM_EDIT_MODE_SPLIT, i18n_get(STR_EDIT_MODE_SPLIT),
                             app->is_demo ? MF_GRAYED : (app->edit_mode == MODE_SPLIT ? MF_CHECKED : 0));
                ctx_add_item(app, pop, IDM_VIEW_SIDEBAR,    i18n_get(STR_VIEW_SIDEBAR), app->show_sidebar ? MF_CHECKED : 0);
            }

            apply_ctx_menu_bg(app, pop);
            ClientToScreen(hwnd, &pt);
            TrackPopupMenu(pop, TPM_RIGHTBUTTON, pt.x, pt.y, 0, app->hwnd_main, NULL);
            DestroyMenu(pop);
            return 0;
        }

        case WM_XBUTTONDOWN: {
            WORD btn = GET_XBUTTON_WPARAM(wp);
            if (btn == XBUTTON1) { navigate_history(app, -1); return TRUE; }
            if (btn == XBUTTON2) { navigate_history(app, 1); return TRUE; }
            break;
        }

        case WM_KEYDOWN:
            return SendMessageW(app->hwnd_main, WM_KEYDOWN, wp, lp);
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* =========================================================================
 * Custom Theme-Aware Scrollable Help & About Window (v2.0.0 + Credits)
 * ========================================================================= */
#define IDC_ABOUT_TEXT  2101
#define IDC_ABOUT_OK    2102

typedef struct AboutDlgState {
    AppState* app;
    HWND      hwnd_edit;
    HWND      hwnd_ok;
    HFONT     hf_title;
    HFONT     hf_sub;
    HFONT     hf_body;
    HBRUSH    hbr_bg;
    HBRUSH    hbr_edit;
    int       closed;
} AboutDlgState;

static AboutDlgState* g_about = NULL;

static LRESULT CALLBACK about_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AboutDlgState* st = g_about;
    switch (msg) {
        case WM_CREATE: {
            AppState* app = st->app;
            const Theme* th = theme_get(app->theme_id);
            RECT rc;
            int w, h, pad, hdr_h, btn_w, btn_h;
            GetClientRect(hwnd, &rc);
            w = rc.right - rc.left;
            h = rc.bottom - rc.top;
            pad   = MulDiv(16, app->dpi, 96);
            hdr_h = MulDiv(62, app->dpi, 96);
            btn_w = MulDiv(92, app->dpi, 96);
            btn_h = MulDiv(30, app->dpi, 96);

            st->hf_title = CreateFontW(-MulDiv(20, app->dpi, 96), 0, 0, 0, FW_BOLD, 0, 0, 0,
                                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, app->fc.sans_face);
            st->hf_sub   = CreateFontW(-MulDiv(12, app->dpi, 96), 0, 0, 0, FW_NORMAL, 0, 0, 0,
                                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, app->fc.sans_face);
            st->hf_body  = CreateFontW(-MulDiv(13, app->dpi, 96), 0, 0, 0, FW_NORMAL, 0, 0, 0,
                                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                       CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, app->fc.mono_face);
            st->hbr_bg   = CreateSolidBrush(th->bg);
            st->hbr_edit = CreateSolidBrush(th->code_bg);

            st->hwnd_edit = CreateWindowExW(
                WS_EX_CLIENTEDGE, L"EDIT", i18n_get(STR_MSG_ABOUT_BODY),
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
                pad, hdr_h + MulDiv(8, app->dpi, 96),
                w - pad * 2, h - hdr_h - btn_h - pad * 2 - MulDiv(8, app->dpi, 96),
                hwnd, (HMENU)IDC_ABOUT_TEXT, app->hinst, NULL);
            st->hwnd_ok = CreateWindowExW(
                0, L"BUTTON", L"OK",
                WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                w - pad - btn_w, h - pad - btn_h, btn_w, btn_h,
                hwnd, (HMENU)IDC_ABOUT_OK, app->hinst, NULL);

            SendMessageW(st->hwnd_edit, WM_SETFONT, (WPARAM)st->hf_body, FALSE);
            SendMessageW(st->hwnd_edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(10, 10));
            SendMessageW(st->hwnd_ok, WM_SETFONT, (WPARAM)st->hf_sub, FALSE);
            xp_set_dark_titlebar(hwnd, th->is_dark);
            xp_set_control_dark_theme(st->hwnd_edit, th->is_dark);
            return 0;
        }
        case WM_DRAWITEM: {
            DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lp;
            if (dis && dis->CtlType == ODT_BUTTON) {
                draw_themed_button(st->app, dis, theme_get(st->app->theme_id)->bg);
                return TRUE;
            }
            break;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            AppState* app = st->app;
            const Theme* th = theme_get(app->theme_id);
            RECT rc;
            int pad = MulDiv(16, app->dpi, 96);
            int hdr_h = MulDiv(62, app->dpi, 96);
            int ico_sz = MulDiv(40, app->dpi, 96);
            HICON hico = (HICON)LoadImageW(app->hinst, MAKEINTRESOURCEW(1), IMAGE_ICON, ico_sz, ico_sz, LR_DEFAULTCOLOR);
            HGDIOBJ of;
            HPEN pen;
            HGDIOBJ op;
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, st->hbr_bg);
            SetBkMode(hdc, TRANSPARENT);

            if (hico) {
                DrawIconEx(hdc, pad, (hdr_h - ico_sz) / 2 + 2, hico, ico_sz, ico_sz, 0, NULL, DI_NORMAL);
                DestroyIcon(hico);
            }
            of = SelectObject(hdc, st->hf_title);
            SetTextColor(hdc, th->heading);
            {
                const WCHAR* ttl = L"Shinkou MDReader";
                ExtTextOutW(hdc, pad + ico_sz + MulDiv(12, app->dpi, 96), MulDiv(10, app->dpi, 96),
                            0, NULL, ttl, (UINT)xp_wcslen(ttl), NULL);
            }
            SelectObject(hdc, st->hf_sub);
            SetTextColor(hdc, th->fg_muted);
            {
#ifdef _WIN64
                const WCHAR* sub = L"Version 2.5.2  |  x64 Native (Windows XP x64 5.02 ~ Windows 11)";
#else
                const WCHAR* sub = L"Version 2.5.2  |  x86 IA-32 Zero-CRT (Windows XP 5.01 ~ Windows 11)";
#endif
                ExtTextOutW(hdc, pad + ico_sz + MulDiv(12, app->dpi, 96), MulDiv(36, app->dpi, 96),
                            0, NULL, sub, (UINT)xp_wcslen(sub), NULL);
            }
            SelectObject(hdc, of);

            pen = CreatePen(PS_SOLID, 1, th->hr);
            op = SelectObject(hdc, pen);
            MoveToEx(hdc, pad, hdr_h, NULL);
            LineTo(hdc, rc.right - pad, hdr_h);
            SelectObject(hdc, op);
            DeleteObject(pen);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT: {
            if ((HWND)lp == st->hwnd_edit) {
                const Theme* th = theme_get(st->app->theme_id);
                SetTextColor((HDC)wp, th->fg);
                SetBkColor((HDC)wp, th->code_bg);
                return (LRESULT)st->hbr_edit;
            }
            break;
        }
        case WM_COMMAND:
            if (LOWORD(wp) == IDC_ABOUT_OK || LOWORD(wp) == IDCANCEL) {
                st->closed = 1;
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE || wp == VK_RETURN) {
                st->closed = 1;
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        case WM_CLOSE:
            st->closed = 1;
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            if (st->hf_title) DeleteObject(st->hf_title);
            if (st->hf_sub)   DeleteObject(st->hf_sub);
            if (st->hf_body)  DeleteObject(st->hf_body);
            if (st->hbr_bg)   DeleteObject(st->hbr_bg);
            if (st->hbr_edit) DeleteObject(st->hbr_edit);
            st->closed = 1;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void show_about_window(AppState* app) {
    AboutDlgState st;
    RECT prc;
    int dw = MulDiv(620, app->dpi, 96);
    int dh = MulDiv(500, app->dpi, 96);
    int x, y;
    HWND hdlg;
    MSG msg;

    memset(&st, 0, sizeof(st));
    st.app = app;
    g_about = &st;

    GetWindowRect(app->hwnd_main, &prc);
    x = prc.left + ((prc.right - prc.left) - dw) / 2;
    y = prc.top  + ((prc.bottom - prc.top) - dh) / 2;
    if (x < 20) x = 20;
    if (y < 20) y = 20;

    EnableWindow(app->hwnd_main, FALSE);
    hdlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, CLS_ABOUT, i18n_get(STR_MSG_ABOUT_TITLE),
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, dw, dh, app->hwnd_main, NULL, app->hinst, NULL);

    if (hdlg) {
        SetFocus(st.hwnd_ok);
        while (!st.closed && GetMessageW(&msg, NULL, 0, 0) > 0) {
            if (msg.message == WM_KEYDOWN && (msg.wParam == VK_ESCAPE || msg.wParam == VK_RETURN)) {
                SendMessageW(hdlg, WM_CLOSE, 0, 0);
                continue;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(app->hwnd_main, TRUE);
    SetForegroundWindow(app->hwnd_main);
    g_about = NULL;
}

/* =========================================================================
 * Command Dispatcher & Status Bar Formatting
 * ========================================================================= */
static void handle_command(AppState* app, int id) {
    int ed_focused = (app->hwnd_editor && GetFocus() == app->hwnd_editor);

    switch (id) {
        case IDM_FILE_NEW:     new_document(app); break;
        case IDM_FILE_OPEN:    open_file_dialog(app); break;
        case IDM_FILE_SAVE:    save_current_file(app, 0); break;
        case IDM_FILE_SAVE_AS: save_current_file(app, 1); break;
        case IDM_FILE_RELOAD:
            if (!app->is_demo && app->file_path[0]) {
                if (confirm_discard_unsaved(app)) load_file(app, app->file_path, 1, 0);
            } else {
                parse_current_buffer(app, 1);
            }
            break;
        case IDM_FILE_EXPORT_HTML: export_html_dialog(app); break;
        case IDM_FILE_PRINT:
            if (app->doc) {
                const WCHAR* ttl = app->is_demo ? i18n_get(STR_APP_NAME)
                                                : (app->file_path[0] ? app->anno.doc_name : i18n_get(STR_UNTITLED));
                if (print_document_dialog(app->hwnd_main, app->doc, &app->anno, ttl, app->fc.use_builtin_math) < 0) {
                    MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_PRINT_FAIL), i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
                }
            }
            break;
        case IDM_FILE_AUTORELOAD:
            app->auto_reload = !app->auto_reload;
            update_menu_checks(app);
            InvalidateRect(app->hwnd_main, NULL, FALSE);
            save_app_config(app);
            break;
        case IDM_FILE_DEMO: load_demo(app, 1); break;
        case IDM_FILE_EXIT: PostMessageW(app->hwnd_main, WM_CLOSE, 0, 0); break;

        case IDM_EDIT_MODE_READ:  set_edit_mode(app, MODE_READ); break;
        case IDM_EDIT_MODE_SPLIT: set_edit_mode(app, MODE_SPLIT); break;
        case IDM_EDIT_MODE_WRITE: set_edit_mode(app, MODE_EDIT); break;
        case IDM_EDIT_UNDO:
            if (ed_focused && !app->is_demo) SendMessageW(app->hwnd_editor, WM_UNDO, 0, 0);
            else handle_command(app, IDM_ANNO_UNDO);
            break;
        case IDM_EDIT_CUT:   if (ed_focused && !app->is_demo) SendMessageW(app->hwnd_editor, WM_CUT, 0, 0); break;
        case IDM_EDIT_PASTE: if (ed_focused && !app->is_demo) SendMessageW(app->hwnd_editor, WM_PASTE, 0, 0); break;
        case IDM_EDIT_COPY:
            if (ed_focused) {
                SendMessageW(app->hwnd_editor, WM_COPY, 0, 0);
            } else if (app->has_selection && app->sel_anchor != app->sel_end) {
                size_t clen = 0;
                WCHAR* txt = layout_copy_selection(&app->layout, app->sel_anchor, app->sel_end, &clen);
                if (txt) {
                    copy_wstr_to_clipboard(app->hwnd_main, txt, clen);
                    xp_free(txt);
                }
            }
            break;
        case IDM_EDIT_COPY_LINK:
            if (app->doc && app->ctx_link_idx >= 0 && (uint32_t)app->ctx_link_idx < app->doc->link_count) {
                const DocLink* lk = &app->doc->links[app->ctx_link_idx];
                copy_wstr_to_clipboard(app->hwnd_main, app->doc->pool.data + lk->href_off, lk->href_len);
            }
            break;
        case IDM_EDIT_SELECT_ALL:
            if (ed_focused) {
                SendMessageW(app->hwnd_editor, EM_SETSEL, 0, -1);
            } else if (app->layout.flat_text.len > 0) {
                app->has_selection = 1;
                app->sel_anchor = 0;
                app->sel_end = (uint32_t)app->layout.flat_text.len;
                invalidate_doc_full(app);
            }
            break;
        case IDM_EDIT_FIND:      open_find_bar(app); break;
        case IDM_EDIT_FIND_NEXT: find_step(app, 1); break;
        case IDM_EDIT_FIND_PREV: find_step(app, -1); break;

        case IDM_VIEW_SIDEBAR:
            app->show_sidebar = !app->show_sidebar;
            app->hover_side_btn = 0;
            update_menu_checks(app);
            arrange_children(app);
            save_app_config(app);
            break;
        case IDM_VIEW_FOLD_ALL:
            if (app->doc && app->doc->toc_count > 0) {
                uint32_t i;
                ensure_toc_collapsed_cap(app, app->doc->toc_count);
                for (i = 0; i < app->doc->toc_count; i++) {
                    app->toc_collapsed[i] = (i + 1 < app->doc->toc_count &&
                                             app->doc->toc[i + 1].level > app->doc->toc[i].level) ? 1 : 0;
                }
                app->side_scroll_y = 0;
                if (app->hwnd_sidebar) InvalidateRect(app->hwnd_sidebar, NULL, FALSE);
            }
            break;
        case IDM_VIEW_EXPAND_ALL:
            if (app->toc_collapsed && app->toc_collapsed_cap > 0) {
                memset(app->toc_collapsed, 0, app->toc_collapsed_cap);
                if (app->hwnd_sidebar) InvalidateRect(app->hwnd_sidebar, NULL, FALSE);
            }
            break;
        case IDM_VIEW_THEME_LIGHT: apply_theme(app, THEME_LIGHT); break;
        case IDM_VIEW_THEME_DARK:  apply_theme(app, THEME_DARK); break;
        case IDM_VIEW_THEME_SEPIA: apply_theme(app, THEME_SEPIA); break;
        case IDM_VIEW_THEME_CYCLE: apply_theme(app, (ThemeId)((app->theme_id + 1) % THEME_COUNT)); break;
        case IDM_VIEW_WIDE:
            app->wide_mode = !app->wide_mode;
            relayout_document(app, 1);
            save_app_config(app);
            break;
        case IDM_VIEW_SOURCE:
            app->source_mode = !app->source_mode;
            parse_current_buffer(app, 0);
            break;
        case IDM_VIEW_SMOOTH_SCROLL:
            app->smooth_scroll = !app->smooth_scroll;
            if (!app->smooth_scroll) {
                stop_doc_smooth_scroll(app);
                stop_side_smooth_scroll(app);
            }
            save_app_config(app);
            break;
        case IDM_VIEW_FONT_BUILTIN_MATH:
            font_cache_set_builtin_math(&app->fc, 1);
            relayout_document(app, 1);
            save_app_config(app);
            break;
        case IDM_VIEW_FONT_SYSTEM_MATH:
            font_cache_set_builtin_math(&app->fc, 0);
            relayout_document(app, 1);
            save_app_config(app);
            break;
        case IDM_VIEW_FONT_RELOAD_DIR:
            fonts_reload_custom_dir(app->hinst);
            font_cache_reset(&app->fc, app->dpi, app->zoom_pct);
            math_cache_clear();
            relayout_document(app, 1);
            MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_FONTS_LOADED), i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
            break;
        case IDM_VIEW_ZOOM_IN:    set_zoom(app, app->zoom_pct + 10); break;
        case IDM_VIEW_ZOOM_OUT:   set_zoom(app, app->zoom_pct - 10); break;
        case IDM_VIEW_ZOOM_RESET: set_zoom(app, 100); break;

        case IDM_NAV_BACK:    navigate_history(app, -1); break;
        case IDM_NAV_FORWARD: navigate_history(app, 1); break;
        case IDM_NAV_TOP:     scroll_doc_smooth_to(app, 0); break;
        case IDM_NAV_BOTTOM:  scroll_doc_smooth_to(app, app->layout.total_height); break;

        case IDM_LANG_ZH_CN: app->custom_lang_path[0] = 0; i18n_set_lang(LANG_ZH_CN); refresh_localized_ui(app); save_app_config(app); break;
        case IDM_LANG_ZH_TW: app->custom_lang_path[0] = 0; i18n_set_lang(LANG_ZH_TW); refresh_localized_ui(app); save_app_config(app); break;
        case IDM_LANG_EN_US: app->custom_lang_path[0] = 0; i18n_set_lang(LANG_EN_US); refresh_localized_ui(app); save_app_config(app); break;
        case IDM_LANG_JA_JP: app->custom_lang_path[0] = 0; i18n_set_lang(LANG_JA_JP); refresh_localized_ui(app); save_app_config(app); break;
        case IDM_LANG_CYCLE: {
            LangId next = (LangId)(((int)i18n_get_lang() + 1) % LANG_BUILTIN_COUNT);
            app->custom_lang_path[0] = 0;
            i18n_set_lang(next);
            refresh_localized_ui(app);
            save_app_config(app);
            break;
        }
        case IDM_LANG_LOAD_PACK:  load_lang_pack_dialog(app); break;
        case IDM_LANG_EXPORT_TPL: export_lang_template_dialog(app); break;

        case IDM_HELP_ABOUT:
            show_about_window(app);
            break;

        /* Reading Annotations (ephemeral unless explicitly saved to .mdnote) */
        case IDM_ANNO_TOOL_SELECT:
        case IDM_ANNO_TOOL_HIGHLIGHT:
        case IDM_ANNO_TOOL_PEN:
        case IDM_ANNO_TOOL_MARKER:
        case IDM_ANNO_TOOL_ERASER:
        case IDM_ANNO_TOOL_EYEDROPPER: {
            app->anno.active_tool = (AnnoTool)(id - IDM_ANNO_TOOL_SELECT);
            app->eyedrop_hover = 0;
            if (app->has_last_eyedrop_rc && app->hwnd_doc) {
                InvalidateRect(app->hwnd_doc, &app->last_eyedrop_rc, FALSE);
                app->has_last_eyedrop_rc = 0;
            }
            if (app->anno.active_tool != ANNO_TOOL_SELECT && app->edit_mode == MODE_EDIT) {
                set_edit_mode(app, MODE_SPLIT);
            }
            InvalidateRect(app->hwnd_main, NULL, FALSE);
            break;
        }
        case IDM_ANNO_AUTO_ALIGN:
            app->anno.auto_align = !app->anno.auto_align;
            save_app_config(app);
            break;
        case IDM_ANNO_HL_APPLY:
            if (app->has_selection && app->sel_anchor != app->sel_end) {
                anno_push_undo(&app->anno);
                anno_add_text_style(&app->anno, app->sel_anchor, app->sel_end, app->anno.hl_color, ANNO_STYLE_BG);
                anno_capture_anchors(&app->anno, app->layout.flat_text.data, app->layout.flat_text.len);
                app->has_selection = 0;
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
            }
            break;
        case IDM_ANNO_FG_APPLY:
            if (app->has_selection && app->sel_anchor != app->sel_end) {
                anno_push_undo(&app->anno);
                anno_add_text_style(&app->anno, app->sel_anchor, app->sel_end, app->anno.fg_color, ANNO_STYLE_FG);
                anno_capture_anchors(&app->anno, app->layout.flat_text.data, app->layout.flat_text.len);
                app->has_selection = 0;
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
            }
            break;
        case IDM_ANNO_UNDERLINE_APPLY:
            if (app->has_selection && app->sel_anchor != app->sel_end) {
                anno_push_undo(&app->anno);
                anno_add_text_style(&app->anno, app->sel_anchor, app->sel_end, app->anno.fg_color, ANNO_STYLE_UNDERLINE);
                anno_capture_anchors(&app->anno, app->layout.flat_text.data, app->layout.flat_text.len);
                app->has_selection = 0;
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
            }
            break;
        case IDM_ANNO_WAVY_APPLY:
            if (app->has_selection && app->sel_anchor != app->sel_end) {
                anno_push_undo(&app->anno);
                anno_add_text_style(&app->anno, app->sel_anchor, app->sel_end, app->anno.fg_color, ANNO_STYLE_WAVY);
                anno_capture_anchors(&app->anno, app->layout.flat_text.data, app->layout.flat_text.len);
                app->has_selection = 0;
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
            }
            break;
        case IDM_ANNO_STRIKE_APPLY:
            if (app->has_selection && app->sel_anchor != app->sel_end) {
                anno_push_undo(&app->anno);
                anno_add_text_style(&app->anno, app->sel_anchor, app->sel_end, app->anno.fg_color, ANNO_STYLE_STRIKE);
                anno_capture_anchors(&app->anno, app->layout.flat_text.data, app->layout.flat_text.len);
                app->has_selection = 0;
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
            }
            break;
        case IDM_ANNO_HL_REMOVE:
            if (app->has_selection && app->sel_anchor != app->sel_end) {
                anno_push_undo(&app->anno);
                if (anno_remove_highlights_in_range(&app->anno, app->sel_anchor, app->sel_end)) {
                    invalidate_doc_full(app);
                    InvalidateRect(app->hwnd_main, NULL, FALSE);
                } else {
                    anno_discard_top_undo(&app->anno);
                }
            }
            break;
        case IDM_ANNO_HL_REMOVE_HERE:
            if (app->ctx_flat_valid) {
                anno_push_undo(&app->anno);
                if (anno_remove_highlight_at(&app->anno, app->ctx_flat_pos)) {
                    invalidate_doc_full(app);
                    InvalidateRect(app->hwnd_main, NULL, FALSE);
                } else {
                    anno_discard_top_undo(&app->anno);
                }
            }
            break;
        case IDM_ANNO_HL_YELLOW: app->anno.hl_color = RGB(255, 243, 163); save_app_config(app); break;
        case IDM_ANNO_HL_GREEN:  app->anno.hl_color = RGB(198, 246, 213); save_app_config(app); break;
        case IDM_ANNO_HL_BLUE:   app->anno.hl_color = RGB(190, 227, 248); save_app_config(app); break;
        case IDM_ANNO_HL_PINK:   app->anno.hl_color = RGB(254, 215, 226); save_app_config(app); break;
        case IDM_ANNO_HL_PURPLE: app->anno.hl_color = RGB(233, 216, 253); save_app_config(app); break;
        case IDM_ANNO_HL_CUSTOM: {
            COLORREF c;
            if (pick_color_dialog(app, app->anno.hl_color, &c)) {
                app->anno.hl_color = c;
                save_app_config(app);
            }
            break;
        }

        case IDM_ANNO_FG_RED:    app->anno.fg_color = RGB(201, 42, 42);   save_app_config(app); break;
        case IDM_ANNO_FG_BLUE:   app->anno.fg_color = RGB(24, 100, 171);  save_app_config(app); break;
        case IDM_ANNO_FG_GREEN:  app->anno.fg_color = RGB(43, 138, 62);   save_app_config(app); break;
        case IDM_ANNO_FG_ORANGE: app->anno.fg_color = RGB(217, 72, 15);   save_app_config(app); break;
        case IDM_ANNO_FG_PURPLE: app->anno.fg_color = RGB(134, 46, 156);  save_app_config(app); break;
        case IDM_ANNO_FG_GRAY:   app->anno.fg_color = RGB(108, 117, 125); save_app_config(app); break;
        case IDM_ANNO_FG_CUSTOM_TEXT: {
            COLORREF c;
            if (pick_color_dialog(app, app->anno.fg_color, &c)) {
                app->anno.fg_color = c;
                save_app_config(app);
            }
            break;
        }

        case IDM_ANNO_PEN_RED:    app->anno.pen_color = RGB(224, 49, 49);   save_app_config(app); break;
        case IDM_ANNO_PEN_ORANGE: app->anno.pen_color = RGB(247, 103, 7);   save_app_config(app); break;
        case IDM_ANNO_PEN_YELLOW: app->anno.pen_color = RGB(250, 176, 5);   save_app_config(app); break;
        case IDM_ANNO_PEN_GREEN:  app->anno.pen_color = RGB(47, 158, 68);   save_app_config(app); break;
        case IDM_ANNO_PEN_BLUE:   app->anno.pen_color = RGB(25, 113, 194);  save_app_config(app); break;
        case IDM_ANNO_PEN_PURPLE: app->anno.pen_color = RGB(156, 54, 181);  save_app_config(app); break;
        case IDM_ANNO_PEN_CUSTOM: {
            COLORREF c;
            if (pick_color_dialog(app, app->anno.pen_color, &c)) {
                app->anno.pen_color = c;
                save_app_config(app);
            }
            break;
        }

        case IDM_ANNO_WIDTH_THIN:   app->anno.pen_width = 2;  save_app_config(app); break;
        case IDM_ANNO_WIDTH_MED:    app->anno.pen_width = 4;  save_app_config(app); break;
        case IDM_ANNO_WIDTH_THICK:  app->anno.pen_width = 7;  save_app_config(app); break;
        case IDM_ANNO_WIDTH_MARKER: app->anno.pen_width = 16; save_app_config(app); break;

        case IDM_ANNO_BG_CUSTOM: {
            COLORREF c;
            Theme cur;
            get_doc_theme(app, &cur);
            if (pick_color_dialog(app, cur.bg, &c)) {
                anno_push_undo(&app->anno);
                app->anno.has_custom_bg = 1;
                app->anno.custom_bg = c;
                app->anno.dirty = 1;
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
                save_app_config(app);
            }
            break;
        }
        case IDM_ANNO_FG_CUSTOM: {
            COLORREF c;
            Theme cur;
            get_doc_theme(app, &cur);
            if (pick_color_dialog(app, cur.fg, &c)) {
                anno_push_undo(&app->anno);
                app->anno.has_custom_fg = 1;
                app->anno.custom_fg = c;
                app->anno.dirty = 1;
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
                save_app_config(app);
            }
            break;
        }
        case IDM_ANNO_BG_GREEN:
        case IDM_ANNO_BG_CREAM:
        case IDM_ANNO_BG_GRAY:
        case IDM_ANNO_BG_NAVY: {
            COLORREF presets[4] = {
                RGB(199, 237, 204), /* Eye-care green */
                RGB(251, 240, 217), /* Warm parchment */
                RGB(236, 239, 241), /* Soft gray */
                RGB(22, 32, 42)     /* Deep navy */
            };
            anno_push_undo(&app->anno);
            app->anno.has_custom_bg = 1;
            app->anno.custom_bg = presets[id - IDM_ANNO_BG_GREEN];
            app->anno.has_custom_fg = 0;
            app->anno.dirty = 1;
            invalidate_doc_full(app);
            InvalidateRect(app->hwnd_main, NULL, FALSE);
            save_app_config(app);
            break;
        }
        case IDM_ANNO_BG_RESET:
            if (app->anno.has_custom_bg || app->anno.has_custom_fg || app->anno.has_bg_img) {
                anno_push_undo(&app->anno);
                app->anno.has_custom_bg  = 0;
                app->anno.has_custom_fg  = 0;
                app->anno.has_bg_img     = 0;
                app->anno.bg_img_path[0] = 0;
                app->anno.dirty = 1;
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
                save_app_config(app);
            }
            break;
        case IDM_ANNO_BG_IMG_PICK:
            choose_bg_image_dialog(app);
            break;
        case IDM_ANNO_BG_IMG_CLEAR:
            if (app->anno.has_bg_img) {
                anno_push_undo(&app->anno);
                app->anno.has_bg_img = 0;
                app->anno.bg_img_path[0] = 0;
                app->anno.dirty = 1;
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
                save_app_config(app);
            }
            break;
        case IDM_ANNO_BGFIT_COVER:
        case IDM_ANNO_BGFIT_CONTAIN:
        case IDM_ANNO_BGFIT_STRETCH:
        case IDM_ANNO_BGFIT_TILE:
        case IDM_ANNO_BGFIT_CENTER: {
            AnnoBgFit nf = (AnnoBgFit)(id - IDM_ANNO_BGFIT_COVER);
            if (app->anno.bg_img_fit != nf) {
                anno_push_undo(&app->anno);
                app->anno.bg_img_fit = nf;
                app->anno.dirty = 1;
                invalidate_doc_full(app);
                save_app_config(app);
            }
            break;
        }
        case IDM_ANNO_BG_AUTO_PROC:
            anno_push_undo(&app->anno);
            app->anno.bg_img_auto = !app->anno.bg_img_auto;
            app->anno.dirty = 1;
            invalidate_doc_full(app);
            save_app_config(app);
            break;
        case IDM_ANNO_BG_OP_20:
        case IDM_ANNO_BG_OP_35:
        case IDM_ANNO_BG_OP_55:
        case IDM_ANNO_BG_OP_80:
        case IDM_ANNO_BG_OP_100: {
            static const int OPS[5] = { 20, 35, 55, 80, 100 };
            int nop = OPS[id - IDM_ANNO_BG_OP_20];
            if (app->anno.bg_img_opacity != nop) {
                anno_push_undo(&app->anno);
                app->anno.bg_img_opacity = nop;
                app->anno.dirty = 1;
                invalidate_doc_full(app);
                save_app_config(app);
            }
            break;
        }

        case IDM_ANNO_UNDO:
            if (anno_undo(&app->anno)) {
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
                save_app_config(app);
            }
            break;
        case IDM_ANNO_REDO:
            if (anno_redo(&app->anno)) {
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
                save_app_config(app);
            }
            break;
        case IDM_ANNO_CLEAR_STROKES:
            if (app->anno.stroke_count > 0) {
                anno_push_undo(&app->anno);
                anno_clear_strokes(&app->anno);
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
            }
            break;
        case IDM_ANNO_CLEAR_HL:
            if (app->anno.hl_count > 0) {
                anno_push_undo(&app->anno);
                anno_clear_highlights(&app->anno);
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
            }
            break;
        case IDM_ANNO_CLEAR_ALL:
            if (app->anno.hl_count > 0 || app->anno.stroke_count > 0) {
                anno_push_undo(&app->anno);
                anno_clear_all(&app->anno);
                invalidate_doc_full(app);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
            }
            break;
        case IDM_ANNO_SAVE_NOTE:    save_mdnote_dialog(app); break;
        case IDM_ANNO_IMPORT_NOTE:  import_mdnote_dialog(app); break;
        case IDM_ANNO_EXPORT_NOTES: export_anno_notes_dialog(app); break;

        /* Context-menu enhanced actions & 1-click color direct apply */
        case IDM_CTX_FIND_SEL:
            if (app->has_selection && app->sel_anchor != app->sel_end) {
                size_t slen = 0;
                WCHAR* sel = layout_copy_selection(&app->layout, app->sel_anchor, app->sel_end, &slen);
                if (sel) {
                    size_t i;
                    /* Take first line up to 120 chars for Find bar */
                    for (i = 0; i < slen && i < 120; i++) {
                        if (sel[i] == L'\r' || sel[i] == L'\n') { sel[i] = 0; break; }
                    }
                    if (slen > 120) sel[120] = 0;
                    if (sel[0]) {
                        xp_wcscpy_s(app->find_query, 256, sel);
                        open_find_bar(app);
                        SetWindowTextW(app->hwnd_find_edit, app->find_query);
                        run_find_query(app, 1);
                    }
                    xp_free(sel);
                }
            }
            break;
        case IDM_CTX_OPEN_LINK:
            if (app->ctx_link_idx >= 0) activate_link(app, app->ctx_link_idx);
            break;
        case IDM_CTX_COPY_CODE:
            if (app->doc && app->ctx_code_blk >= 0 && (uint32_t)app->ctx_code_blk < app->doc->block_count) {
                size_t clen = 0;
                WCHAR* code = layout_copy_code_block(app->doc, (uint32_t)app->ctx_code_blk, &clen);
                if (code) {
                    copy_wstr_to_clipboard(app->hwnd_main, code, clen);
                    xp_free(code);
                    app->copied_blk = app->ctx_code_blk;
                    SetTimer(app->hwnd_main, TIMER_COPIED, 1400, NULL);
                    invalidate_doc_full(app);
                }
            }
            break;
        case IDM_CTX_DIAG_TOGGLE_SRC:
            if (app->doc && app->ctx_diag_blk >= 0 && (uint32_t)app->ctx_diag_blk < app->doc->block_count) {
                app->doc->blocks[app->ctx_diag_blk].diag_show_source =
                    !app->doc->blocks[app->ctx_diag_blk].diag_show_source;
                relayout_document(app, 1);
            }
            break;
        case IDM_CTX_DIAG_VIEWER:
            if (app->ctx_diag_blk >= 0) diag_open_viewer_block(app, (uint32_t)app->ctx_diag_blk);
            break;
        case IDM_CTX_DIAG_COPY_SRC:
            if (app->doc && app->ctx_diag_blk >= 0 && (uint32_t)app->ctx_diag_blk < app->doc->block_count) {
                size_t clen = 0;
                WCHAR* code = layout_copy_code_block(app->doc, (uint32_t)app->ctx_diag_blk, &clen);
                if (code) {
                    copy_wstr_to_clipboard(app->hwnd_main, code, clen);
                    xp_free(code);
                    app->copied_blk = app->ctx_diag_blk;
                    SetTimer(app->hwnd_main, TIMER_COPIED, 1400, NULL);
                    invalidate_doc_full(app);
                }
            }
            break;
        case IDM_CTX_DIAG_COPY_IMG:
            if (app->ctx_diag_blk >= 0) diag_copy_image_block(app, (uint32_t)app->ctx_diag_blk);
            break;
        case IDM_CTX_DIAG_EXPORT_SVG:
            if (app->ctx_diag_blk >= 0) diag_export_svg_block(app, (uint32_t)app->ctx_diag_blk);
            break;
        case IDM_CTX_DIAG_EXPORT_PNG:
            if (app->ctx_diag_blk >= 0) diag_export_png_block(app, (uint32_t)app->ctx_diag_blk);
            break;
        case IDM_CTX_IMG_VIEWER:
            if (app->ctx_img_idx >= 0) img_open_viewer_idx(app, app->ctx_img_idx);
            break;
        case IDM_CTX_IMG_COPY:
            if (app->ctx_img_idx >= 0) img_copy_idx(app, app->ctx_img_idx);
            break;
        case IDM_CTX_IMG_SAVE_AS:
            if (app->ctx_img_idx >= 0) img_save_as_idx(app, app->ctx_img_idx);
            break;
        case IDM_CTX_HL_YELLOW:
        case IDM_CTX_HL_GREEN:
        case IDM_CTX_HL_BLUE:
        case IDM_CTX_HL_PINK:
        case IDM_CTX_HL_PURPLE: {
            COLORREF cols[5] = {
                RGB(255, 243, 163), RGB(198, 246, 213), RGB(190, 227, 248),
                RGB(254, 215, 226), RGB(233, 216, 253)
            };
            app->anno.hl_color = cols[id - IDM_CTX_HL_YELLOW];
            handle_command(app, IDM_ANNO_HL_APPLY);
            break;
        }
        case IDM_CTX_HL_CUSTOM_APPLY: {
            COLORREF c;
            if (pick_color_dialog(app, app->anno.hl_color, &c)) {
                app->anno.hl_color = c;
                handle_command(app, IDM_ANNO_HL_APPLY);
            }
            break;
        }
        case IDM_CTX_FG_RED:
        case IDM_CTX_FG_BLUE:
        case IDM_CTX_FG_GREEN:
        case IDM_CTX_FG_ORANGE:
        case IDM_CTX_FG_PURPLE:
        case IDM_CTX_FG_GRAY: {
            COLORREF cols[6] = {
                RGB(201, 42, 42), RGB(24, 100, 171), RGB(43, 138, 62),
                RGB(217, 72, 15), RGB(134, 46, 156), RGB(108, 117, 125)
            };
            app->anno.fg_color = cols[id - IDM_CTX_FG_RED];
            handle_command(app, IDM_ANNO_FG_APPLY);
            break;
        }
        case IDM_CTX_FG_CUSTOM_APPLY: {
            COLORREF c;
            if (pick_color_dialog(app, app->anno.fg_color, &c)) {
                app->anno.fg_color = c;
                handle_command(app, IDM_ANNO_FG_APPLY);
            }
            break;
        }

        /* Eyedropper picked-color assignment */
        case IDM_EYEDROP_SET_PEN:
            app->anno.pen_color = app->picked_col;
            app->anno.active_tool = ANNO_TOOL_PEN;
            InvalidateRect(app->hwnd_main, NULL, FALSE);
            save_app_config(app);
            break;
        case IDM_EYEDROP_SET_HL:
            app->anno.hl_color = app->picked_col;
            app->anno.active_tool = ANNO_TOOL_HIGHLIGHT;
            InvalidateRect(app->hwnd_main, NULL, FALSE);
            save_app_config(app);
            break;
        case IDM_EYEDROP_SET_FG:
            app->anno.fg_color = app->picked_col;
            app->anno.active_tool = ANNO_TOOL_SELECT;
            InvalidateRect(app->hwnd_main, NULL, FALSE);
            save_app_config(app);
            break;
        case IDM_EYEDROP_SET_BG:
            anno_push_undo(&app->anno);
            app->anno.has_custom_bg = 1;
            app->anno.custom_bg = app->picked_col;
            app->anno.dirty = 1;
            app->anno.active_tool = ANNO_TOOL_SELECT;
            invalidate_doc_full(app);
            InvalidateRect(app->hwnd_main, NULL, FALSE);
            save_app_config(app);
            break;
        case IDM_EYEDROP_COPY_HEX: {
            WCHAR hex[10];
            format_hex_w(app->picked_col, hex);
            copy_wstr_to_clipboard(app->hwnd_main, hex, 7);
            app->anno.active_tool = ANNO_TOOL_SELECT;
            update_menu_checks(app);
            InvalidateRect(app->hwnd_main, NULL, FALSE);
            break;
        }
    }
}

static void build_status_strings(const AppState* app, WCHAR* left, size_t lcap, WCHAR* right, size_t rcap) {
    WCHAR num[24];
    uint32_t anno_cnt = app->anno.hl_count + app->anno.stroke_count;
    left[0] = 0;
    right[0] = 0;

    if (app->doc && app->hover_link_idx >= 0 && (uint32_t)app->hover_link_idx < app->doc->link_count) {
        const DocLink* lk = &app->doc->links[app->hover_link_idx];
        xp_wcscpy_s(left, lcap, i18n_get(STR_STAT_LINK));
        xp_wcscat_s(left, lcap, app->doc->pool.data + lk->href_off);
    } else if (app->is_demo) {
        xp_wcscpy_s(left, lcap, i18n_get(STR_SHOWCASE_STATUS));
        xp_wcscat_s(left, lcap, L"  [");
        xp_wcscat_s(left, lcap, i18n_get(STR_STAT_READONLY));
        xp_wcscat_s(left, lcap, L"]");
    } else if (!app->file_path[0]) {
        xp_wcscpy_s(left, lcap, i18n_get(STR_UNTITLED));
    } else {
        xp_wcscpy_s(left, lcap, app->file_path);
    }
    if (app->is_dirty) {
        xp_wcscat_s(left, lcap, L"  [");
        xp_wcscat_s(left, lcap, i18n_get(STR_STAT_MODIFIED));
        xp_wcscat_s(left, lcap, L"]");
    }
    if (app->anno.active_tool != ANNO_TOOL_SELECT) {
        I18nId tid = STR_STAT_TOOL_HL;
        if (app->anno.active_tool == ANNO_TOOL_PEN)        tid = STR_STAT_TOOL_PEN;
        if (app->anno.active_tool == ANNO_TOOL_MARKER)     tid = STR_STAT_TOOL_MARKER;
        if (app->anno.active_tool == ANNO_TOOL_ERASER)     tid = STR_STAT_TOOL_ERASER;
        if (app->anno.active_tool == ANNO_TOOL_EYEDROPPER) tid = STR_STAT_TOOL_EYEDROP;
        xp_wcscat_s(left, lcap, L"  [");
        xp_wcscat_s(left, lcap, i18n_get(tid));
        xp_wcscat_s(left, lcap, L"]");
    }
    if (anno_cnt > 0 || app->anno.has_custom_bg || app->anno.has_custom_fg || app->anno.has_bg_img) {
        xp_wcscat_s(left, lcap, L"  [");
        xp_wcscat_s(left, lcap, i18n_get(STR_STAT_ANNO_TAG));
        xp_int_to_wstr((int)anno_cnt, num, 24);
        xp_wcscat_s(left, lcap, num);
        if (app->anno.dirty) xp_wcscat_s(left, lcap, L"*");
        xp_wcscat_s(left, lcap, L"]");
    }

    if (app->edit_mode == MODE_SPLIT) xp_wcscat_s(right, rcap, i18n_get(STR_STAT_MODE_SPLIT));
    else if (app->edit_mode == MODE_EDIT) xp_wcscat_s(right, rcap, i18n_get(STR_STAT_MODE_EDIT));
    else xp_wcscat_s(right, rcap, i18n_get(STR_STAT_MODE_READ));
    xp_wcscat_s(right, rcap, L"  |  ");

    if (app->doc) {
        int parse_ms = (app->doc->parse_us + 500) / 1000;
        int lay_ms   = (app->layout.layout_us + 500) / 1000;
        xp_wcscat_s(right, rcap, xp_encoding_name(app->encoding));
        xp_wcscat_s(right, rcap, L"  |  ");
        xp_int_to_wstr((int)app->doc->word_count, num, 24);
        xp_wcscat_s(right, rcap, num);
        xp_wcscat_s(right, rcap, i18n_get(STR_STAT_WORDS));
        xp_wcscat_s(right, rcap, L"  |  ");
        xp_int_to_wstr(parse_ms, num, 24);
        xp_wcscat_s(right, rcap, num);
        xp_wcscat_s(right, rcap, L"+");
        xp_int_to_wstr(lay_ms, num, 24);
        xp_wcscat_s(right, rcap, num);
        xp_wcscat_s(right, rcap, L" ms  |  ");
    }
    xp_wcscat_s(right, rcap, app->fc.use_builtin_math ? L"XPMath" : app->fc.sys_math_face);
    xp_wcscat_s(right, rcap, L"  |  ");
    xp_wcscat_s(right, rcap, get_theme_local_name(app->theme_id));
    xp_wcscat_s(right, rcap, L"  |  ");
    xp_int_to_wstr(app->zoom_pct, num, 24);
    xp_wcscat_s(right, rcap, num);
    xp_wcscat_s(right, rcap, L"%");
    if (app->auto_reload && !app->is_demo && app->file_path[0]) {
        xp_wcscat_s(right, rcap, L"  |  ");
        xp_wcscat_s(right, rcap, i18n_get(STR_STAT_WATCH));
    }
}

/* =========================================================================
 * Persistent Configuration Save (Portable .ini + %APPDATA% Fallback)
 * ========================================================================= */
static void save_app_config(AppState* app) {
    AppConfig* cfg;
    WINDOWPLACEMENT wp;
    if (!app || !app->config_ready) return;
    cfg = (AppConfig*)xp_calloc(1, sizeof(AppConfig));
    if (!cfg) return;
    config_init_defaults(cfg);

    if (app->hwnd_main && IsWindow(app->hwnd_main)) {
        memset(&wp, 0, sizeof(wp));
        wp.length = sizeof(wp);
        if (GetWindowPlacement(app->hwnd_main, &wp)) {
            cfg->has_win_rect  = 1;
            cfg->win_x         = wp.rcNormalPosition.left;
            cfg->win_y         = wp.rcNormalPosition.top;
            cfg->win_w         = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
            cfg->win_h         = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
            cfg->win_maximized = (wp.showCmd == SW_SHOWMAXIMIZED) ? 1 : 0;
        }
    }

    cfg->theme_id         = (int)app->theme_id;
    cfg->zoom_pct         = app->zoom_pct;
    cfg->show_sidebar     = app->show_sidebar ? 1 : 0;
    cfg->sidebar_w_96     = MulDiv(app->sidebar_w, 96, app->dpi > 0 ? app->dpi : 96);
    if (cfg->sidebar_w_96 < 140) cfg->sidebar_w_96 = 140;
    cfg->wide_mode        = app->wide_mode ? 1 : 0;
    cfg->auto_reload      = app->auto_reload ? 1 : 0;
    cfg->edit_split_pct   = app->edit_split_pct;
    cfg->use_builtin_math = app->fc.use_builtin_math ? 1 : 0;
    cfg->smooth_scroll    = app->smooth_scroll ? 1 : 0;

    cfg->has_lang = 1;
    cfg->lang_id  = (int)i18n_get_lang();
    xp_wcscpy_s(cfg->custom_lang_path, MAX_PATH, app->custom_lang_path);

    cfg->has_custom_bg  = app->anno.has_custom_bg;
    cfg->custom_bg      = app->anno.custom_bg;
    cfg->has_custom_fg  = app->anno.has_custom_fg;
    cfg->custom_fg      = app->anno.custom_fg;
    cfg->has_bg_img     = app->anno.has_bg_img;
    xp_wcscpy_s(cfg->bg_img_path, MAX_PATH, app->anno.bg_img_path);
    cfg->bg_img_fit     = (int)app->anno.bg_img_fit;
    cfg->bg_img_opacity = app->anno.bg_img_opacity;
    cfg->bg_img_auto    = app->anno.bg_img_auto;

    cfg->hl_color   = app->anno.hl_color;
    cfg->fg_color   = app->anno.fg_color;
    cfg->pen_color  = app->anno.pen_color;
    cfg->pen_width  = app->anno.pen_width;
    cfg->auto_align = app->anno.auto_align;
    memcpy(cfg->custom_colors, app->custom_colors, sizeof(cfg->custom_colors));

    if (!app->is_demo && app->file_path[0]) {
        xp_wcscpy_s(cfg->last_file, MAX_PATH, app->file_path);
        cfg->last_scroll_y = app->scroll_y;
    } else {
        cfg->last_file[0]  = 0;
        cfg->last_scroll_y = 0;
    }

    config_save_default(app->hinst, cfg);
    xp_free(cfg);
}

/* =========================================================================
 * Main Window Proc
 * ========================================================================= */
static LRESULT CALLBACK main_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppState* app = g_app;
    switch (msg) {
        case WM_CREATE: {
            HDC hdc;
            int init_sw = app->init_sidebar_w_96 > 0 ? app->init_sidebar_w_96 : 230;
            app->hwnd_main = hwnd;
            app->dpi = xp_get_window_dpi(hwnd);
            app->sidebar_w = MulDiv(init_sw, app->dpi, 96);

            hdc = GetDC(hwnd);
            font_cache_init(&app->fc, hdc, app->dpi, app->zoom_pct);
            font_cache_set_builtin_math(&app->fc, app->init_use_builtin_math);
            ReleaseDC(hwnd, hdc);

            app->hwnd_sidebar = CreateWindowExW(0, CLS_SIDEBAR, L"", WS_CHILD | WS_VISIBLE,
                                                0, 0, 220, 400, hwnd, NULL, app->hinst, NULL);
            app->hwnd_editor  = CreateWindowExW(0, L"EDIT", L"",
                                                WS_CHILD | WS_VSCROLL | WS_HSCROLL |
                                                ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN,
                                                225, 0, 400, 400, hwnd, (HMENU)IDC_EDITOR, app->hinst, NULL);
            app->hwnd_doc     = CreateWindowExW(0, CLS_DOC, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                                225, 0, 600, 400, hwnd, NULL, app->hinst, NULL);
            app->hwnd_find    = CreateWindowExW(0, CLS_FIND, L"", WS_CHILD,
                                                225, 0, 600, 36, hwnd, NULL, app->hinst, NULL);

            app->hwnd_find_edit  = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                                   WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                                   0, 0, 200, 24, app->hwnd_find, (HMENU)IDC_FIND_EDIT, app->hinst, NULL);
            app->hwnd_find_count = CreateWindowExW(0, L"STATIC", L"",
                                                   WS_CHILD | WS_VISIBLE | SS_CENTER,
                                                   0, 0, 60, 20, app->hwnd_find, (HMENU)IDC_FIND_COUNT, app->hinst, NULL);
            app->hwnd_find_prev  = CreateWindowExW(0, L"BUTTON", i18n_get(STR_FIND_PREV_BTN),
                                                   WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                                   0, 0, 56, 24, app->hwnd_find, (HMENU)IDC_FIND_PREV, app->hinst, NULL);
            app->hwnd_find_next  = CreateWindowExW(0, L"BUTTON", i18n_get(STR_FIND_NEXT_BTN),
                                                   WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                                   0, 0, 56, 24, app->hwnd_find, (HMENU)IDC_FIND_NEXT, app->hinst, NULL);
            app->hwnd_find_close = CreateWindowExW(0, L"BUTTON", L"X",
                                                   WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                                   0, 0, 28, 24, app->hwnd_find, (HMENU)IDC_FIND_CLOSE, app->hinst, NULL);

            recreate_ui_fonts(app);

            /* Remove 32KB edit limit on WinNT/XP+ and add crisp text margins */
            SendMessageW(app->hwnd_editor, EM_SETLIMITTEXT, 0, 0);
            SendMessageW(app->hwnd_editor, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(14, 14));

            app->orig_find_proc   = (WNDPROC)SetWindowLongPtrW(app->hwnd_find_edit, GWLP_WNDPROC, (LONG_PTR)find_edit_proc);
            app->orig_editor_proc = (WNDPROC)SetWindowLongPtrW(app->hwnd_editor, GWLP_WNDPROC, (LONG_PTR)editor_edit_proc);

            apply_menu_theme(app);
            xp_set_dark_titlebar(hwnd, theme_get(app->theme_id)->is_dark);
            xp_set_control_dark_theme(app->hwnd_editor, theme_get(app->theme_id)->is_dark);
            xp_set_control_dark_theme(app->hwnd_find_edit, theme_get(app->theme_id)->is_dark);

            DragAcceptFiles(hwnd, TRUE);
            SetTimer(hwnd, TIMER_WATCH, 500, NULL);
            return 0;
        }

        case WM_UAHDRAWMENU: {
            XpUahMenu* uah = (XpUahMenu*)lp;
            MENUBARINFO mbi;
            RECT wrc;
            memset(&mbi, 0, sizeof(mbi));
            mbi.cbSize = sizeof(mbi);
            if (uah && uah->hdc && GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi) && GetWindowRect(hwnd, &wrc)) {
                const Theme* th = theme_get(app->theme_id);
                RECT rc_bar;
                HBRUSH br;
                rc_bar.left   = mbi.rcBar.left   - wrc.left;
                rc_bar.top    = mbi.rcBar.top    - wrc.top;
                rc_bar.right  = mbi.rcBar.right  - wrc.left;
                rc_bar.bottom = mbi.rcBar.bottom - wrc.top + 1;
                br = CreateSolidBrush(th->status_bg);
                FillRect(uah->hdc, &rc_bar, br);
                DeleteObject(br);
                return 0;
            }
            break;
        }

        case WM_NCPAINT: {
            LRESULT res = DefWindowProcW(hwnd, msg, wp, lp);
            paint_menubar_nc_chrome(app, hwnd);
            return res;
        }

        case WM_NCACTIVATE: {
            LRESULT res = DefWindowProcW(hwnd, msg, wp, lp);
            paint_menubar_nc_chrome(app, hwnd);
            return res;
        }

        case WM_INITMENUPOPUP:
            if (!HIWORD(lp)) update_menu_checks(app);
            return 0;

        case WM_EXITMENULOOP:
            paint_menubar_nc_chrome(app, hwnd);
            break;

        case WM_MEASUREITEM: {
            MEASUREITEMSTRUCT* mis = (MEASUREITEMSTRUCT*)lp;
            if (mis && mis->CtlType == ODT_MENU) {
                handle_menu_measure_item(app, hwnd, mis);
                return TRUE;
            }
            break;
        }

        case WM_DRAWITEM: {
            DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lp;
            if (dis && dis->CtlType == ODT_MENU) {
                handle_menu_draw_item(app, dis);
                return TRUE;
            }
            break;
        }

        case WM_MENUCHAR:
            return handle_menu_char((HMENU)lp, (WCHAR)LOWORD(wp));

        case WM_CTLCOLOREDIT: {
            if ((HWND)lp == app->hwnd_editor) {
                HDC hdc = (HDC)wp;
                const Theme* th = theme_get(app->theme_id);
                SetTextColor(hdc, th->fg);
                SetBkColor(hdc, th->code_bg);
                if (!app->hbr_editor || app->editor_bg_col != th->code_bg) {
                    if (app->hbr_editor) DeleteObject(app->hbr_editor);
                    app->hbr_editor = CreateSolidBrush(th->code_bg);
                    app->editor_bg_col = th->code_bg;
                }
                return (LRESULT)app->hbr_editor;
            }
            break;
        }

        case WM_ENTERSIZEMOVE:
            app->in_size_move = 1;
            return 0;

        case WM_EXITSIZEMOVE:
            app->in_size_move = 0;
            finish_interactive_resize(app);
            return 0;

        case WM_SIZE:
            if (app->zoom_commit_pending) commit_zoom(app);
            arrange_children(app);
            return 0;

        case WM_DPICHANGED: {
            RECT* prc = (RECT*)lp;
            app->dpi = HIWORD(wp);
            font_cache_reset(&app->fc, app->dpi, app->zoom_pct);
            recreate_ui_fonts(app);
            SetWindowPos(hwnd, NULL, prc->left, prc->top,
                         prc->right - prc->left, prc->bottom - prc->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            arrange_children(app);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            int status_h = get_status_h(app);
            int split_w = get_splitter_w(app);
            const Theme* th = theme_get(app->theme_id);
            GetClientRect(hwnd, &rc);

            /* Sidebar splitter */
            if (app->show_sidebar) {
                RECT src = { app->sidebar_w, 0, app->sidebar_w + split_w, rc.bottom - status_h };
                HBRUSH br = CreateSolidBrush(th->sidebar_border);
                FillRect(hdc, &src, br);
                DeleteObject(br);
            }
            /* Editor / Live Preview splitter */
            if (app->edit_mode == MODE_SPLIT && app->ed_split_x >= 0) {
                RECT erc = { app->ed_split_x, 0, app->ed_split_x + split_w, rc.bottom - status_h };
                HBRUSH br = CreateSolidBrush(th->sidebar_border);
                FillRect(hdc, &erc, br);
                DeleteObject(br);
            }

            /* Double-buffered bottom status bar */
            if (rc.bottom > status_h) {
                WCHAR lbuf[MAX_PATH + 64];
                WCHAR rbuf[256];
                HDC mem = render_surface_begin(&app->surf_status, hdc, rc.right, status_h);
                build_status_strings(app, lbuf, MAX_PATH + 64, rbuf, 256);
                render_statusbar(mem, rc.right, status_h, th, &app->fc, lbuf, rbuf);
                render_surface_present(&app->surf_status, hdc, 0, rc.bottom - status_h, rc.right, status_h);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_LBUTTONDOWN: {
            int x = (short)LOWORD(lp);
            int split_w = get_splitter_w(app);
            if (app->show_sidebar && x >= app->sidebar_w - 2 && x <= app->sidebar_w + split_w + 2) {
                app->dragging_split = 1;
                SetCapture(hwnd);
                return 0;
            }
            if (app->edit_mode == MODE_SPLIT && app->ed_split_x >= 0 &&
                x >= app->ed_split_x - 2 && x <= app->ed_split_x + split_w + 2) {
                app->dragging_split = 2;
                SetCapture(hwnd);
                return 0;
            }
            break;
        }

        case WM_MOUSEMOVE: {
            int x = (short)LOWORD(lp);
            int split_w = get_splitter_w(app);
            RECT rc;
            GetClientRect(hwnd, &rc);
            if (app->dragging_split == 1) {
                if (x < MulDiv(140, app->dpi, 96)) x = MulDiv(140, app->dpi, 96);
                if (x > rc.right / 2) x = rc.right / 2;
                if (x != app->sidebar_w) {
                    app->sidebar_w = x;
                    arrange_children(app);
                }
                SetCursor(LoadCursorW(NULL, IDC_SIZEWE));
                return 0;
            } else if (app->dragging_split == 2) {
                int work_x = app->show_sidebar ? (app->sidebar_w + split_w) : get_rail_w(app);
                int work_w = rc.right - work_x - split_w;
                if (work_w > 240) {
                    int pct = MulDiv(x - work_x, 100, work_w);
                    if (pct < 20) pct = 20;
                    if (pct > 80) pct = 80;
                    if (pct != app->edit_split_pct) {
                        app->edit_split_pct = pct;
                        arrange_children(app);
                    }
                }
                SetCursor(LoadCursorW(NULL, IDC_SIZEWE));
                return 0;
            } else if ((app->show_sidebar && x >= app->sidebar_w - 2 && x <= app->sidebar_w + split_w + 2) ||
                       (app->edit_mode == MODE_SPLIT && app->ed_split_x >= 0 &&
                        x >= app->ed_split_x - 2 && x <= app->ed_split_x + split_w + 2)) {
                SetCursor(LoadCursorW(NULL, IDC_SIZEWE));
                return 0;
            }
            break;
        }

        case WM_LBUTTONUP:
            if (app->dragging_split) {
                app->dragging_split = 0;
                ReleaseCapture();
                finish_interactive_resize(app);
                schedule_save_config(app);
                return 0;
            }
            break;

        case WM_CAPTURECHANGED:
            if (app->dragging_split) {
                app->dragging_split = 0;
                finish_interactive_resize(app);
            }
            break;

        case WM_DROPFILES: {
            HDROP hdrop = (HDROP)wp;
            WCHAR path[MAX_PATH];
            if (DragQueryFileW(hdrop, 0, path, MAX_PATH) > 0) {
                size_t pl = xp_wcslen(path);
                if (pl > 7 && xp_wcsicmp(path + pl - 7, L".mdnote") == 0) {
                    import_mdnote_path(app, path);
                } else if ((pl > 4 && (xp_wcsicmp(path + pl - 4, L".png") == 0 ||
                                       xp_wcsicmp(path + pl - 4, L".jpg") == 0 ||
                                       xp_wcsicmp(path + pl - 4, L".bmp") == 0 ||
                                       xp_wcsicmp(path + pl - 4, L".gif") == 0)) ||
                           (pl > 5 && xp_wcsicmp(path + pl - 5, L".jpeg") == 0)) {
                    set_bg_image_path(app, path);
                } else {
                    load_file(app, path, 0, 1);
                }
            }
            DragFinish(hdrop);
            return 0;
        }

        case WM_TIMER:
            if (wp == TIMER_ZOOM_COMMIT) {
                commit_zoom(app);
                return 0;
            }
            if (wp == TIMER_SMOOTH_SCROLL) {
                tick_smooth_scroll(app);
                return 0;
            }
            if (wp == TIMER_RELAYOUT) {
                KillTimer(hwnd, TIMER_RELAYOUT);
                if (app->relayout_pending) {
                    app->relayout_pending = 0;
                    app->last_relayout_tick = 0;
                    relayout_document(app, 0);
                }
                return 0;
            }
            if (wp == TIMER_SETTLE) {
                KillTimer(hwnd, TIMER_SETTLE);
                if (!app->in_size_move && !app->dragging_split) {
                    finish_interactive_resize(app);
                }
                return 0;
            }
            if (wp == TIMER_SAVE_CFG) {
                KillTimer(hwnd, TIMER_SAVE_CFG);
                if (app->config_save_pending) {
                    app->config_save_pending = 0;
                    save_app_config(app);
                }
                return 0;
            }
            if (wp == TIMER_PREVIEW) {
                KillTimer(hwnd, TIMER_PREVIEW);
                if (app->edit_mode != MODE_READ) {
                    sync_buffer_from_editor(app);
                    parse_current_buffer(app, 1);
                }
                return 0;
            }
            if (wp == TIMER_WATCH) {
                if (app->auto_reload && !app->is_demo && !app->is_dirty && app->file_path[0]) {
                    WIN32_FILE_ATTRIBUTE_DATA fad;
                    if (GetFileAttributesExW(app->file_path, GetFileExInfoStandard, &fad)) {
                        if (fad.ftLastWriteTime.dwLowDateTime != app->file_mtime.dwLowDateTime ||
                            fad.ftLastWriteTime.dwHighDateTime != app->file_mtime.dwHighDateTime ||
                            fad.nFileSizeLow != app->file_size_lo) {
                            load_file(app, app->file_path, 1, 0);
                        }
                    }
                }
                return 0;
            }
            if (wp == TIMER_COPIED) {
                KillTimer(hwnd, TIMER_COPIED);
                app->copied_blk = -1;
                invalidate_doc_full(app);
                return 0;
            }
            break;

        case WM_COMMAND:
            if (LOWORD(wp) == IDC_EDITOR && HIWORD(wp) == EN_CHANGE) {
                if (!app->syncing_editor && !app->is_demo) {
                    if (!app->is_dirty) {
                        app->is_dirty = 1;
                        update_title(app);
                        InvalidateRect(app->hwnd_main, NULL, FALSE);
                    }
                    /* Adaptive live preview debounce; skip hidden preview re-layout in full-screen Edit Mode */
                    if (app->edit_mode == MODE_SPLIT) {
                        UINT delay_ms = (app->raw_len > 262144) ? 260u : ((app->raw_len > 65536) ? 160u : 100u);
                        SetTimer(hwnd, TIMER_PREVIEW, delay_ms, NULL);
                    } else if (app->edit_mode == MODE_EDIT && app->show_sidebar) {
                        SetTimer(hwnd, TIMER_PREVIEW, 450u, NULL);
                    }
                }
                return 0;
            }
            handle_command(app, LOWORD(wp));
            return 0;

        case WM_SYSKEYDOWN:
            if (wp == VK_LEFT)  { handle_command(app, IDM_NAV_BACK); return 0; }
            if (wp == VK_RIGHT) { handle_command(app, IDM_NAV_FORWARD); return 0; }
            break;

        case WM_KEYDOWN: {
            int ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            RECT rc;
            int view_h;
            GetClientRect(app->hwnd_doc, &rc);
            view_h = rc.bottom - rc.top;

            if (ctrl) {
                switch (wp) {
                    case 'N': handle_command(app, IDM_FILE_NEW); return 0;
                    case 'O': handle_command(app, IDM_FILE_OPEN); return 0;
                    case 'S': handle_command(app, shift ? IDM_FILE_SAVE_AS : IDM_FILE_SAVE); return 0;
                    case 'E': handle_command(app, IDM_FILE_EXPORT_HTML); return 0;
                    case 'P': handle_command(app, IDM_FILE_PRINT); return 0;
                    case 'M':
                        if (shift) { handle_command(app, IDM_ANNO_SAVE_NOTE); return 0; }
                        handle_command(app, app->edit_mode == MODE_SPLIT ? IDM_EDIT_MODE_READ : IDM_EDIT_MODE_SPLIT);
                        return 0;
                    case 'I':
                        if (shift) { handle_command(app, IDM_ANNO_IMPORT_NOTE); return 0; }
                        break;
                    case 'Z':
                        handle_command(app, IDM_ANNO_UNDO);
                        return 0;
                    case 'Y':
                        handle_command(app, IDM_ANNO_REDO);
                        return 0;
                    case 'H': handle_command(app, IDM_ANNO_HL_APPLY); return 0;
                    case 'C':
                        handle_command(app, shift ? IDM_ANNO_FG_APPLY : IDM_EDIT_COPY);
                        return 0;
                    case 'A': handle_command(app, IDM_EDIT_SELECT_ALL); return 0;
                    case 'F': handle_command(app, IDM_EDIT_FIND); return 0;
                    case 'B': handle_command(app, IDM_VIEW_SIDEBAR); return 0;
                    case 'T': handle_command(app, IDM_VIEW_THEME_CYCLE); return 0;
                    case 'W': handle_command(app, IDM_VIEW_WIDE); return 0;
                    case 'U': handle_command(app, IDM_VIEW_SOURCE); return 0;
                    case VK_OEM_PLUS:
                    case VK_ADD:      handle_command(app, IDM_VIEW_ZOOM_IN); return 0;
                    case VK_OEM_MINUS:
                    case VK_SUBTRACT: handle_command(app, IDM_VIEW_ZOOM_OUT); return 0;
                    case '0':
                    case VK_NUMPAD0:  handle_command(app, IDM_VIEW_ZOOM_RESET); return 0;
                }
            }
            switch (wp) {
                case VK_F2:     handle_command(app, app->edit_mode == MODE_READ ? IDM_EDIT_MODE_SPLIT : IDM_EDIT_MODE_READ); return 0;
                case VK_F5:     handle_command(app, IDM_FILE_RELOAD); return 0;
                case VK_F3:     handle_command(app, shift ? IDM_EDIT_FIND_PREV : IDM_EDIT_FIND_NEXT); return 0;
                case VK_ESCAPE:
                    if (app->show_find) close_find_bar(app);
                    else if (app->anno.active_tool != ANNO_TOOL_SELECT) handle_command(app, IDM_ANNO_TOOL_SELECT);
                    return 0;
                case VK_UP:     scroll_doc_smooth_by(app, -font_scale_px(&app->fc, 64)); return 0;
                case VK_DOWN:   scroll_doc_smooth_by(app, font_scale_px(&app->fc, 64)); return 0;
                case VK_PRIOR:  scroll_doc_smooth_by(app, -(view_h - 48)); return 0;
                case VK_NEXT:   scroll_doc_smooth_by(app, view_h - 48); return 0;
                case VK_SPACE:  scroll_doc_smooth_by(app, shift ? -(view_h - 48) : (view_h - 48)); return 0;
                case VK_HOME:   scroll_doc_smooth_to(app, 0); return 0;
                case VK_END:    scroll_doc_smooth_to(app, app->layout.total_height); return 0;
            }
            break;
        }

        case WM_CLOSE:
            if (!confirm_discard_unsaved(app)) return 0;
            KillTimer(hwnd, TIMER_SAVE_CFG);
            app->config_save_pending = 0;
            save_app_config(app);
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            viewer_close_all();
            KillTimer(hwnd, TIMER_WATCH);
            KillTimer(hwnd, TIMER_COPIED);
            KillTimer(hwnd, TIMER_PREVIEW);
            KillTimer(hwnd, TIMER_SMOOTH_SCROLL);
            KillTimer(hwnd, TIMER_RELAYOUT);
            KillTimer(hwnd, TIMER_SETTLE);
            KillTimer(hwnd, TIMER_SAVE_CFG);
            KillTimer(hwnd, TIMER_ZOOM_COMMIT);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* =========================================================================
 * Entry Point (Zero-CRT WinMainCRTStartup)
 * ========================================================================= */
static int app_main(HINSTANCE hinst) {
    WNDCLASSEXW wc;
    MSG msg;
    int argc = 0;
    WCHAR** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    AppState* app;
    AppConfig* cfg;
    int win_x = CW_USEDEFAULT, win_y = CW_USEDEFAULT, win_w = 1180, win_h = 780;
    int win_max = 0;

    xp_init_dpi_awareness();
    i18n_init();
    fonts_init_embedded(hinst);
    xp_img_init();

    app = (AppState*)xp_calloc(1, sizeof(AppState));
    cfg = (AppConfig*)xp_calloc(1, sizeof(AppConfig));
    if (!app || !cfg) {
        xp_free(app);
        xp_free(cfg);
        if (argv) LocalFree(argv);
        xp_img_shutdown();
        fonts_shutdown();
        i18n_free();
        return 1;
    }
    config_load_default(hinst, cfg);

    /* Restore saved UI language before building the menu bar */
    if (cfg->has_lang) {
        if (cfg->lang_id == LANG_CUSTOM && cfg->custom_lang_path[0] &&
            i18n_load_file(cfg->custom_lang_path) > 0) {
            xp_wcscpy_s(app->custom_lang_path, MAX_PATH, cfg->custom_lang_path);
        } else if (cfg->lang_id >= 0 && cfg->lang_id < LANG_BUILTIN_COUNT) {
            i18n_set_lang((LangId)cfg->lang_id);
        }
    }

    g_app = app;
    app->hinst                 = hinst;
    app->dpi                   = 96;
    app->zoom_pct              = cfg->zoom_pct;
    app->layout_zoom_pct       = cfg->zoom_pct;
    app->theme_id              = (ThemeId)cfg->theme_id;
    app->show_sidebar          = cfg->show_sidebar;
    app->init_sidebar_w_96     = cfg->sidebar_w_96;
    app->init_use_builtin_math = cfg->use_builtin_math;
    app->wide_mode             = cfg->wide_mode;
    app->source_mode           = 0;
    app->smooth_scroll         = cfg->smooth_scroll ? 1 : 0;
    app->auto_reload           = cfg->auto_reload;
    app->edit_mode             = MODE_READ;
    app->edit_split_pct        = cfg->edit_split_pct;
    app->hover_vis_toc         = -1;
    app->hover_link_idx        = -1;
    app->hover_copy_blk        = -1;
    app->copied_blk            = -1;
    app->hover_diag_blk        = -1;
    app->hover_diag_btn        = DIAG_BTN_NONE;
    app->ctx_link_idx          = -1;
    app->ctx_code_blk          = -1;
    app->ctx_diag_blk          = -1;
    app->ctx_img_idx           = -1;
    app->cur_match             = -1;
    app->hist_pos              = -1;
    app->ed_split_x            = -1;
    app->last_active_toc       = -2;
    app->doc_dirty             = 1;
    app->doc_dirty_full        = 1;

    anno_init(&app->anno);
    app->anno.hl_color       = cfg->hl_color;
    app->anno.fg_color       = cfg->fg_color;
    app->anno.pen_color      = cfg->pen_color;
    app->anno.pen_width      = cfg->pen_width;
    app->anno.auto_align     = cfg->auto_align;
    app->anno.has_custom_bg  = cfg->has_custom_bg;
    app->anno.custom_bg      = cfg->custom_bg;
    app->anno.has_custom_fg  = cfg->has_custom_fg;
    app->anno.custom_fg      = cfg->custom_fg;
    app->anno.bg_img_fit     = (AnnoBgFit)cfg->bg_img_fit;
    app->anno.bg_img_opacity = cfg->bg_img_opacity;
    app->anno.bg_img_auto    = cfg->bg_img_auto;
    if (cfg->has_bg_img && cfg->bg_img_path[0] &&
        GetFileAttributesW(cfg->bg_img_path) != INVALID_FILE_ATTRIBUTES) {
        app->anno.has_bg_img = 1;
        xp_wcscpy_s(app->anno.bg_img_path, MAX_PATH, cfg->bg_img_path);
    }
    memcpy(app->custom_colors, cfg->custom_colors, sizeof(app->custom_colors));

    /* Validate saved window bounds against current virtual desktop (prevents off-screen windows!) */
    if (cfg->has_win_rect && cfg->win_w >= 400 && cfg->win_h >= 300) {
        int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
        int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
        int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        if (vw < 640) vw = GetSystemMetrics(SM_CXSCREEN);
        if (vh < 480) vh = GetSystemMetrics(SM_CYSCREEN);
        if (cfg->win_x + cfg->win_w > vx + 80 && cfg->win_x < vx + vw - 80 &&
            cfg->win_y + 60 > vy && cfg->win_y < vy + vh - 60) {
            win_x = cfg->win_x;
            win_y = cfg->win_y;
            win_w = cfg->win_w;
            win_h = cfg->win_h;
        }
    }
    win_max = cfg->win_maximized;
    layout_init(&app->layout);
    render_surface_init(&app->surf_doc);
    render_surface_init(&app->surf_side);
    render_surface_init(&app->surf_status);
    render_surface_init(&app->surf_badge);
    render_bg_cache_init(&app->bg_cache);

    memset(&wc, 0, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.style         = 0;
    wc.lpfnWndProc   = main_wnd_proc;
    wc.hInstance     = hinst;
    wc.hIcon         = LoadIconW(hinst, MAKEINTRESOURCEW(1));
    wc.hIconSm       = LoadIconW(hinst, MAKEINTRESOURCEW(1));
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = CLS_MAIN;
    RegisterClassExW(&wc);

    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = sidebar_proc;
    wc.hIcon         = NULL;
    wc.hIconSm       = NULL;
    wc.lpszClassName = CLS_SIDEBAR;
    RegisterClassExW(&wc);

    wc.style         = CS_DBLCLKS;
    wc.lpfnWndProc   = doc_view_proc;
    wc.hCursor       = LoadCursorW(NULL, IDC_IBEAM);
    wc.lpszClassName = CLS_DOC;
    RegisterClassExW(&wc);

    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = find_bar_proc;
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = CLS_FIND;
    RegisterClassExW(&wc);

    wc.lpfnWndProc   = about_wnd_proc;
    wc.hIcon         = LoadIconW(hinst, MAKEINTRESOURCEW(1));
    wc.hIconSm       = LoadIconW(hinst, MAKEINTRESOURCEW(1));
    wc.lpszClassName = CLS_ABOUT;
    RegisterClassExW(&wc);

    app->hmenu = create_main_menu(app);
    app->hwnd_main = CreateWindowExW(
        0, CLS_MAIN, i18n_get(STR_APP_NAME),
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        win_x, win_y, win_w, win_h,
        NULL, app->hmenu, hinst, NULL);

    if (!app->hwnd_main) {
        xp_free(cfg);
        if (argv) LocalFree(argv);
        xp_img_shutdown();
        fonts_shutdown();
        i18n_free();
        return 1;
    }

    if (argv && argc >= 2 && argv[1][0] != L'-') {
        if (!load_file(app, argv[1], 0, 0)) {
            load_demo(app, 0);
        }
    } else if (cfg->last_file[0] && GetFileAttributesW(cfg->last_file) != INVALID_FILE_ATTRIBUTES) {
        if (load_file(app, cfg->last_file, 0, 0)) {
            if (cfg->last_scroll_y > 0) scroll_doc_to(app, cfg->last_scroll_y);
        } else {
            load_demo(app, 0);
        }
    } else {
        load_demo(app, 0);
    }
    xp_free(cfg);
    if (argv) LocalFree(argv);

    update_menu_checks(app);
    ShowWindow(app->hwnd_main, win_max ? SW_SHOWMAXIMIZED : SW_SHOWDEFAULT);
    UpdateWindow(app->hwnd_main);
    SetFocus(app->hwnd_doc);
    app->config_ready = 1;

    for (;;) {
        if (app->scroll_anim_active || app->side_scroll_anim_active) {
            while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) goto main_msg_done;
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if (app->scroll_anim_active || app->side_scroll_anim_active) {
                tick_smooth_scroll(app);
                if (app->hwnd_doc && (app->doc_dirty || app->doc_scroll_dirty)) {
                    UpdateWindow(app->hwnd_doc);
                }
                if (app->hwnd_sidebar && app->side_scroll_anim_active) {
                    UpdateWindow(app->hwnd_sidebar);
                }
                if (!xp_dwm_flush()) Sleep(8);
            }
        } else {
            if (GetMessageW(&msg, NULL, 0, 0) <= 0) break;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
main_msg_done:

    /* Clean teardown */
    if (app->hfont_ctrl) DeleteObject(app->hfont_ctrl);
    if (app->hfont_editor) DeleteObject(app->hfont_editor);
    if (app->hbr_editor) DeleteObject(app->hbr_editor);
    if (app->hbr_menubar) DeleteObject(app->hbr_menubar);
    if (app->hbr_menupopup) DeleteObject(app->hbr_menupopup);
    if (app->hbr_find_edit) DeleteObject(app->hbr_find_edit);
    if (app->hbr_find_static) DeleteObject(app->hbr_find_static);
    anno_free(&app->anno);
    xp_free(app->toc_collapsed);
    xp_free(app->matches);
    xp_free(app->raw_utf8);
    render_img_cache_clear();
    md_doc_free(app->doc);
    layout_free(&app->layout);
    font_cache_free(&app->fc);
    render_surface_free(&app->surf_doc);
    render_surface_free(&app->surf_side);
    render_surface_free(&app->surf_status);
    render_surface_free(&app->surf_badge);
    render_bg_cache_free(&app->bg_cache);
    render_cleanup_resources();
    math_cache_clear();
    xp_free(app);
    xp_img_shutdown();
    fonts_shutdown();
    i18n_free();
    return (int)msg.wParam;
}

void __stdcall WinMainCRTStartup(void) {
    int code = app_main(GetModuleHandleW(NULL));
    ExitProcess((UINT)code);
}
