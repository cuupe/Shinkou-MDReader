#include "i18n.h"

/* String keys for external UTF-8 .lang files (key=value) */
static const char* const I18N_KEYS[STR_COUNT] = {
    "app_name",
    "showcase_title",
    "showcase_status",
    "untitled",

    "menu_file",
    "menu_edit",
    "menu_view",
    "menu_nav",
    "menu_lang",
    "menu_help",

    "file_new",
    "file_open",
    "file_save",
    "file_save_as",
    "file_reload",
    "file_export_html",
    "file_autoreload",
    "file_demo",
    "file_exit",

    "edit_mode_read",
    "edit_mode_split",
    "edit_mode_write",
    "edit_undo",
    "edit_cut",
    "edit_copy",
    "edit_copy_link",
    "edit_paste",
    "edit_select_all",
    "edit_find",
    "edit_find_next",
    "edit_find_prev",

    "view_sidebar",
    "view_fold_all",
    "view_expand_all",
    "view_wide",
    "view_source",
    "view_theme_light",
    "view_theme_dark",
    "view_theme_sepia",
    "view_theme_cycle",
    "view_font_builtin_math",
    "view_font_system_math",
    "view_font_load_dir",
    "view_zoom_in",
    "view_zoom_out",
    "view_zoom_reset",

    "nav_back",
    "nav_forward",
    "nav_top",
    "nav_bottom",

    "lang_zh_cn",
    "lang_zh_tw",
    "lang_en_us",
    "lang_ja_jp",
    "lang_load_pack",
    "lang_export_template",

    "help_about",

    "tb_open",
    "tb_save",
    "tb_read",
    "tb_split",
    "tb_edit",
    "tb_theme",
    "tb_find",
    "tb_lang",

    "sidebar_outline",
    "sidebar_no_headings",
    "sidebar_collapse_tip",
    "sidebar_expand_tip",
    "find_prev_btn",
    "find_next_btn",

    "code_copy",
    "code_copied",
    "admon_note",
    "admon_tip",
    "admon_important",
    "admon_warning",
    "admon_caution",
    "footnotes_hdr",

    "stat_link",
    "stat_words",
    "stat_watch",
    "stat_modified",
    "stat_source_tag",
    "stat_mode_read",
    "stat_mode_split",
    "stat_mode_edit",
    "theme_light_name",
    "theme_dark_name",
    "theme_sepia_name",

    "msg_open_fail",
    "msg_save_fail",
    "msg_save_ok",
    "msg_unsaved_prompt",
    "msg_html_ok",
    "msg_html_fail",
    "msg_lang_loaded",
    "msg_lang_fail",
    "msg_lang_exported",
    "msg_fonts_loaded",
    "msg_about_title",
    "msg_about_body"
};

