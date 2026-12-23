#include "xp_crt.h"
#include "md_doc.h"
#include "theme.h"
#include "layout.h"
#include "render.h"
#include "i18n.h"
#include "demo_md.h"

#include <commdlg.h>
#include <shellapi.h>

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif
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

    /* Direct 1-click quick items on the native Win32 Menu Bar (right-aligned) */
    IDM_BAR_OPEN = 1601,
    IDM_BAR_SAVE,
    IDM_BAR_READ,
    IDM_BAR_SPLIT,
    IDM_BAR_EDIT,
    IDM_BAR_THEME,
    IDM_BAR_FIND,

    IDC_FIND_EDIT = 2001,
    IDC_FIND_PREV,
    IDC_FIND_NEXT,
    IDC_FIND_CLOSE,
    IDC_FIND_COUNT,
    IDC_EDITOR,

    TIMER_WATCH   = 3001,
    TIMER_COPIED  = 3002,
    TIMER_PREVIEW = 3003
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

    int           dpi;
    int           zoom_pct;
    ThemeId       theme_id;
    int           show_sidebar;
    int           sidebar_w;
    int           wide_mode;
    int           source_mode;
    int           auto_reload;
    int           show_find;
    EditMode      edit_mode;
    int           edit_split_pct; /* 20..80 */

    /* Current file state */
    WCHAR         file_path[MAX_PATH];
    int           is_demo;
    int           is_dirty;
    int           syncing_editor;
    XpEncoding    encoding;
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

    /* Collapsible TOC tree state */
    uint8_t*      toc_collapsed;
    uint32_t      toc_collapsed_cap;

    /* Interaction state */
    int           scroll_y;
    int           side_scroll_y;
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
    int32_t       ctx_link_idx;
    POINT         down_pt;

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

static void recreate_ui_fonts(AppState* app) {
    int ed_px = font_scale_px(&app->fc, 14);
    if (ed_px < 10) ed_px = 10;
    if (app->hfont_ctrl) DeleteObject(app->hfont_ctrl);
    if (app->hfont_editor) DeleteObject(app->hfont_editor);

    app->hfont_ctrl = CreateFontW(-MulDiv(13, app->dpi, 96), 0, 0, 0, FW_NORMAL, 0, 0, 0,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, app->fc.sans_face);
    app->hfont_editor = CreateFontW(-ed_px, 0, 0, 0, FW_NORMAL, 0, 0, 0,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, app->fc.mono_face);

    if (app->hfont_ctrl && app->hwnd_find_edit) {
        SendMessageW(app->hwnd_find_edit,  WM_SETFONT, (WPARAM)app->hfont_ctrl, TRUE);
        SendMessageW(app->hwnd_find_count, WM_SETFONT, (WPARAM)app->hfont_ctrl, TRUE);
        SendMessageW(app->hwnd_find_prev,  WM_SETFONT, (WPARAM)app->hfont_ctrl, TRUE);
        SendMessageW(app->hwnd_find_next,  WM_SETFONT, (WPARAM)app->hfont_ctrl, TRUE);
        SendMessageW(app->hwnd_find_close, WM_SETFONT, (WPARAM)app->hfont_ctrl, TRUE);
    }
    if (app->hfont_editor && app->hwnd_editor) {
        SendMessageW(app->hwnd_editor, WM_SETFONT, (WPARAM)app->hfont_editor, TRUE);
    }
}

/* =========================================================================
 * Menu Builder (Dynamically Rebuilt on Language Switch!)
 * ========================================================================= */
