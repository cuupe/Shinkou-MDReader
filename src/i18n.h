#ifndef I18N_H
#define I18N_H

#include "xp_crt.h"

typedef enum LangId {
    LANG_ZH_CN = 0,
    LANG_ZH_TW = 1,
    LANG_EN_US = 2,
    LANG_JA_JP = 3,
    LANG_CUSTOM = 4,
    LANG_BUILTIN_COUNT = 4
} LangId;

typedef enum I18nId {
    STR_APP_NAME = 0,
    STR_SHOWCASE_TITLE,
    STR_SHOWCASE_STATUS,
    STR_UNTITLED,

    /* Top menus */
    STR_MENU_FILE,
    STR_MENU_EDIT,
    STR_MENU_VIEW,
    STR_MENU_NAV,
    STR_MENU_LANG,
    STR_MENU_HELP,

    /* File menu */
    STR_FILE_NEW,
    STR_FILE_OPEN,
    STR_FILE_SAVE,
    STR_FILE_SAVE_AS,
    STR_FILE_RELOAD,
    STR_FILE_EXPORT_HTML,
    STR_FILE_AUTORELOAD,
    STR_FILE_DEMO,
    STR_FILE_EXIT,

    /* Edit menu */
    STR_EDIT_MODE_READ,
    STR_EDIT_MODE_SPLIT,
    STR_EDIT_MODE_WRITE,
    STR_EDIT_UNDO,
    STR_EDIT_CUT,
    STR_EDIT_COPY,
    STR_EDIT_COPY_LINK,
    STR_EDIT_PASTE,
    STR_EDIT_SELECT_ALL,
    STR_EDIT_FIND,
    STR_EDIT_FIND_NEXT,
    STR_EDIT_FIND_PREV,

    /* View menu */
    STR_VIEW_SIDEBAR,
    STR_VIEW_FOLD_ALL,
    STR_VIEW_EXPAND_ALL,
    STR_VIEW_WIDE,
    STR_VIEW_SOURCE,
    STR_VIEW_THEME_LIGHT,
    STR_VIEW_THEME_DARK,
    STR_VIEW_THEME_SEPIA,
    STR_VIEW_THEME_CYCLE,
    STR_VIEW_FONT_BUILTIN_MATH,
    STR_VIEW_FONT_SYSTEM_MATH,
    STR_VIEW_FONT_LOAD_DIR,
    STR_VIEW_ZOOM_IN,
    STR_VIEW_ZOOM_OUT,
    STR_VIEW_ZOOM_RESET,

    /* Navigate menu */
    STR_NAV_BACK,
    STR_NAV_FORWARD,
    STR_NAV_TOP,
    STR_NAV_BOTTOM,

    /* Language menu */
    STR_LANG_ZH_CN,
    STR_LANG_ZH_TW,
    STR_LANG_EN_US,
    STR_LANG_JA_JP,
    STR_LANG_LOAD_PACK,
    STR_LANG_EXPORT_TEMPLATE,

    /* Help menu */
    STR_HELP_ABOUT,

    /* Toolbar buttons */
    STR_TB_OPEN,
    STR_TB_SAVE,
    STR_TB_READ,
    STR_TB_SPLIT,
    STR_TB_EDIT,
    STR_TB_THEME,
    STR_TB_FIND,
    STR_TB_LANG,

    /* Sidebar & Find bar */
    STR_SIDEBAR_OUTLINE,
    STR_SIDEBAR_NO_HEADINGS,
    STR_SIDEBAR_COLLAPSE_TIP,
    STR_SIDEBAR_EXPAND_TIP,
    STR_FIND_PREV_BTN,
    STR_FIND_NEXT_BTN,

    /* Code block & Admonitions */
    STR_CODE_COPY,
    STR_CODE_COPIED,
    STR_ADMON_NOTE,
    STR_ADMON_TIP,
    STR_ADMON_IMPORTANT,
    STR_ADMON_WARNING,
    STR_ADMON_CAUTION,
    STR_FOOTNOTES_HDR,

    /* Status bar fragments */
    STR_STAT_LINK,
    STR_STAT_WORDS,
    STR_STAT_WATCH,
    STR_STAT_MODIFIED,
    STR_STAT_SOURCE_TAG,
    STR_STAT_MODE_READ,
    STR_STAT_MODE_SPLIT,
    STR_STAT_MODE_EDIT,
    STR_THEME_LIGHT_NAME,
    STR_THEME_DARK_NAME,
    STR_THEME_SEPIA_NAME,

    /* Dialogs & messages */
    STR_MSG_OPEN_FAIL,
    STR_MSG_SAVE_FAIL,
    STR_MSG_SAVE_OK,
    STR_MSG_UNSAVED_PROMPT,
    STR_MSG_HTML_OK,
    STR_MSG_HTML_FAIL,
    STR_MSG_LANG_LOADED,
    STR_MSG_LANG_FAIL,
    STR_MSG_LANG_EXPORTED,
    STR_MSG_FONTS_LOADED,
    STR_MSG_ABOUT_TITLE,
    STR_MSG_ABOUT_BODY,

    STR_COUNT
} I18nId;

void         i18n_init(void);
void         i18n_free(void);
void         i18n_set_lang(LangId id);
LangId       i18n_get_lang(void);
const WCHAR* i18n_get(I18nId id);
const WCHAR* i18n_lang_short_name(void);

/* Load external UTF-8 key=value .lang file (returns number of keys loaded, <=0 on fail) */
int          i18n_load_file(const WCHAR* path);

/* Export a complete UTF-8 .lang template based on current language */
int          i18n_export_template(const WCHAR* path);

#endif /* I18N_H */