/* 简体中文 (zh-CN) */
static const WCHAR* const STR_ZH_CN[STR_COUNT] = {
    L"Shinkou MDReader",
    L"Shinkou MDReader v2.0.0 - 内置示例",
    L"内置功能示例（拖拽 .md 文件或按 Ctrl+O 打开）",
    L"未命名.md",

    L"文件(&F)",
    L"编辑(&E)",
    L"视图(&V)",
    L"导航(&N)",
    L"语言(&L)",
    L"帮助(&H)",

    L"新建(&N)\tCtrl+N",
    L"打开(&O)...\tCtrl+O",
    L"保存(&S)\tCtrl+S",
    L"另存为(&A)...\tCtrl+Shift+S",
    L"重新加载(&R)\tF5",
    L"导出 HTML(&E)...\tCtrl+E",
    L"文件变更时自动重载(&W)",
    L"打开内置示例(&D)",
    L"退出(&X)\tAlt+F4",

    L"纯阅读模式\tF2",
    L"分栏编辑与实时预览\tCtrl+M",
    L"全屏源码编辑模式",
    L"撤销(&U)\tCtrl+Z",
    L"剪切(&T)\tCtrl+X",
    L"复制(&C)\tCtrl+C",
    L"复制链接地址",
    L"粘贴(&P)\tCtrl+V",
    L"全选(&A)\tCtrl+A",
    L"查找(&F)...\tCtrl+F",
    L"查找下一个(&N)\tF3",
    L"查找上一个(&P)\tShift+F3",

    L"侧边目录大纲(&O)\tCtrl+B",
    L"全部折叠目录",
    L"全部展开目录",
    L"宽屏阅读模式(&W)\tCtrl+W",
    L"原始源码视图(&S)\tCtrl+U",
    L"主题：浅色 (Light)",
    L"主题：深色 (Dark)",
    L"主题：护眼纸感 (Sepia)",
    L"切换主题(&T)\tCtrl+T",
    L"数学字体：内置 XPMath（防 XP 方框）",
    L"数学字体：系统衬线字体",
    L"加载自定义字体目录 (fonts\\)...",
    L"放大(&I)\tCtrl+=",
    L"缩小(&O)\tCtrl+-",
    L"重置缩放 (100%)\tCtrl+0",

    L"后退(&B)\tAlt+Left",
    L"前进(&F)\tAlt+Right",
    L"回到顶部(&T)\tHome",
    L"跳至底部(&M)\tEnd",

    L"简体中文 (zh-CN)",
    L"繁體中文 (zh-TW)",
    L"English (en-US)",
    L"日本語 (ja-JP)",
    L"加载外部语言包 (.lang)...",
    L"导出语言包模板 (.lang)...",

    L"关于与快捷键(&A)...",

    L"打开",
    L"保存",
    L"阅读",
    L"分栏",
    L"编辑",
    L"主题",
    L"查找",
    L"简体",

    L"目录大纲",
    L"(无标题)",
    L"收纳侧边栏 (Ctrl+B)",
    L"展开侧边栏 (Ctrl+B)",
    L"上一个",
    L"下一个",

    L"复制",
    L"已复制!",
    L"提示",
    L"技巧",
    L"重要",
    L"警告",
    L"注意",
    L"脚注",

    L"链接: ",
    L" 词",
    L"热重载",
    L"已修改",
    L"[源码]",
    L"阅读",
    L"分栏编辑",
    L"编辑",
    L"浅色",
    L"深色",
    L"护眼",

    L"无法打开文件:\n",
    L"无法保存文件:\n",
    L"已保存文件。",
    L"当前文档有未保存的修改，是否先保存？",
    L"已成功导出独立 HTML5 文件。",
    L"导出 HTML 文件失败。",
    L"已成功加载外部语言包。",
    L"无法解析语言包文件，请确认其为 UTF-8 格式的 key=value 文本。",
    L"已导出语言包模板文件，编辑后可通过“语言 -> 加载外部语言包”加载。",
    L"已扫描并加载外部字体目录中的字体。",
    L"关于 Shinkou MDReader",
    L"Shinkou MDReader  v2.0.0\r\n"
    L"跨时代原生高性能 Markdown 阅读与编辑器\r\n"
    L"====================================================\r\n\r\n"
    L"【软件信息】\r\n"
    L"  名称：Shinkou MDReader\r\n"
    L"  版本：v2.0.0 (Build 2.0.0.0)\r\n"
    L"  架构：纯 C + Zero-CRT (/NODEFAULTLIB)，无外部运行库依赖\r\n"
    L"  兼容：Windows XP (SP0/SP2/SP3, 5.01 IA-32) 至 Windows 11\r\n"
    L"  渲染：双缓冲视口虚拟化原生 Win32 GDI + 原生二维 TeX 数学引擎\r\n"
    L"  功能：侧边栏一键收纳与目录树折叠、分栏实时编辑、多语言包、\r\n"
    L"        三套阅读主题、多编码自动识别、文件变更热重载与 HTML5 导出\r\n\r\n"
    L"【借用的开源库与第三方资源】\r\n"
    L"  1. MD4C (md4c.c / entity.c)\r\n"
    L"     作者：Martin Mitáš (https://github.com/mity/md4c)\r\n"
    L"     协议：MIT License\r\n"
    L"     用途：CommonMark 0.31.2 + GitHub Flavored Markdown 核心解析\r\n"
    L"           及 2,125 个 HTML5 命名实体解码表\r\n\r\n"
    L"  2. STIX Fonts (STIXGeneral -> 内嵌子集 XPMath)\r\n"
    L"     版权：STI Pub Companies\r\n"
    L"     协议：SIL Open Font License 1.1 (OFL-1.1)\r\n"
    L"     用途：内嵌 Regular (756 字形) 与 Italic (287 字形) TrueType\r\n"
    L"           数学/符号字体，通过 AddFontMemResourceEx 私有加载，\r\n"
    L"           彻底解决早期 Windows XP 数学公式与特殊符号显示方框问题\r\n\r\n"
    L"  3. Windows 原生系统接口\r\n"
    L"     静态依赖：KERNEL32 / USER32 / GDI32 / COMDLG32 / SHELL32\r\n"
    L"     动态增强：GDI+ (含 XP WinSxS 探测)、MSIMG32、DWMAPI、SHCORE\r\n\r\n"
    L"【常用快捷键】\r\n"
    L"  Ctrl+N / Ctrl+O / Ctrl+S  ：新建 / 打开 / 保存 (Ctrl+Shift+S 另存)\r\n"
    L"  F2 / Ctrl+M               ：切换阅读 / 分栏实时编辑模式\r\n"
    L"  Ctrl+B                    ：收纳 / 展开左侧目录大纲（支持层级折叠）\r\n"
    L"  Ctrl+F / F3 / Shift+F3    ：页内搜索与高亮跳转\r\n"
    L"  Ctrl+T / Ctrl+W / Ctrl+U  ：切换主题 / 宽屏模式 / 源码视图\r\n"
    L"  Ctrl+= / Ctrl+- / Ctrl+0  ：缩放（支持 Ctrl+滚轮）\r\n"
    L"  Alt+Left / Alt+Right      ：锚点与相对链接历史后退 / 前进\r\n"
    L"  Ctrl+E / F5               ：导出独立 HTML5 / 重新加载"
};