static HMENU create_main_menu(void) {
    HMENU mb = CreateMenu();
    HMENU mf = CreatePopupMenu();
    HMENU me = CreatePopupMenu();
    HMENU mv = CreatePopupMenu();
    HMENU mn = CreatePopupMenu();
    HMENU ml = CreatePopupMenu();
    HMENU mh = CreatePopupMenu();

    AppendMenuW(mf, MF_STRING, IDM_FILE_NEW,         i18n_get(STR_FILE_NEW));
    AppendMenuW(mf, MF_STRING, IDM_FILE_OPEN,        i18n_get(STR_FILE_OPEN));
    AppendMenuW(mf, MF_STRING, IDM_FILE_SAVE,        i18n_get(STR_FILE_SAVE));
    AppendMenuW(mf, MF_STRING, IDM_FILE_SAVE_AS,     i18n_get(STR_FILE_SAVE_AS));
    AppendMenuW(mf, MF_SEPARATOR, 0, NULL);
    AppendMenuW(mf, MF_STRING, IDM_FILE_RELOAD,      i18n_get(STR_FILE_RELOAD));
    AppendMenuW(mf, MF_STRING, IDM_FILE_EXPORT_HTML, i18n_get(STR_FILE_EXPORT_HTML));
    AppendMenuW(mf, MF_STRING, IDM_FILE_AUTORELOAD,  i18n_get(STR_FILE_AUTORELOAD));
    AppendMenuW(mf, MF_STRING, IDM_FILE_DEMO,        i18n_get(STR_FILE_DEMO));
    AppendMenuW(mf, MF_SEPARATOR, 0, NULL);
    AppendMenuW(mf, MF_STRING, IDM_FILE_EXIT,        i18n_get(STR_FILE_EXIT));

    AppendMenuW(me, MF_STRING, IDM_EDIT_MODE_READ,   i18n_get(STR_EDIT_MODE_READ));
    AppendMenuW(me, MF_STRING, IDM_EDIT_MODE_SPLIT,  i18n_get(STR_EDIT_MODE_SPLIT));
    AppendMenuW(me, MF_STRING, IDM_EDIT_MODE_WRITE,  i18n_get(STR_EDIT_MODE_WRITE));
    AppendMenuW(me, MF_SEPARATOR, 0, NULL);
    AppendMenuW(me, MF_STRING, IDM_EDIT_UNDO,        i18n_get(STR_EDIT_UNDO));
    AppendMenuW(me, MF_STRING, IDM_EDIT_CUT,         i18n_get(STR_EDIT_CUT));
    AppendMenuW(me, MF_STRING, IDM_EDIT_COPY,        i18n_get(STR_EDIT_COPY));
    AppendMenuW(me, MF_STRING, IDM_EDIT_PASTE,       i18n_get(STR_EDIT_PASTE));
    AppendMenuW(me, MF_STRING, IDM_EDIT_SELECT_ALL,  i18n_get(STR_EDIT_SELECT_ALL));
    AppendMenuW(me, MF_SEPARATOR, 0, NULL);
    AppendMenuW(me, MF_STRING, IDM_EDIT_FIND,        i18n_get(STR_EDIT_FIND));
    AppendMenuW(me, MF_STRING, IDM_EDIT_FIND_NEXT,   i18n_get(STR_EDIT_FIND_NEXT));
    AppendMenuW(me, MF_STRING, IDM_EDIT_FIND_PREV,   i18n_get(STR_EDIT_FIND_PREV));

    AppendMenuW(mv, MF_STRING, IDM_VIEW_SIDEBAR,     i18n_get(STR_VIEW_SIDEBAR));
    AppendMenuW(mv, MF_STRING, IDM_VIEW_FOLD_ALL,    i18n_get(STR_VIEW_FOLD_ALL));
    AppendMenuW(mv, MF_STRING, IDM_VIEW_EXPAND_ALL,  i18n_get(STR_VIEW_EXPAND_ALL));
    AppendMenuW(mv, MF_SEPARATOR, 0, NULL);
    AppendMenuW(mv, MF_STRING, IDM_VIEW_WIDE,        i18n_get(STR_VIEW_WIDE));
    AppendMenuW(mv, MF_STRING, IDM_VIEW_SOURCE,      i18n_get(STR_VIEW_SOURCE));
    AppendMenuW(mv, MF_SEPARATOR, 0, NULL);
    AppendMenuW(mv, MF_STRING, IDM_VIEW_THEME_LIGHT, i18n_get(STR_VIEW_THEME_LIGHT));
    AppendMenuW(mv, MF_STRING, IDM_VIEW_THEME_DARK,  i18n_get(STR_VIEW_THEME_DARK));
    AppendMenuW(mv, MF_STRING, IDM_VIEW_THEME_SEPIA, i18n_get(STR_VIEW_THEME_SEPIA));
    AppendMenuW(mv, MF_STRING, IDM_VIEW_THEME_CYCLE, i18n_get(STR_VIEW_THEME_CYCLE));
    AppendMenuW(mv, MF_SEPARATOR, 0, NULL);
    AppendMenuW(mv, MF_STRING, IDM_VIEW_FONT_BUILTIN_MATH, i18n_get(STR_VIEW_FONT_BUILTIN_MATH));
    AppendMenuW(mv, MF_STRING, IDM_VIEW_FONT_SYSTEM_MATH,  i18n_get(STR_VIEW_FONT_SYSTEM_MATH));
    AppendMenuW(mv, MF_STRING, IDM_VIEW_FONT_RELOAD_DIR,   i18n_get(STR_VIEW_FONT_LOAD_DIR));
    AppendMenuW(mv, MF_SEPARATOR, 0, NULL);
    AppendMenuW(mv, MF_STRING, IDM_VIEW_ZOOM_IN,     i18n_get(STR_VIEW_ZOOM_IN));
    AppendMenuW(mv, MF_STRING, IDM_VIEW_ZOOM_OUT,    i18n_get(STR_VIEW_ZOOM_OUT));
    AppendMenuW(mv, MF_STRING, IDM_VIEW_ZOOM_RESET,  i18n_get(STR_VIEW_ZOOM_RESET));

    AppendMenuW(mn, MF_STRING, IDM_NAV_BACK,         i18n_get(STR_NAV_BACK));
    AppendMenuW(mn, MF_STRING, IDM_NAV_FORWARD,      i18n_get(STR_NAV_FORWARD));
    AppendMenuW(mn, MF_SEPARATOR, 0, NULL);
    AppendMenuW(mn, MF_STRING, IDM_NAV_TOP,          i18n_get(STR_NAV_TOP));
    AppendMenuW(mn, MF_STRING, IDM_NAV_BOTTOM,       i18n_get(STR_NAV_BOTTOM));

    AppendMenuW(ml, MF_STRING, IDM_LANG_ZH_CN,       i18n_get(STR_LANG_ZH_CN));
    AppendMenuW(ml, MF_STRING, IDM_LANG_ZH_TW,       i18n_get(STR_LANG_ZH_TW));
    AppendMenuW(ml, MF_STRING, IDM_LANG_EN_US,       i18n_get(STR_LANG_EN_US));
    AppendMenuW(ml, MF_STRING, IDM_LANG_JA_JP,       i18n_get(STR_LANG_JA_JP));
    AppendMenuW(ml, MF_SEPARATOR, 0, NULL);
    AppendMenuW(ml, MF_STRING, IDM_LANG_LOAD_PACK,   i18n_get(STR_LANG_LOAD_PACK));
    AppendMenuW(ml, MF_STRING, IDM_LANG_EXPORT_TPL,  i18n_get(STR_LANG_EXPORT_TEMPLATE));

    AppendMenuW(mh, MF_STRING, IDM_HELP_ABOUT,       i18n_get(STR_HELP_ABOUT));

    AppendMenuW(mb, MF_POPUP, (UINT_PTR)mf, i18n_get(STR_MENU_FILE));
    AppendMenuW(mb, MF_POPUP, (UINT_PTR)me, i18n_get(STR_MENU_EDIT));
    AppendMenuW(mb, MF_POPUP, (UINT_PTR)mv, i18n_get(STR_MENU_VIEW));
    AppendMenuW(mb, MF_POPUP, (UINT_PTR)mn, i18n_get(STR_MENU_NAV));
    AppendMenuW(mb, MF_POPUP, (UINT_PTR)ml, i18n_get(STR_MENU_LANG));
    AppendMenuW(mb, MF_POPUP, (UINT_PTR)mh, i18n_get(STR_MENU_HELP));

    /* Direct 1-click quick items right-aligned on the SAME native Win32 menu bar! */
    {
        MENUITEMINFOW mii;
        memset(&mii, 0, sizeof(mii));
        mii.cbSize = sizeof(mii);
        mii.fMask  = MIIM_FTYPE | MIIM_ID | MIIM_STRING;
        mii.fType  = MFT_STRING | MFT_RIGHTJUSTIFY;
        mii.wID    = IDM_BAR_OPEN;
        mii.dwTypeData = (LPWSTR)i18n_get(STR_TB_OPEN);
        InsertMenuItemW(mb, GetMenuItemCount(mb), TRUE, &mii);
    }
    AppendMenuW(mb, MF_STRING, IDM_BAR_SAVE,  i18n_get(STR_TB_SAVE));
    AppendMenuW(mb, MF_STRING, IDM_BAR_READ,  i18n_get(STR_TB_READ));
    AppendMenuW(mb, MF_STRING, IDM_BAR_SPLIT, i18n_get(STR_TB_SPLIT));
    AppendMenuW(mb, MF_STRING, IDM_BAR_EDIT,  i18n_get(STR_TB_EDIT));
    AppendMenuW(mb, MF_STRING, IDM_BAR_THEME, i18n_get(STR_TB_THEME));
    AppendMenuW(mb, MF_STRING, IDM_BAR_FIND,  i18n_get(STR_TB_FIND));
    return mb;
}