/* 繁體中文 (zh-TW) */
static const WCHAR* const STR_ZH_TW[STR_COUNT] = {
    L"Shinkou MDReader",
    L"Shinkou MDReader v2.0.0 - 內建範例",
    L"內建功能範例（拖曳 .md 檔案或按 Ctrl+O 開啟）",
    L"未命名.md",

    L"檔案(&F)",
    L"編輯(&E)",
    L"檢視(&V)",
    L"導覽(&N)",
    L"語言(&L)",
    L"說明(&H)",

    L"新增(&N)\tCtrl+N",
    L"開啟(&O)...\tCtrl+O",
    L"儲存(&S)\tCtrl+S",
    L"另存新檔(&A)...\tCtrl+Shift+S",
    L"重新載入(&R)\tF5",
    L"匯出 HTML(&E)...\tCtrl+E",
    L"檔案變更時自動重載(&W)",
    L"開啟內建範例(&D)",
    L"結束(&X)\tAlt+F4",

    L"純閱讀模式\tF2",
    L"分割編輯與即時預覽\tCtrl+M",
    L"全畫面原始碼編輯模式",
    L"復原(&U)\tCtrl+Z",
    L"剪下(&T)\tCtrl+X",
    L"複製(&C)\tCtrl+C",
    L"複製連結網址",
    L"貼上(&P)\tCtrl+V",
    L"全選(&A)\tCtrl+A",
    L"尋找(&F)...\tCtrl+F",
    L"找下一個(&N)\tF3",
    L"找上一個(&P)\tShift+F3",

    L"側邊目錄大綱(&O)\tCtrl+B",
    L"全部摺疊目錄",
    L"全部展開目錄",
    L"寬螢幕閱讀模式(&W)\tCtrl+W",
    L"原始碼檢視(&S)\tCtrl+U",
    L"主題：淺色 (Light)",
    L"主題：深色 (Dark)",
    L"主題：護眼紙感 (Sepia)",
    L"切換主題(&T)\tCtrl+T",
    L"數學字型：內建 XPMath（防 XP 方框）",
    L"數學字型：系統襯線字型",
    L"載入自訂字型資料夾 (fonts\\)...",
    L"放大(&I)\tCtrl+=",
    L"縮小(&O)\tCtrl+-",
    L"重設縮放 (100%)\tCtrl+0",

    L"上一頁(&B)\tAlt+Left",
    L"下一頁(&F)\tAlt+Right",
    L"捲動至頂部(&T)\tHome",
    L"捲動至底部(&M)\tEnd",

    L"简体中文 (zh-CN)",
    L"繁體中文 (zh-TW)",
    L"English (en-US)",
    L"日本語 (ja-JP)",
    L"載入外部語言包 (.lang)...",
    L"匯出語言包範本 (.lang)...",

    L"關於與快速鍵(&A)...",

    L"開啟",
    L"儲存",
    L"閱讀",
    L"分割",
    L"編輯",
    L"主題",
    L"尋找",
    L"繁體",

    L"目錄大綱",
    L"(無標題)",
    L"收納側邊欄 (Ctrl+B)",
    L"展開側邊欄 (Ctrl+B)",
    L"上一個",
    L"下一個",

    L"複製",
    L"已複製!",
    L"附註",
    L"提示",
    L"重要",
    L"警告",
    L"注意",
    L"註腳",

    L"連結: ",
    L" 詞",
    L"自動重載",
    L"已修改",
    L"[原始碼]",
    L"閱讀",
    L"分割編輯",
    L"編輯",
    L"淺色",
    L"深色",
    L"護眼",

    L"無法開啟檔案:\n",
    L"無法儲存檔案:\n",
    L"已儲存檔案。",
    L"目前文件有尚未儲存的變更，是否先儲存？",
    L"已成功匯出獨立 HTML5 檔案。",
    L"匯出 HTML 檔案失敗。",
    L"已成功載入外部語言包。",
    L"無法解析語言包檔案，請確認為 UTF-8 格式之 key=value 內容。",
    L"已匯出語言包範本檔案。",
    L"已掃描並載入外部字型資料夾中的字型。",
    L"關於 Shinkou MDReader",
    L"Shinkou MDReader  v2.0.0\r\n"
    L"跨時代原生高效能 Markdown 閱讀與編輯器\r\n"
    L"====================================================\r\n\r\n"
    L"【軟體資訊】\r\n"
    L"  名稱：Shinkou MDReader\r\n"
    L"  版本：v2.0.0 (Build 2.0.0.0)\r\n"
    L"  架構：純 C + Zero-CRT (/NODEFAULTLIB)，零外部執行階段相依\r\n"
    L"  相容：Windows XP (SP0/SP2/SP3, 5.01 IA-32) 至 Windows 11\r\n"
    L"  渲染：雙緩衝視埠虛擬化原生 GDI + 原生二維 TeX 數學引擎\r\n\r\n"
    L"【借用的開源函式庫與第三方資源】\r\n"
    L"  1. MD4C (md4c.c / entity.c)\r\n"
    L"     作者：Martin Mitáš (https://github.com/mity/md4c)\r\n"
    L"     授權：MIT License\r\n"
    L"     用途：CommonMark 0.31.2 + GitHub Flavored Markdown 解析核心\r\n"
    L"           與 2,125 個 HTML5 命名實體解碼表\r\n\r\n"
    L"  2. STIX Fonts (STIXGeneral -> 內嵌子集 XPMath)\r\n"
    L"     版權：STI Pub Companies\r\n"
    L"     授權：SIL Open Font License 1.1 (OFL-1.1)\r\n"
    L"     用途：內嵌 Regular (756 字形) 與 Italic (287 字形) TrueType\r\n"
    L"           數學/符號字型，徹底解決早期 Windows XP 公式方框問題\r\n\r\n"
    L"  3. Windows 原生系統介面\r\n"
    L"     靜態相依：KERNEL32 / USER32 / GDI32 / COMDLG32 / SHELL32\r\n"
    L"     動態增強：GDI+、MSIMG32、DWMAPI、SHCORE\r\n\r\n"
    L"【常用快速鍵】\r\n"
    L"  Ctrl+N / Ctrl+O / Ctrl+S  ：新增 / 開啟 / 儲存\r\n"
    L"  F2 / Ctrl+M               ：切換閱讀 / 分割即時編輯模式\r\n"
    L"  Ctrl+B                    ：收納 / 展開目錄大綱（支援層級摺疊）\r\n"
    L"  Ctrl+F / F3 / Ctrl+T      ：尋找 / 下一個 / 切換主題\r\n"
    L"  Ctrl+= / Ctrl+- / Ctrl+0  ：縮放  |  Ctrl+E ：匯出 HTML5"
};

/* English (en-US) */
static const WCHAR* const STR_EN_US[STR_COUNT] = {
    L"Shinkou MDReader",
    L"Shinkou MDReader v2.0.0 - Built-in Showcase",
    L"Built-in Showcase (Drop a .md file or press Ctrl+O)",
    L"Untitled.md",

    L"&File",
    L"&Edit",
    L"&View",
    L"&Navigate",
    L"&Language",
    L"&Help",

    L"&New\tCtrl+N",
    L"&Open...\tCtrl+O",
    L"&Save\tCtrl+S",
    L"Save &As...\tCtrl+Shift+S",
    L"&Reload\tF5",
    L"&Export HTML...\tCtrl+E",
    L"&Auto-Reload on File Change",
    L"Open Built-in &Showcase",
    L"E&xit\tAlt+F4",

    L"&Reader Mode\tF2",
    L"&Split Edit && Live Preview\tCtrl+M",
    L"Full &Editor Mode",
    L"&Undo\tCtrl+Z",
    L"Cu&t\tCtrl+X",
    L"&Copy\tCtrl+C",
    L"Copy Link URL",
    L"&Paste\tCtrl+V",
    L"Select &All\tCtrl+A",
    L"&Find...\tCtrl+F",
    L"Find &Next\tF3",
    L"Find &Previous\tShift+F3",

    L"&Outline Sidebar\tCtrl+B",
    L"Collapse All Headings",
    L"Expand All Headings",
    L"&Wide Reading Mode\tCtrl+W",
    L"Raw &Source View\tCtrl+U",
    L"Theme: &Light",
    L"Theme: &Dark",
    L"Theme: &Sepia",
    L"Cycle &Theme\tCtrl+T",
    L"Math Font: Built-in XPMath (XP Safe)",
    L"Math Font: System Serif",
    L"Reload Custom Fonts (fonts\\)...",
    L"Zoom &In\tCtrl+=",
    L"Zoom &Out\tCtrl+-",
    L"&Reset Zoom (100%)\tCtrl+0",

    L"&Back\tAlt+Left",
    L"&Forward\tAlt+Right",
    L"&Top of Document\tHome",
    L"&Bottom of Document\tEnd",

    L"简体中文 (zh-CN)",
    L"繁體中文 (zh-TW)",
    L"English (en-US)",
    L"日本語 (ja-JP)",
    L"Load Language Pack (.lang)...",
    L"Export Language Template (.lang)...",

    L"&About && Shortcuts...",

    L"Open",
    L"Save",
    L"Read",
    L"Split",
    L"Edit",
    L"Theme",
    L"Find",
    L"EN",

    L"OUTLINE",
    L"(No headings)",
    L"Collapse Sidebar (Ctrl+B)",
    L"Expand Sidebar (Ctrl+B)",
    L"Prev",
    L"Next",

    L"Copy",
    L"Copied!",
    L"NOTE",
    L"TIP",
    L"IMPORTANT",
    L"WARNING",
    L"CAUTION",
    L"Footnotes",

    L"Link: ",
    L" words",
    L"Watch",
    L"Modified",
    L"[Source]",
    L"Read",
    L"Split",
    L"Edit",
    L"Light",
    L"Dark",
    L"Sepia",

    L"Failed to open file:\n",
    L"Failed to save file:\n",
    L"File saved.",
    L"The current document has unsaved changes. Save before continuing?",
    L"Exported standalone HTML5 successfully.",
    L"Failed to write HTML file.",
    L"External language pack loaded successfully.",
    L"Failed to load language pack. Please provide a UTF-8 key=value .lang file.",
    L"Language template exported successfully.",
    L"Scanned and loaded custom fonts from fonts\\ directory.",
    L"About Shinkou MDReader",
    L"Shinkou MDReader  v2.0.0\r\n"
    L"Fast Native Markdown Reader & Editor for Windows XP - Windows 11\r\n"
    L"====================================================\r\n\r\n"
    L"[Application Info]\r\n"
    L"  Product : Shinkou MDReader\r\n"
    L"  Version : v2.0.0 (Build 2.0.0.0)\r\n"
    L"  Runtime : Pure C + Zero-CRT (/NODEFAULTLIB), zero external DLLs\r\n"
    L"  OS      : Windows XP (SP0/SP2/SP3, 5.01 IA-32) through Windows 11\r\n"
    L"  Engine  : Virtualized Double-Buffered Win32 GDI + Native 2D TeX Math\r\n\r\n"
    L"[Third-Party Libraries & Credits]\r\n"
    L"  1. MD4C (md4c.c / entity.c)\r\n"
    L"     Author  : Martin Mitáš (https://github.com/mity/md4c)\r\n"
    L"     License : MIT License\r\n"
    L"     Usage   : CommonMark 0.31.2 + GitHub Flavored Markdown parser\r\n"
    L"               and 2,125 HTML5 named entity decoding table\r\n\r\n"
    L"  2. STIX Fonts (STIXGeneral -> Embedded XPMath Subset)\r\n"
    L"     Notice  : Copyright (c) STI Pub Companies\r\n"
    L"     License : SIL Open Font License 1.1 (OFL-1.1)\r\n"
    L"     Usage   : Embedded Regular (756 glyphs) & Italic (287 glyphs)\r\n"
    L"               TrueType math/symbol fonts loaded via AddFontMemResourceEx,\r\n"
    L"               preventing missing-glyph tofu boxes on early Windows XP\r\n\r\n"
    L"  3. Native Windows System Libraries\r\n"
    L"     Static  : KERNEL32 / USER32 / GDI32 / COMDLG32 / SHELL32\r\n"
    L"     Dynamic : GDI+ (with XP WinSxS probe), MSIMG32, DWMAPI, SHCORE\r\n\r\n"
    L"[Keyboard Shortcuts]\r\n"
    L"  Ctrl+N / Ctrl+O / Ctrl+S  : New / Open / Save (Ctrl+Shift+S Save As)\r\n"
    L"  F2 / Ctrl+M               : Toggle Reader / Split Live Preview Editor\r\n"
    L"  Ctrl+B                    : Collapse / Expand Outline Sidebar\r\n"
    L"  Ctrl+F / F3 / Shift+F3    : Find / Next / Previous\r\n"
    L"  Ctrl+T / Ctrl+W / Ctrl+U  : Theme / Wide Mode / Raw Source\r\n"
    L"  Ctrl+= / Ctrl+- / Ctrl+0  : Zoom (or Ctrl+MouseWheel)\r\n"
    L"  Alt+Left / Alt+Right      : Navigation History Back / Forward\r\n"
    L"  Ctrl+E / F5               : Export HTML5 / Reload"
};