static void update_menubar_quick_items(AppState* app) {
    WCHAR buf[64];
    MENUITEMINFOW mii;
    if (!app->hmenu) return;
    memset(&mii, 0, sizeof(mii));
    mii.cbSize = sizeof(mii);
    mii.fMask  = MIIM_STRING;

    mii.dwTypeData = (LPWSTR)i18n_get(STR_TB_OPEN);
    SetMenuItemInfoW(app->hmenu, IDM_BAR_OPEN, FALSE, &mii);

    xp_wcscpy_s(buf, 64, i18n_get(STR_TB_SAVE));
    if (app->is_dirty) xp_wcscat_s(buf, 64, L"*");
    mii.dwTypeData = buf;
    SetMenuItemInfoW(app->hmenu, IDM_BAR_SAVE, FALSE, &mii);

    /* Highlight active mode right on the Win32 menu bar: [阅读] / [分栏] / [编辑] */
    if (app->edit_mode == MODE_READ) {
        xp_wcscpy_s(buf, 64, L"["); xp_wcscat_s(buf, 64, i18n_get(STR_TB_READ)); xp_wcscat_s(buf, 64, L"]");
    } else {
        xp_wcscpy_s(buf, 64, i18n_get(STR_TB_READ));
    }
    mii.dwTypeData = buf;
    SetMenuItemInfoW(app->hmenu, IDM_BAR_READ, FALSE, &mii);

    if (app->edit_mode == MODE_SPLIT) {
        xp_wcscpy_s(buf, 64, L"["); xp_wcscat_s(buf, 64, i18n_get(STR_TB_SPLIT)); xp_wcscat_s(buf, 64, L"]");
    } else {
        xp_wcscpy_s(buf, 64, i18n_get(STR_TB_SPLIT));
    }
    mii.dwTypeData = buf;
    SetMenuItemInfoW(app->hmenu, IDM_BAR_SPLIT, FALSE, &mii);

    if (app->edit_mode == MODE_EDIT) {
        xp_wcscpy_s(buf, 64, L"["); xp_wcscat_s(buf, 64, i18n_get(STR_TB_EDIT)); xp_wcscat_s(buf, 64, L"]");
    } else {
        xp_wcscpy_s(buf, 64, i18n_get(STR_TB_EDIT));
    }
    mii.dwTypeData = buf;
    SetMenuItemInfoW(app->hmenu, IDM_BAR_EDIT, FALSE, &mii);

    mii.dwTypeData = (LPWSTR)i18n_get(STR_TB_THEME);
    SetMenuItemInfoW(app->hmenu, IDM_BAR_THEME, FALSE, &mii);

    mii.dwTypeData = (LPWSTR)i18n_get(STR_TB_FIND);
    SetMenuItemInfoW(app->hmenu, IDM_BAR_FIND, FALSE, &mii);

    if (app->hwnd_main) DrawMenuBar(app->hwnd_main);
}

static void refresh_localized_ui(AppState* app) {
    HMENU old_menu = app->hmenu;
    app->hmenu = create_main_menu();
    SetMenu(app->hwnd_main, app->hmenu);
    if (old_menu) DestroyMenu(old_menu);

    if (app->hwnd_find_prev) SetWindowTextW(app->hwnd_find_prev, i18n_get(STR_FIND_PREV_BTN));
    if (app->hwnd_find_next) SetWindowTextW(app->hwnd_find_next, i18n_get(STR_FIND_NEXT_BTN));

    update_menu_checks(app);
    update_menubar_quick_items(app);
    update_title(app);
    if (app->hwnd_sidebar) InvalidateRect(app->hwnd_sidebar, NULL, FALSE);
    if (app->hwnd_doc)     InvalidateRect(app->hwnd_doc, NULL, FALSE);
    InvalidateRect(app->hwnd_main, NULL, FALSE);
}

/* =========================================================================
 * Scrollbar & Layout Sync
 * ========================================================================= */
static void sync_doc_scrollbar(AppState* app) {
    RECT rc;
    SCROLLINFO si;
    int view_h, max_scroll;
    if (!app->hwnd_doc) return;
    GetClientRect(app->hwnd_doc, &rc);
    view_h = rc.bottom - rc.top;
    if (view_h < 1) view_h = 1;

    max_scroll = app->layout.total_height - view_h;
    if (max_scroll < 0) max_scroll = 0;
    if (app->scroll_y > max_scroll) app->scroll_y = max_scroll;
    if (app->scroll_y < 0) app->scroll_y = 0;

    memset(&si, 0, sizeof(si));
    si.cbSize = sizeof(si);
    si.fMask  = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin   = 0;
    si.nMax   = app->layout.total_height > 0 ? app->layout.total_height - 1 : 0;
    si.nPage  = (UINT)view_h;
    si.nPos   = app->scroll_y;
    SetScrollInfo(app->hwnd_doc, SB_VERT, &si, TRUE);
}

static void scroll_doc_to(AppState* app, int new_y) {
    RECT rc;
    int view_h, max_scroll;
    if (!app->hwnd_doc) return;
    GetClientRect(app->hwnd_doc, &rc);
    view_h = rc.bottom - rc.top;
    max_scroll = app->layout.total_height - view_h;
    if (max_scroll < 0) max_scroll = 0;
    if (new_y < 0) new_y = 0;
    if (new_y > max_scroll) new_y = max_scroll;
    if (new_y != app->scroll_y) {
        app->scroll_y = new_y;
        sync_doc_scrollbar(app);
        InvalidateRect(app->hwnd_doc, NULL, FALSE);
        if (app->show_sidebar && app->hwnd_sidebar) {
            InvalidateRect(app->hwnd_sidebar, NULL, FALSE);
        }
    }
}