/* 日本語 (ja-JP) */
static const WCHAR* const STR_JA_JP[STR_COUNT] = {
    L"Shinkou MDReader",
    L"Shinkou MDReader v2.0.0 - 内蔵デモ",
    L"内蔵デモ（.md ファイルをドロップまたは Ctrl+O で開く）",
    L"無題.md",

    L"ファイル(&F)",
    L"編集(&E)",
    L"表示(&V)",
    L"移動(&N)",
    L"言語(&L)",
    L"ヘルプ(&H)",

    L"新規作成(&N)\tCtrl+N",
    L"開く(&O)...\tCtrl+O",
    L"保存(&S)\tCtrl+S",
    L"名前を付けて保存(&A)...\tCtrl+Shift+S",
    L"再読み込み(&R)\tF5",
    L"HTML エクスポート(&E)...\tCtrl+E",
    L"ファイル変更時に自動再読込(&W)",
    L"内蔵デモを開く(&D)",
    L"終了(&X)\tAlt+F4",

    L"閲覧モード\tF2",
    L"分割編集とリアルタイムプレビュー\tCtrl+M",
    L"エディタ専用モード",
    L"元に戻す(&U)\tCtrl+Z",
    L"切り取り(&T)\tCtrl+X",
    L"コピー(&C)\tCtrl+C",
    L"リンク URL をコピー",
    L"貼り付け(&P)\tCtrl+V",
    L"すべて選択(&A)\tCtrl+A",
    L"検索(&F)...\tCtrl+F",
    L"次を検索(&N)\tF3",
    L"前を検索(&P)\tShift+F3",

    L"目次サイドバー(&O)\tCtrl+B",
    L"見出しをすべて折りたたむ",
    L"見出しをすべて展開",
    L"ワイド表示モード(&W)\tCtrl+W",
    L"ソース表示(&S)\tCtrl+U",
    L"テーマ：ライト (Light)",
    L"テーマ：ダーク (Dark)",
    L"テーマ：セピア (Sepia)",
    L"テーマ切替(&T)\tCtrl+T",
    L"数式フォント：内蔵 XPMath (XP 豆腐対策)",
    L"数式フォント：システム明朝/セリフ",
    L"カスタムフォント読込 (fonts\\)...",
    L"拡大(&I)\tCtrl+=",
    L"縮小(&O)\tCtrl+-",
    L"ズームリセット (100%)\tCtrl+0",

    L"戻る(&B)\tAlt+Left",
    L"進む(&F)\tAlt+Right",
    L"先頭へ(&T)\tHome",
    L"末尾へ(&M)\tEnd",

    L"简体中文 (zh-CN)",
    L"繁體中文 (zh-TW)",
    L"English (en-US)",
    L"日本語 (ja-JP)",
    L"外部言語パックを読込 (.lang)...",
    L"言語パックテンプレートを出力 (.lang)...",

    L"バージョン情報とショートカット(&A)...",

    L"開く",
    L"保存",
    L"閲覧",
    L"分割",
    L"編集",
    L"テーマ",
    L"検索",
    L"日本語",

    L"目次",
    L"(見出しなし)",
    L"サイドバーを折りたたむ (Ctrl+B)",
    L"サイドバーを展開 (Ctrl+B)",
    L"前へ",
    L"次へ",

    L"コピー",
    L"コピー済!",
    L"注記",
    L"ヒント",
    L"重要",
    L"警告",
    L"注意",
    L"脚注",

    L"リンク: ",
    L" 語",
    L"監視中",
    L"変更あり",
    L"[ソース]",
    L"閲覧",
    L"分割編集",
    L"編集",
    L"ライト",
    L"ダーク",
    L"セピア",

    L"ファイルを開けませんでした:\n",
    L"ファイルを保存できませんでした:\n",
    L"保存しました。",
    L"未保存の変更があります。続行する前に保存しますか？",
    L"スタンドアロン HTML5 を出力しました。",
    L"HTML ファイルの書き出しに失敗しました。",
    L"外部言語パックを読み込みました。",
    L"言語パックの読み込みに失敗しました。UTF-8 の key=value 形式を確認してください。",
    L"言語パックテンプレートを出力しました。",
    L"fonts\\ フォルダからカスタムフォントを読み込みました。",
    L"Shinkou MDReader について",
    L"Shinkou MDReader  v2.0.0\r\n"
    L"Windows XP ～ Windows 11 対応 高速ネイティブ Markdown リーダー＆エディタ\r\n"
    L"====================================================\r\n\r\n"
    L"【ソフトウェア情報】\r\n"
    L"  製品名：Shinkou MDReader\r\n"
    L"  バージョン：v2.0.0 (Build 2.0.0.0)\r\n"
    L"  構成：純 C + Zero-CRT (/NODEFAULTLIB)、外部ランタイム不要\r\n"
    L"  対応 OS：Windows XP (SP0/SP2/SP3, 5.01 IA-32) ～ Windows 11\r\n"
    L"  描画：仮想化ダブルバッファ GDI + ネイティブ 2D TeX 数式レンダラ\r\n\r\n"
    L"【利用しているオープンソースライブラリ・クレジット】\r\n"
    L"  1. MD4C (md4c.c / entity.c)\r\n"
    L"     作者：Martin Mitáš (https://github.com/mity/md4c)\r\n"
    L"     ライセンス：MIT License\r\n"
    L"     用途：CommonMark 0.31.2 + GitHub Flavored Markdown パーサ\r\n"
    L"           および 2,125 種の HTML5 文字参照デコード表\r\n\r\n"
    L"  2. STIX Fonts (STIXGeneral -> 内蔵サブセット XPMath)\r\n"
    L"     著作権：STI Pub Companies\r\n"
    L"     ライセンス：SIL Open Font License 1.1 (OFL-1.1)\r\n"
    L"     用途：Regular (756 グリフ) / Italic (287 グリフ) TrueType 数式\r\n"
    L"           フォントを内蔵し、初期 Windows XP での文字化け(豆腐)を防止\r\n\r\n"
    L"  3. Windows ネイティブ API\r\n"
    L"     静的：KERNEL32 / USER32 / GDI32 / COMDLG32 / SHELL32\r\n"
    L"     動的：GDI+ / MSIMG32 / DWMAPI / SHCORE\r\n\r\n"
    L"【ショートカットキー】\r\n"
    L"  Ctrl+N / Ctrl+O / Ctrl+S  ：新規 / 開く / 保存\r\n"
    L"  F2 / Ctrl+M               ：閲覧 / 分割リアルタイム編集切替\r\n"
    L"  Ctrl+B                    ：目次サイドバー収納・展開（階層折りたたみ対応）\r\n"
    L"  Ctrl+F / F3 / Ctrl+T      ：検索 / 次へ / テーマ切替\r\n"
    L"  Ctrl+= / Ctrl+- / Ctrl+0  ：ズーム  |  Ctrl+E ：HTML5 出力"
};

static const WCHAR* const* const BUILTIN_TABLES[LANG_BUILTIN_COUNT] = {
    STR_ZH_CN,
    STR_ZH_TW,
    STR_EN_US,
    STR_JA_JP
};

static LangId g_cur_lang = LANG_ZH_CN;
static WCHAR* g_custom_strings[STR_COUNT];
static int    g_has_custom = 0;

static void clear_custom(void) {
    int i;
    for (i = 0; i < STR_COUNT; i++) {
        xp_free(g_custom_strings[i]);
        g_custom_strings[i] = NULL;
    }
    g_has_custom = 0;
}

void i18n_init(void) {
    LANGID lid = GetUserDefaultUILanguage();
    WORD primary = PRIMARYLANGID(lid);
    WORD sub     = SUBLANGID(lid);
    clear_custom();
    if (primary == LANG_CHINESE) {
        if (sub == SUBLANG_CHINESE_SIMPLIFIED || sub == SUBLANG_CHINESE_SINGAPORE) {
            g_cur_lang = LANG_ZH_CN;
        } else {
            g_cur_lang = LANG_ZH_TW;
        }
    } else if (primary == LANG_JAPANESE) {
        g_cur_lang = LANG_JA_JP;
    } else {
        g_cur_lang = LANG_EN_US;
    }
}