static void update_menu_checks(AppState* app) {
    LangId lid = i18n_get_lang();
    if (!app->hmenu) return;
    CheckMenuItem(app->hmenu, IDM_FILE_AUTORELOAD,  MF_BYCOMMAND | (app->auto_reload ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_EDIT_MODE_READ,   MF_BYCOMMAND | (app->edit_mode == MODE_READ ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_EDIT_MODE_SPLIT,  MF_BYCOMMAND | (app->edit_mode == MODE_SPLIT ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_EDIT_MODE_WRITE,  MF_BYCOMMAND | (app->edit_mode == MODE_EDIT ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_SIDEBAR,     MF_BYCOMMAND | (app->show_sidebar ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_WIDE,        MF_BYCOMMAND | (app->wide_mode ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_SOURCE,      MF_BYCOMMAND | (app->source_mode ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_THEME_LIGHT, MF_BYCOMMAND | (app->theme_id == THEME_LIGHT ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_THEME_DARK,  MF_BYCOMMAND | (app->theme_id == THEME_DARK ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_THEME_SEPIA, MF_BYCOMMAND | (app->theme_id == THEME_SEPIA ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_FONT_BUILTIN_MATH, MF_BYCOMMAND | (app->fc.use_builtin_math ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_VIEW_FONT_SYSTEM_MATH,  MF_BYCOMMAND | (!app->fc.use_builtin_math ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_LANG_ZH_CN, MF_BYCOMMAND | (lid == LANG_ZH_CN ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_LANG_ZH_TW, MF_BYCOMMAND | (lid == LANG_ZH_TW ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_LANG_EN_US, MF_BYCOMMAND | (lid == LANG_EN_US ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(app->hmenu, IDM_LANG_JA_JP, MF_BYCOMMAND | (lid == LANG_JA_JP ? MF_CHECKED : MF_UNCHECKED));
}

static void update_title(AppState* app) {
    WCHAR title[MAX_PATH + 96];
    title[0] = 0;
    if (app->is_dirty) xp_wcscat_s(title, MAX_PATH + 96, L"* ");

    if (app->is_demo) {
        xp_wcscat_s(title, MAX_PATH + 96, i18n_get(STR_SHOWCASE_TITLE));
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
    if (app->hwnd_doc) InvalidateRect(app->hwnd_doc, NULL, FALSE);
}

static void find_step(AppState* app, int delta) {
    if (app->match_count <= 0) return;
    app->cur_match += delta;
    if (app->cur_match >= app->match_count) app->cur_match = 0;
    if (app->cur_match < 0) app->cur_match = app->match_count - 1;
    update_find_count_label(app);
    scroll_doc_to(app, app->matches[app->cur_match].doc_y - 80);
    InvalidateRect(app->hwnd_doc, NULL, FALSE);
}

static void relayout_document(AppState* app) {
    RECT rc;
    HDC hdc;
    int view_w;
    if (!app->hwnd_doc || !app->doc) return;
    GetClientRect(app->hwnd_doc, &rc);
    view_w = rc.right - rc.left;
    if (view_w < 100) view_w = 100;

    hdc = GetDC(app->hwnd_doc);
    if (hdc) {
        layout_build(&app->layout, app->doc, hdc, &app->fc, view_w, app->wide_mode);
        ReleaseDC(app->hwnd_doc, hdc);
    }
    sync_doc_scrollbar(app);
    if (app->show_find && app->find_query[0]) {
        run_find_query(app, 0);
    }
    InvalidateRect(app->hwnd_doc, NULL, FALSE);
    if (app->hwnd_sidebar) InvalidateRect(app->hwnd_sidebar, NULL, FALSE);
    InvalidateRect(app->hwnd_main, NULL, FALSE);
}

static void arrange_children(AppState* app) {
    RECT rc;
    int w, h, status_h, body_y, body_h;
    int side_w, split_w, work_x, work_w;
    int find_h = 0, pane_y, pane_h;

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

    if (app->hwnd_sidebar) {
        ShowWindow(app->hwnd_sidebar, SW_SHOW);
        MoveWindow(app->hwnd_sidebar, 0, body_y, side_w, body_h, TRUE);
    }

    if (app->show_find && app->edit_mode != MODE_EDIT) {
        find_h = get_find_h(app);
    }
    pane_y = body_y + find_h;
    pane_h = body_h - find_h;
    if (pane_h < 0) pane_h = 0;

    /* Editor / Preview split layout */
    if (app->edit_mode == MODE_READ) {
        app->ed_split_x = -1;
        if (app->hwnd_editor) ShowWindow(app->hwnd_editor, SW_HIDE);
        if (app->hwnd_doc) {
            ShowWindow(app->hwnd_doc, SW_SHOW);
            MoveWindow(app->hwnd_doc, work_x, pane_y, work_w, pane_h, TRUE);
        }
        if (app->hwnd_find) {
            ShowWindow(app->hwnd_find, app->show_find ? SW_SHOW : SW_HIDE);
            if (app->show_find) MoveWindow(app->hwnd_find, work_x, body_y, work_w, find_h, TRUE);
        }
    } else if (app->edit_mode == MODE_EDIT) {
        app->ed_split_x = -1;
        if (app->hwnd_find) ShowWindow(app->hwnd_find, SW_HIDE);
        if (app->hwnd_doc)  ShowWindow(app->hwnd_doc, SW_HIDE);
        if (app->hwnd_editor) {
            ShowWindow(app->hwnd_editor, SW_SHOW);
            MoveWindow(app->hwnd_editor, work_x, body_y, work_w, body_h, TRUE);
        }
    } else {
        /* MODE_SPLIT: Left = Editor, Right = Live Preview */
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
            ShowWindow(app->hwnd_editor, SW_SHOW);
            MoveWindow(app->hwnd_editor, work_x, body_y, ed_w, body_h, TRUE);
        }
        if (app->hwnd_find) {
            ShowWindow(app->hwnd_find, app->show_find ? SW_SHOW : SW_HIDE);
            if (app->show_find) MoveWindow(app->hwnd_find, doc_x, body_y, doc_w, find_h, TRUE);
        }
        if (app->hwnd_doc) {
            ShowWindow(app->hwnd_doc, SW_SHOW);
            MoveWindow(app->hwnd_doc, doc_x, pane_y, doc_w, pane_h, TRUE);
        }
    }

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

    relayout_document(app);
}

/* =========================================================================
 * Editor <-> Buffer Synchronization & File Save/New/Open
 * ========================================================================= */
static void sync_editor_from_buffer(AppState* app) {
    XpWBuf wb;
    size_t wlen = 0, i;
    WCHAR* wide;
    if (!app->hwnd_editor) return;

    wide = xp_utf8_to_wide(app->raw_utf8 ? app->raw_utf8 : "", app->raw_len, &wlen);
    xp_wbuf_init(&wb);
    /* Normalize LF -> CRLF for Win32 EDIT control */
    for (i = 0; i < wlen; i++) {
        if (wide[i] == L'\r') {
            xp_wbuf_append_ch(&wb, L'\r');
            if (i + 1 < wlen && wide[i + 1] == L'\n') {
                xp_wbuf_append_ch(&wb, L'\n');
                i++;
            } else {
                xp_wbuf_append_ch(&wb, L'\n');
            }
        } else if (wide[i] == L'\n') {
            xp_wbuf_append_ch(&wb, L'\r');
            xp_wbuf_append_ch(&wb, L'\n');
        } else {
            xp_wbuf_append_ch(&wb, wide[i]);
        }
    }
    xp_free(wide);

    app->syncing_editor = 1;
    SetWindowTextW(app->hwnd_editor, wb.data ? wb.data : L"");
    SendMessageW(app->hwnd_editor, EM_SETMODIFY, FALSE, 0);
    app->syncing_editor = 0;
    xp_wbuf_free(&wb);
}

static int sync_buffer_from_editor(AppState* app) {
    int wlen;
    WCHAR* wbuf;
    XpWBuf norm;
    int i;
    size_t ulen = 0;
    char* u8;

    if (!app->hwnd_editor) return 0;
    wlen = GetWindowTextLengthW(app->hwnd_editor);
    wbuf = (WCHAR*)xp_malloc(((size_t)wlen + 2) * sizeof(WCHAR));
    if (!wbuf) return 0;
    GetWindowTextW(app->hwnd_editor, wbuf, wlen + 1);

    /* Normalize CRLF -> LF for clean UTF-8 markdown */
    xp_wbuf_init(&norm);
    for (i = 0; i < wlen; i++) {
        if (wbuf[i] == L'\r' && i + 1 < wlen && wbuf[i + 1] == L'\n') continue;
        xp_wbuf_append_ch(&norm, wbuf[i]);
    }
    xp_free(wbuf);

    u8 = xp_wide_to_utf8(norm.data ? norm.data : L"", norm.len, &ulen);
    xp_wbuf_free(&norm);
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
    if (app->edit_mode != MODE_READ) {
        sync_buffer_from_editor(app);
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

    if (!xp_write_file_bytes(target, app->raw_utf8 ? app->raw_utf8 : "", app->raw_len)) {
        WCHAR msg[MAX_PATH + 64];
        xp_wcscpy_s(msg, MAX_PATH + 64, i18n_get(STR_MSG_SAVE_FAIL));
        xp_wcscat_s(msg, MAX_PATH + 64, target);
        MessageBoxW(app->hwnd_main, msg, i18n_get(STR_APP_NAME), MB_ICONERROR | MB_OK);
        return 0;
    }

    xp_wcscpy_s(app->file_path, MAX_PATH, target);
    app->is_demo  = 0;
    app->is_dirty = 0;
    app->encoding = XP_ENC_UTF8;
    if (app->hwnd_editor) SendMessageW(app->hwnd_editor, EM_SETMODIFY, FALSE, 0);
    record_file_stamp(app);
    update_title(app);
    update_menubar_quick_items(app);
    InvalidateRect(app->hwnd_main, NULL, FALSE);
    return 1;
}

/* Returns 1 to proceed, 0 to cancel */
static int confirm_discard_unsaved(AppState* app) {
    int res;
    if (!app->is_dirty) return 1;
    res = MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_UNSAVED_PROMPT),
                      i18n_get(STR_APP_NAME), MB_ICONQUESTION | MB_YESNOCANCEL);
    if (res == IDCANCEL) return 0;
    if (res == IDYES) return save_current_file(app, 0);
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
    if (!keep_scroll) app->side_scroll_y = 0;
    app->scroll_y = old_scroll;

    update_title(app);
    update_menu_checks(app);
    relayout_document(app);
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
    record_file_stamp(app);
    sync_editor_from_buffer(app);
    if (app->edit_mode == MODE_READ) app->edit_mode = MODE_SPLIT;
    parse_current_buffer(app, 0);
    arrange_children(app);
    if (app->hwnd_editor) SetFocus(app->hwnd_editor);
    return 1;
}

static int load_demo(AppState* app, int record_hist) {
    if (record_hist && !confirm_discard_unsaved(app)) return 0;
    if (record_hist) push_history(app);
    xp_free(app->raw_utf8);
    app->raw_len  = xp_strlen(DEMO_MARKDOWN_UTF8);
    app->raw_utf8 = xp_strdup_n(DEMO_MARKDOWN_UTF8, app->raw_len);
    app->file_path[0] = 0;
    app->is_demo  = 1;
    app->is_dirty = 0;
    app->encoding = XP_ENC_UTF8;
    record_file_stamp(app);
    sync_editor_from_buffer(app);
    parse_current_buffer(app, 0);
    return 1;
}

static int load_file(AppState* app, const WCHAR* path, int keep_scroll, int record_hist) {
    size_t len = 0;
    XpEncoding enc = XP_ENC_UTF8;
    char* data;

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

    if (record_hist) push_history(app);
    xp_free(app->raw_utf8);
    app->raw_utf8 = data;
    app->raw_len  = len;
    app->encoding = enc;
    app->is_demo  = 0;
    app->is_dirty = 0;
    xp_wcscpy_s(app->file_path, MAX_PATH, path);
    record_file_stamp(app);
    sync_editor_from_buffer(app);
    parse_current_buffer(app, keep_scroll);
    return 1;
}

static void set_edit_mode(AppState* app, EditMode mode) {
    if (app->edit_mode == mode) return;
    if (app->edit_mode != MODE_READ && mode == MODE_READ) {
        KillTimer(app->hwnd_main, TIMER_PREVIEW);
        sync_buffer_from_editor(app);
        parse_current_buffer(app, 1);
    } else if (app->edit_mode == MODE_READ && mode != MODE_READ) {
        sync_editor_from_buffer(app);
    }
    app->edit_mode = mode;
    update_menu_checks(app);
    update_menubar_quick_items(app);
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
            if (xp_write_file_bytes(buf, html, hlen)) {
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
            refresh_localized_ui(app);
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
            scroll_doc_to(app, layout_get_block_y(&app->layout, (uint32_t)bi) - 16);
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
    app->theme_id = id;
    xp_set_dark_titlebar(app->hwnd_main, theme_get(id)->is_dark);
    if (app->hbr_editor) { DeleteObject(app->hbr_editor); app->hbr_editor = NULL; }
    update_menu_checks(app);
    InvalidateRect(app->hwnd_main, NULL, TRUE);
    if (app->hwnd_sidebar) InvalidateRect(app->hwnd_sidebar, NULL, FALSE);
    if (app->hwnd_editor)  InvalidateRect(app->hwnd_editor, NULL, TRUE);
    if (app->hwnd_doc)     InvalidateRect(app->hwnd_doc, NULL, FALSE);
    if (app->hwnd_find)    InvalidateRect(app->hwnd_find, NULL, TRUE);
}

static void set_zoom(AppState* app, int new_zoom) {
    if (new_zoom < 60) new_zoom = 60;
    if (new_zoom > 250) new_zoom = 250;
    if (new_zoom == app->zoom_pct) return;
    app->zoom_pct = new_zoom;
    font_cache_reset(&app->fc, app->dpi, app->zoom_pct);
    recreate_ui_fonts(app);
    relayout_document(app);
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
            SendMessageW(hwnd, EM_REPLACESEL, TRUE, (LPARAM)L"    ");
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
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wp;
            const Theme* th = theme_get(app->theme_id);
            SetTextColor(hdc, th->status_fg);
            SetBkColor(hdc, th->status_bg);
            {
                static HBRUSH s_br = NULL;
                static COLORREF s_col = (COLORREF)-1;
                if (s_col != th->status_bg) {
                    if (s_br) DeleteObject(s_br);
                    s_br = CreateSolidBrush(th->status_bg);
                    s_col = th->status_bg;
                }
                return (LRESULT)s_br;
            }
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
                            scroll_doc_to(app, layout_get_block_y(&app->layout, ti->block_idx) - 16);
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
            app->side_scroll_y -= (delta / 40) * item_h;
            if (app->side_scroll_y < 0) app->side_scroll_y = 0;
            if (app->side_scroll_y > max_s) app->side_scroll_y = max_s;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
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
            RenderViewState vst;
            GetClientRect(hwnd, &rc);
            mem = render_surface_begin(&app->surf_doc, hdc, rc.right, rc.bottom);
            vst.scroll_y       = app->scroll_y;
            vst.has_selection  = app->has_selection;
            vst.sel_start      = app->sel_anchor;
            vst.sel_end        = app->sel_end;
            vst.hover_link_idx = app->hover_link_idx;
            vst.hover_copy_blk = app->hover_copy_blk;
            vst.copied_blk     = app->copied_blk;
            vst.matches        = app->matches;
            vst.match_count    = app->match_count;
            vst.cur_match      = app->cur_match;
            render_document(mem, rc.right, rc.bottom, app->doc, &app->layout,
                            theme_get(app->theme_id), &app->fc, &vst);
            render_surface_present(&app->surf_doc, hdc, 0, 0, rc.right, rc.bottom);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_VSCROLL: {
            RECT rc;
            int view_h, line_step = font_scale_px(&app->fc, 36);
            int ny = app->scroll_y;
            GetClientRect(hwnd, &rc);
            view_h = rc.bottom - rc.top;
            switch (LOWORD(wp)) {
                case SB_LINEUP:    ny -= line_step; break;
                case SB_LINEDOWN:  ny += line_step; break;
                case SB_PAGEUP:    ny -= (view_h - line_step); break;
                case SB_PAGEDOWN:  ny += (view_h - line_step); break;
                case SB_TOP:       ny = 0; break;
                case SB_BOTTOM:    ny = app->layout.total_height; break;
                case SB_THUMBTRACK:
                case SB_THUMBPOSITION: {
                    SCROLLINFO si;
                    memset(&si, 0, sizeof(si));
                    si.cbSize = sizeof(si);
                    si.fMask  = SIF_TRACKPOS;
                    GetScrollInfo(hwnd, SB_VERT, &si);
                    ny = si.nTrackPos;
                    break;
                }
            }
            scroll_doc_to(app, ny);
            return 0;
        }

        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                set_zoom(app, app->zoom_pct + (delta > 0 ? 10 : -10));
            } else {
                int step = MulDiv(delta, font_scale_px(&app->fc, 84), 120);
                scroll_doc_to(app, app->scroll_y - step);
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            int x = (short)LOWORD(lp);
            int y = (short)HIWORD(lp);
            HDC hdc = GetDC(hwnd);
            HitResult hit;
            SetFocus(hwnd);
            app->down_pt.x = x;
            app->down_pt.y = y;
            layout_hit_test(&app->layout, app->doc, hdc, &app->fc, x, y + app->scroll_y, &hit);
            ReleaseDC(hwnd, hdc);

            if (hit.copy_block_idx >= 0) {
                size_t clen = 0;
                WCHAR* code = layout_copy_code_block(app->doc, (uint32_t)hit.copy_block_idx, &clen);
                if (code) {
                    copy_wstr_to_clipboard(app->hwnd_main, code, clen);
                    xp_free(code);
                    app->copied_blk = hit.copy_block_idx;
                    SetTimer(app->hwnd_main, TIMER_COPIED, 1400, NULL);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }

            if (hit.valid) {
                app->selecting     = 1;
                app->has_selection = 1;
                app->sel_anchor    = hit.flat_pos;
                app->sel_end       = hit.flat_pos;
                SetCapture(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_LBUTTONDBLCLK: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            HDC hdc = GetDC(hwnd);
            HitResult hit;
            layout_hit_test(&app->layout, app->doc, hdc, &app->fc, x, y + app->scroll_y, &hit);
            ReleaseDC(hwnd, hdc);
            if (hit.valid && app->layout.flat_text.len > 0) {
                uint32_t p = hit.flat_pos;
                uint32_t len = (uint32_t)app->layout.flat_text.len;
                const WCHAR* s = app->layout.flat_text.data;
                uint32_t a, b;
                if (p >= len) p = len - 1;
                a = p; b = p;
                while (a > 0 && s[a - 1] != L' ' && s[a - 1] != L'\n' && s[a - 1] != L'\t') a--;
                while (b < len && s[b] != L' ' && s[b] != L'\n' && s[b] != L'\t') b++;
                app->has_selection = 1;
                app->sel_anchor = a;
                app->sel_end    = b;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_MOUSEMOVE: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            HDC hdc = GetDC(hwnd);
            HitResult hit;
            layout_hit_test(&app->layout, app->doc, hdc, &app->fc, x, y + app->scroll_y, &hit);
            ReleaseDC(hwnd, hdc);

            if (app->selecting) {
                if (hit.valid && hit.flat_pos != app->sel_end) {
                    app->sel_end = hit.flat_pos;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                {
                    RECT rc;
                    GetClientRect(hwnd, &rc);
                    if (y < 0) scroll_doc_to(app, app->scroll_y - 24);
                    else if (y > rc.bottom) scroll_doc_to(app, app->scroll_y + 24);
                }
                return 0;
            }

            if (hit.link_idx != app->hover_link_idx || hit.copy_block_idx != app->hover_copy_blk) {
                app->hover_link_idx = hit.link_idx;
                app->hover_copy_blk = hit.copy_block_idx;
                InvalidateRect(hwnd, NULL, FALSE);
                InvalidateRect(app->hwnd_main, NULL, FALSE);
            }
            SetCursor(LoadCursorW(NULL, (hit.link_idx >= 0 || hit.copy_block_idx >= 0) ? IDC_HAND : IDC_IBEAM));
            return 0;
        }

        case WM_LBUTTONUP: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            if (app->selecting) {
                int dx = x - app->down_pt.x;
                int dy = y - app->down_pt.y;
                app->selecting = 0;
                ReleaseCapture();
                if (app->sel_anchor == app->sel_end && dx * dx + dy * dy <= 25) {
                    HDC hdc = GetDC(hwnd);
                    HitResult hit;
                    layout_hit_test(&app->layout, app->doc, hdc, &app->fc, x, y + app->scroll_y, &hit);
                    ReleaseDC(hwnd, hdc);
                    app->has_selection = 0;
                    if (hit.link_idx >= 0) {
                        activate_link(app, hit.link_idx);
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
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
            layout_hit_test(&app->layout, app->doc, hdc, &app->fc, x, y + app->scroll_y, &hit);
            ReleaseDC(hwnd, hdc);
            app->ctx_link_idx = hit.link_idx;

            pop = CreatePopupMenu();
            AppendMenuW(pop, MF_STRING | (app->has_selection && app->sel_anchor != app->sel_end ? 0 : MF_GRAYED),
                        IDM_EDIT_COPY, i18n_get(STR_EDIT_COPY));
            if (hit.link_idx >= 0) {
                AppendMenuW(pop, MF_STRING, IDM_EDIT_COPY_LINK, i18n_get(STR_EDIT_COPY_LINK));
            }
            AppendMenuW(pop, MF_STRING, IDM_EDIT_SELECT_ALL, i18n_get(STR_EDIT_SELECT_ALL));
            AppendMenuW(pop, MF_SEPARATOR, 0, NULL);
            AppendMenuW(pop, MF_STRING, IDM_EDIT_MODE_SPLIT, i18n_get(STR_EDIT_MODE_SPLIT));
            AppendMenuW(pop, MF_STRING, IDM_EDIT_FIND,       i18n_get(STR_EDIT_FIND));
            AppendMenuW(pop, MF_STRING, IDM_VIEW_SIDEBAR,    i18n_get(STR_VIEW_SIDEBAR));
            AppendMenuW(pop, MF_STRING, IDM_VIEW_THEME_CYCLE,i18n_get(STR_VIEW_THEME_CYCLE));
            AppendMenuW(pop, MF_SEPARATOR, 0, NULL);
            AppendMenuW(pop, MF_STRING, IDM_FILE_RELOAD,     i18n_get(STR_FILE_RELOAD));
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
                WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                w - pad - btn_w, h - pad - btn_h, btn_w, btn_h,
                hwnd, (HMENU)IDC_ABOUT_OK, app->hinst, NULL);

            SendMessageW(st->hwnd_edit, WM_SETFONT, (WPARAM)st->hf_body, FALSE);
            SendMessageW(st->hwnd_edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(10, 10));
            SendMessageW(st->hwnd_ok, WM_SETFONT, (WPARAM)st->hf_sub, FALSE);
            xp_set_dark_titlebar(hwnd, th->is_dark);
            return 0;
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
                const WCHAR* sub = L"Version 2.0.0  |  x64 Native (Windows XP x64 5.02 ~ Windows 11)";
#else
                const WCHAR* sub = L"Version 2.0.0  |  x86 IA-32 Zero-CRT (Windows XP 5.01 ~ Windows 11)";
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
        case IDM_FILE_AUTORELOAD:
            app->auto_reload = !app->auto_reload;
            update_menu_checks(app);
            InvalidateRect(app->hwnd_main, NULL, FALSE);
            break;
        case IDM_FILE_DEMO: load_demo(app, 1); break;
        case IDM_FILE_EXIT: PostMessageW(app->hwnd_main, WM_CLOSE, 0, 0); break;

        case IDM_EDIT_MODE_READ:  set_edit_mode(app, MODE_READ); break;
        case IDM_EDIT_MODE_SPLIT: set_edit_mode(app, MODE_SPLIT); break;
        case IDM_EDIT_MODE_WRITE: set_edit_mode(app, MODE_EDIT); break;
        case IDM_EDIT_UNDO:  if (ed_focused) SendMessageW(app->hwnd_editor, WM_UNDO, 0, 0); break;
        case IDM_EDIT_CUT:   if (ed_focused) SendMessageW(app->hwnd_editor, WM_CUT, 0, 0); break;
        case IDM_EDIT_PASTE: if (ed_focused) SendMessageW(app->hwnd_editor, WM_PASTE, 0, 0); break;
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
                InvalidateRect(app->hwnd_doc, NULL, FALSE);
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
            update_menu_checks(app);
            relayout_document(app);
            break;
        case IDM_VIEW_SOURCE:
            app->source_mode = !app->source_mode;
            parse_current_buffer(app, 0);
            break;
        case IDM_VIEW_FONT_BUILTIN_MATH:
            font_cache_set_builtin_math(&app->fc, 1);
            update_menu_checks(app);
            relayout_document(app);
            break;
        case IDM_VIEW_FONT_SYSTEM_MATH:
            font_cache_set_builtin_math(&app->fc, 0);
            update_menu_checks(app);
            relayout_document(app);
            break;
        case IDM_VIEW_FONT_RELOAD_DIR:
            fonts_reload_custom_dir(app->hinst);
            font_cache_reset(&app->fc, app->dpi, app->zoom_pct);
            relayout_document(app);
            MessageBoxW(app->hwnd_main, i18n_get(STR_MSG_FONTS_LOADED), i18n_get(STR_APP_NAME), MB_ICONINFORMATION | MB_OK);
            break;
        case IDM_VIEW_ZOOM_IN:    set_zoom(app, app->zoom_pct + 10); break;
        case IDM_VIEW_ZOOM_OUT:   set_zoom(app, app->zoom_pct - 10); break;
        case IDM_VIEW_ZOOM_RESET: set_zoom(app, 100); break;

        case IDM_NAV_BACK:    navigate_history(app, -1); break;
        case IDM_NAV_FORWARD: navigate_history(app, 1); break;
        case IDM_NAV_TOP:     scroll_doc_to(app, 0); break;
        case IDM_NAV_BOTTOM:  scroll_doc_to(app, app->layout.total_height); break;

        case IDM_LANG_ZH_CN: i18n_set_lang(LANG_ZH_CN); refresh_localized_ui(app); break;
        case IDM_LANG_ZH_TW: i18n_set_lang(LANG_ZH_TW); refresh_localized_ui(app); break;
        case IDM_LANG_EN_US: i18n_set_lang(LANG_EN_US); refresh_localized_ui(app); break;
        case IDM_LANG_JA_JP: i18n_set_lang(LANG_JA_JP); refresh_localized_ui(app); break;
        case IDM_LANG_CYCLE: {
            LangId next = (LangId)(((int)i18n_get_lang() + 1) % LANG_BUILTIN_COUNT);
            i18n_set_lang(next);
            refresh_localized_ui(app);
            break;
        }
        case IDM_LANG_LOAD_PACK:  load_lang_pack_dialog(app); break;
        case IDM_LANG_EXPORT_TPL: export_lang_template_dialog(app); break;

        case IDM_HELP_ABOUT:
            show_about_window(app);
            break;

        case IDM_BAR_OPEN:  open_file_dialog(app); break;
        case IDM_BAR_SAVE:  save_current_file(app, 0); break;
        case IDM_BAR_READ:  set_edit_mode(app, MODE_READ); break;
        case IDM_BAR_SPLIT: set_edit_mode(app, MODE_SPLIT); break;
        case IDM_BAR_EDIT:  set_edit_mode(app, MODE_EDIT); break;
        case IDM_BAR_THEME: apply_theme(app, (ThemeId)((app->theme_id + 1) % THEME_COUNT)); break;
        case IDM_BAR_FIND:  open_find_bar(app); break;
    }
}

static void build_status_strings(const AppState* app, WCHAR* left, size_t lcap, WCHAR* right, size_t rcap) {
    WCHAR num[24];
    left[0] = 0;
    right[0] = 0;

    if (app->doc && app->hover_link_idx >= 0 && (uint32_t)app->hover_link_idx < app->doc->link_count) {
        const DocLink* lk = &app->doc->links[app->hover_link_idx];
        xp_wcscpy_s(left, lcap, i18n_get(STR_STAT_LINK));
        xp_wcscat_s(left, lcap, app->doc->pool.data + lk->href_off);
    } else if (app->is_demo) {
        xp_wcscpy_s(left, lcap, i18n_get(STR_SHOWCASE_STATUS));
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
 * Main Window Proc
 * ========================================================================= */
static LRESULT CALLBACK main_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppState* app = g_app;
    switch (msg) {
        case WM_CREATE: {
            HDC hdc;
            app->hwnd_main = hwnd;
            app->dpi = xp_get_window_dpi(hwnd);
            app->sidebar_w = MulDiv(230, app->dpi, 96);

            hdc = GetDC(hwnd);
            font_cache_init(&app->fc, hdc, app->dpi, app->zoom_pct);
            ReleaseDC(hwnd, hdc);

            app->hwnd_sidebar = CreateWindowExW(0, CLS_SIDEBAR, L"", WS_CHILD | WS_VISIBLE,
                                                0, 0, 220, 400, hwnd, NULL, app->hinst, NULL);
            app->hwnd_editor  = CreateWindowExW(0, L"EDIT", L"",
                                                WS_CHILD | WS_VSCROLL | WS_HSCROLL |
                                                ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN,
                                                225, 0, 400, 400, hwnd, (HMENU)IDC_EDITOR, app->hinst, NULL);
            app->hwnd_doc     = CreateWindowExW(0, CLS_DOC, L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP,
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
                                                   WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                                   0, 0, 56, 24, app->hwnd_find, (HMENU)IDC_FIND_PREV, app->hinst, NULL);
            app->hwnd_find_next  = CreateWindowExW(0, L"BUTTON", i18n_get(STR_FIND_NEXT_BTN),
                                                   WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                                   0, 0, 56, 24, app->hwnd_find, (HMENU)IDC_FIND_NEXT, app->hinst, NULL);
            app->hwnd_find_close = CreateWindowExW(0, L"BUTTON", L"X",
                                                   WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                                   0, 0, 28, 24, app->hwnd_find, (HMENU)IDC_FIND_CLOSE, app->hinst, NULL);

            recreate_ui_fonts(app);

            /* Remove 32KB edit limit on WinNT/XP+ and add crisp text margins */
            SendMessageW(app->hwnd_editor, EM_SETLIMITTEXT, 0, 0);
            SendMessageW(app->hwnd_editor, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(14, 14));

            app->orig_find_proc   = (WNDPROC)SetWindowLongPtrW(app->hwnd_find_edit, GWLP_WNDPROC, (LONG_PTR)find_edit_proc);
            app->orig_editor_proc = (WNDPROC)SetWindowLongPtrW(app->hwnd_editor, GWLP_WNDPROC, (LONG_PTR)editor_edit_proc);

            DragAcceptFiles(hwnd, TRUE);
            SetTimer(hwnd, TIMER_WATCH, 500, NULL);
            return 0;
        }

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

        case WM_SIZE:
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
                return 0;
            }
            break;

        case WM_DROPFILES: {
            HDROP hdrop = (HDROP)wp;
            WCHAR path[MAX_PATH];
            if (DragQueryFileW(hdrop, 0, path, MAX_PATH) > 0) {
                load_file(app, path, 0, 1);
            }
            DragFinish(hdrop);
            return 0;
        }

        case WM_TIMER:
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
                if (app->hwnd_doc) InvalidateRect(app->hwnd_doc, NULL, FALSE);
                return 0;
            }
            break;

        case WM_COMMAND:
            if (LOWORD(wp) == IDC_EDITOR && HIWORD(wp) == EN_CHANGE) {
                if (!app->syncing_editor) {
                    if (!app->is_dirty) {
                        app->is_dirty = 1;
                        update_title(app);
                        update_menubar_quick_items(app);
                        InvalidateRect(app->hwnd_main, NULL, FALSE);
                    }
                    /* Live preview debounce: 140ms */
                    SetTimer(hwnd, TIMER_PREVIEW, 140, NULL);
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
                    case 'M': handle_command(app, app->edit_mode == MODE_SPLIT ? IDM_EDIT_MODE_READ : IDM_EDIT_MODE_SPLIT); return 0;
                    case 'C': handle_command(app, IDM_EDIT_COPY); return 0;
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
                case VK_ESCAPE: close_find_bar(app); return 0;
                case VK_UP:     scroll_doc_to(app, app->scroll_y - font_scale_px(&app->fc, 48)); return 0;
                case VK_DOWN:   scroll_doc_to(app, app->scroll_y + font_scale_px(&app->fc, 48)); return 0;
                case VK_PRIOR:  scroll_doc_to(app, app->scroll_y - (view_h - 48)); return 0;
                case VK_NEXT:   scroll_doc_to(app, app->scroll_y + (view_h - 48)); return 0;
                case VK_SPACE:  scroll_doc_to(app, app->scroll_y + (shift ? -(view_h - 48) : (view_h - 48))); return 0;
                case VK_HOME:   scroll_doc_to(app, 0); return 0;
                case VK_END:    scroll_doc_to(app, app->layout.total_height); return 0;
            }
            break;
        }

        case WM_CLOSE:
            if (!confirm_discard_unsaved(app)) return 0;
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, TIMER_WATCH);
            KillTimer(hwnd, TIMER_COPIED);
            KillTimer(hwnd, TIMER_PREVIEW);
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

    xp_init_dpi_awareness();
    i18n_init();
    fonts_init_embedded(hinst);
    xp_img_init();

    app = (AppState*)xp_calloc(1, sizeof(AppState));
    if (!app) {
        if (argv) LocalFree(argv);
        xp_img_shutdown();
        fonts_shutdown();
        i18n_free();
        return 1;
    }
    g_app = app;
    app->hinst          = hinst;
    app->dpi            = 96;
    app->zoom_pct       = 100;
    app->theme_id       = THEME_LIGHT;
    app->show_sidebar   = 1;
    app->wide_mode      = 0;
    app->source_mode    = 0;
    app->auto_reload    = 1;
    app->edit_mode      = MODE_READ;
    app->edit_split_pct = 48;
    app->hover_vis_toc  = -1;
    app->hover_link_idx = -1;
    app->hover_copy_blk = -1;
    app->copied_blk     = -1;
    app->ctx_link_idx   = -1;
    app->cur_match      = -1;
    app->hist_pos       = -1;
    app->ed_split_x     = -1;

    layout_init(&app->layout);
    render_surface_init(&app->surf_doc);
    render_surface_init(&app->surf_side);
    render_surface_init(&app->surf_status);

    memset(&wc, 0, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = main_wnd_proc;
    wc.hInstance     = hinst;
    wc.hIcon         = LoadIconW(hinst, MAKEINTRESOURCEW(1));
    wc.hIconSm       = LoadIconW(hinst, MAKEINTRESOURCEW(1));
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = CLS_MAIN;
    RegisterClassExW(&wc);

    wc.lpfnWndProc   = sidebar_proc;
    wc.hIcon         = NULL;
    wc.hIconSm       = NULL;
    wc.lpszClassName = CLS_SIDEBAR;
    RegisterClassExW(&wc);

    wc.style         = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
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

    app->hmenu = create_main_menu();
    app->hwnd_main = CreateWindowExW(
        0, CLS_MAIN, i18n_get(STR_APP_NAME),
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 1180, 780,
        NULL, app->hmenu, hinst, NULL);

    if (!app->hwnd_main) {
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
    } else {
        load_demo(app, 0);
    }
    if (argv) LocalFree(argv);

    update_menubar_quick_items(app);
    ShowWindow(app->hwnd_main, SW_SHOWDEFAULT);
    UpdateWindow(app->hwnd_main);
    SetFocus(app->hwnd_doc);

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    /* Clean teardown */
    if (app->hfont_ctrl) DeleteObject(app->hfont_ctrl);
    if (app->hfont_editor) DeleteObject(app->hfont_editor);
    if (app->hbr_editor) DeleteObject(app->hbr_editor);
    xp_free(app->toc_collapsed);
    xp_free(app->matches);
    xp_free(app->raw_utf8);
    md_doc_free(app->doc);
    layout_free(&app->layout);
    font_cache_free(&app->fc);
    render_surface_free(&app->surf_doc);
    render_surface_free(&app->surf_side);
    render_surface_free(&app->surf_status);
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