void i18n_free(void) {
    clear_custom();
}

void i18n_set_lang(LangId id) {
    if (id >= 0 && id < LANG_BUILTIN_COUNT) {
        g_cur_lang = id;
    } else if (id == LANG_CUSTOM && g_has_custom) {
        g_cur_lang = LANG_CUSTOM;
    }
}

LangId i18n_get_lang(void) {
    return g_cur_lang;
}

const WCHAR* i18n_get(I18nId id) {
    if (id < 0 || id >= STR_COUNT) return L"";
    if (g_cur_lang == LANG_CUSTOM && g_custom_strings[id]) {
        return g_custom_strings[id];
    }
    {
        LangId fb = (g_cur_lang >= 0 && g_cur_lang < LANG_BUILTIN_COUNT) ? g_cur_lang : LANG_EN_US;
        return BUILTIN_TABLES[fb][id];
    }
}

const WCHAR* i18n_lang_short_name(void) {
    return i18n_get(STR_TB_LANG);
}

static int find_key_index(const char* key, size_t len) {
    int i;
    for (i = 0; i < STR_COUNT; i++) {
        if (xp_strlen(I18N_KEYS[i]) == len && xp_strnicmp(I18N_KEYS[i], key, len) == 0) {
            return i;
        }
    }
    return -1;
}

int i18n_load_file(const WCHAR* path) {
    size_t ulen = 0, pos = 0;
    char* utf8 = xp_read_file_as_utf8(path, &ulen, NULL);
    int loaded = 0;
    if (!utf8) return 0;

    clear_custom();
    while (pos < ulen) {
        size_t ls = pos, le = pos, eq = 0;
        while (le < ulen && utf8[le] != '\n' && utf8[le] != '\r') le++;
        /* Skip comments & blank lines */
        {
            size_t ks = ls;
            while (ks < le && (utf8[ks] == ' ' || utf8[ks] == '\t')) ks++;
            if (ks < le && utf8[ks] != '#' && utf8[ks] != ';' && utf8[ks] != '[') {
                eq = ks;
                while (eq < le && utf8[eq] != '=') eq++;
                if (eq > ks && eq < le) {
                    size_t ke = eq;
                    size_t vs = eq + 1, ve = le;
                    int idx;
                    while (ke > ks && (utf8[ke - 1] == ' ' || utf8[ke - 1] == '\t')) ke--;
                    while (vs < ve && (utf8[vs] == ' ' || utf8[vs] == '\t')) vs++;
                    idx = find_key_index(utf8 + ks, ke - ks);
                    if (idx >= 0) {
                        /* Unescape \n and \t into clean UTF-8 then convert to UTF-16 */
                        XpBuf tmp;
                        size_t k;
                        xp_buf_init(&tmp);
                        for (k = vs; k < ve; k++) {
                            if (utf8[k] == '\\' && k + 1 < ve) {
                                if (utf8[k + 1] == 'n') { xp_buf_append_ch(&tmp, '\n'); k++; continue; }
                                if (utf8[k + 1] == 't') { xp_buf_append_ch(&tmp, '\t'); k++; continue; }
                                if (utf8[k + 1] == '\\') { xp_buf_append_ch(&tmp, '\\'); k++; continue; }
                            }
                            xp_buf_append_ch(&tmp, utf8[k]);
                        }
                        xp_free(g_custom_strings[idx]);
                        g_custom_strings[idx] = xp_utf8_to_wide(tmp.data ? tmp.data : "", tmp.len, NULL);
                        xp_buf_free(&tmp);
                        loaded++;
                    }
                }
            }
        }
        pos = le;
        if (pos < ulen && utf8[pos] == '\r') pos++;
        if (pos < ulen && utf8[pos] == '\n') pos++;
    }
    xp_free(utf8);
    if (loaded > 0) {
        g_has_custom = 1;
        g_cur_lang = LANG_CUSTOM;
    }
    return loaded;
}

int i18n_export_template(const WCHAR* path) {
    XpBuf out;
    int i, ok;
    xp_buf_init(&out);
    xp_buf_append_str(&out, "# Shinkou MDReader Language Pack (UTF-8)\r\n"
                            "# Format: key=value (supports \\n and \\t escapes)\r\n\r\n");
    for (i = 0; i < STR_COUNT; i++) {
        const WCHAR* ws = i18n_get((I18nId)i);
        size_t ulen = 0, k;
        char* u8 = xp_wide_to_utf8(ws, xp_wcslen(ws), &ulen);
        xp_buf_append_str(&out, I18N_KEYS[i]);
        xp_buf_append_ch(&out, '=');
        if (u8) {
            for (k = 0; k < ulen; k++) {
                if (u8[k] == '\n') xp_buf_append_str(&out, "\\n");
                else if (u8[k] == '\t') xp_buf_append_str(&out, "\\t");
                else if (u8[k] == '\\') xp_buf_append_str(&out, "\\\\");
                else if (u8[k] != '\r') xp_buf_append_ch(&out, u8[k]);
            }
            xp_free(u8);
        }
        xp_buf_append_str(&out, "\r\n");
    }
    ok = xp_write_file_bytes(path, out.data, out.len);
    xp_buf_free(&out);
    return ok;
}
