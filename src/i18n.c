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
    "menu_anno",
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
    "view_smooth_scroll",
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
    "msg_about_body",

    "anno_tool_select",
    "anno_tool_highlight",
    "anno_tool_pen",
    "anno_tool_marker",
    "anno_tool_eraser",
    "anno_hl_apply",
    "anno_hl_remove",
    "anno_hl_remove_here",
    "anno_sub_hl_color",
    "anno_hl_yellow",
    "anno_hl_green",
    "anno_hl_blue",
    "anno_hl_pink",
    "anno_hl_purple",
    "anno_color_custom",
    "anno_sub_pen_color",
    "anno_pen_red",
    "anno_pen_orange",
    "anno_pen_yellow",
    "anno_pen_green",
    "anno_pen_blue",
    "anno_pen_purple",
    "anno_sub_pen_width",
    "anno_width_thin",
    "anno_width_med",
    "anno_width_thick",
    "anno_width_marker",
    "anno_sub_read_bg",
    "anno_bg_custom",
    "anno_fg_custom",
    "anno_bg_green",
    "anno_bg_cream",
    "anno_bg_gray",
    "anno_bg_navy",
    "anno_bg_reset",
    "anno_undo",
    "anno_clear_strokes",
    "anno_clear_hl",
    "anno_clear_all",
    "anno_save_note",
    "anno_import_note",
    "stat_tool_hl",
    "stat_tool_pen",
    "stat_tool_marker",
    "stat_tool_eraser",
    "stat_anno_tag",
    "msg_note_saved",
    "msg_note_save_fail",
    "msg_note_import_ok",
    "msg_note_open_fail",
    "msg_note_format_err",
    "msg_note_mismatch",
    "msg_note_mismatch_tail",

    "anno_auto_align",
    "anno_fg_apply",
    "anno_underline_apply",
    "anno_wavy_apply",
    "anno_strike_apply",
    "anno_sub_text_deco",
    "anno_sub_fg_color",
    "anno_fg_red",
    "anno_fg_blue",
    "anno_fg_green",
    "anno_fg_orange",
    "anno_fg_purple",
    "anno_fg_gray",

    "anno_redo",
    "anno_tool_eyedrop",
    "stat_tool_eyedrop",
    "eyedrop_set_pen",
    "eyedrop_set_hl",
    "eyedrop_set_fg",
    "eyedrop_set_bg",
    "eyedrop_copy_hex",
    "ctx_find_sel",
    "ctx_open_link",
    "ctx_copy_code",
    "ctx_sub_tools",
    "ctx_sub_brush",
    "ctx_sub_note_file",
    "ctx_custom_apply",

    "anno_bg_img_pick",
    "anno_bg_img_clear",
    "anno_sub_bg_fit",
    "anno_bgfit_cover",
    "anno_bgfit_contain",
    "anno_bgfit_stretch",
    "anno_bgfit_tile",
    "anno_bgfit_center",
    "anno_sub_bg_proc",
    "anno_bg_auto_proc",
    "anno_bg_op_20",
    "anno_bg_op_35",
    "anno_bg_op_55",
    "anno_bg_op_80",
    "anno_bg_op_100",
    "msg_bg_img_fail",

    "stat_readonly",
    "msg_demo_readonly",
    "msg_demo_no_save",

    "msg_unsaved_anno_prompt",
    "anno_export_notes",
    "msg_notes_export_ok",
    "msg_notes_export_fail",
    "file_print",
    "msg_print_fail",

    "diag_view_source",
    "diag_view_graph",
    "diag_zoom_viewer",
    "diag_copy_img",
    "diag_export_svg",
    "diag_export_png",
    "diag_ctx_toggle_src",
    "diag_ctx_viewer",
    "diag_ctx_copy_src",
    "diag_ctx_copy_img",
    "diag_ctx_export_svg",
    "diag_ctx_export_png",
    "diag_viewer_title",
    "diag_parse_err",
    "diag_unsupported",
    "msg_diag_img_copied",
    "msg_diag_export_ok",
    "msg_diag_export_fail",

    "img_ctx_viewer",
    "img_ctx_copy",
    "img_ctx_save_as",
    "img_viewer_title"
};

/* 简体中文 (zh-CN) */
static const WCHAR* const STR_ZH_CN[STR_COUNT] = {
    L"Shinkou MDReader",
    L"Shinkou MDReader v2.5.2 - 内置示例",
    L"内置功能示例（拖拽 .md 文件或按 Ctrl+O 打开）",
    L"未命名.md",

    L"文件(&F)",
    L"编辑(&E)",
    L"视图(&V)",
    L"标注(&A)",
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
    L"平滑滚动(&M)",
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
    L"Shinkou MDReader  v2.5.2\r\n"
    L"跨时代原生高性能 Markdown 阅读与编辑器\r\n"
    L"====================================================\r\n\r\n"
    L"【软件信息】\r\n"
    L"  名称：Shinkou MDReader\r\n"
    L"  版本：v2.5.2 (Build 2.5.2.0)\r\n"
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
    L"  Ctrl+E / F5               ：导出独立 HTML5 / 重新加载\r\n"
    L"  Ctrl+H / Ctrl+Shift+Z     ：选中文本设背景 / 撤销上一条标注\r\n"
    L"  Ctrl+Shift+M / Shift+I    ：保存 / 导入独立 .mdnote 标注文件",

    L"指针选择模式\tEsc",
    L"文本背景荧光笔（拖选设背景）",
    L"自由画笔（实色）",
    L"半透明马克笔",
    L"橡皮擦（擦除画笔/背景）",
    L"为选中文本设置背景色\tCtrl+H",
    L"清除选中区域文本背景",
    L"移除此处文本背景",
    L"文本背景色",
    L"暖黄 (#FFF3A3)",
    L"薄荷绿 (#C6F6D5)",
    L"天空蓝 (#BEE3F8)",
    L"樱花粉 (#FED7E2)",
    L"薰衣草紫 (#E9D8FD)",
    L"自定义颜色...",
    L"画笔颜色",
    L"朱红 (#E03131)",
    L"亮橙 (#F76707)",
    L"暖黄 (#FAB005)",
    L"翠绿 (#2F9E44)",
    L"钴蓝 (#1971C2)",
    L"紫罗兰 (#9C36B5)",
    L"画笔粗细",
    L"细 (2px)",
    L"中 (4px)",
    L"粗 (7px)",
    L"宽马克笔 (16px)",
    L"自定义阅读背景",
    L"自定义阅读背景色...",
    L"自定义正文文字色...",
    L"预设：豆沙护眼绿",
    L"预设：温暖羊皮纸",
    L"预设：柔和浅灰",
    L"预设：静谧深夜蓝",
    L"恢复主题默认配色",
    L"撤销标注\tCtrl+Z",
    L"清除全部画笔",
    L"清除全部文本背景",
    L"清除全部标注",
    L"单独保存标注为 .mdnote...\tCtrl+Shift+M",
    L"导入标注 .mdnote...\tCtrl+Shift+I",
    L"荧光笔",
    L"画笔",
    L"马克笔",
    L"橡皮擦",
    L"标注: ",
    L"已单独保存标注到 .mdnote 文件（原 Markdown 文件未被修改）。",
    L"无法保存 .mdnote 标注文件:\n",
    L"已成功导入 .mdnote 标注文件。",
    L"无法读取 .mdnote 文件:\n",
    L"无效的 .mdnote 文件格式。",
    L"拒绝导入：该 .mdnote 文件属于不同的 Markdown 文档！\n\n标注原属文档：",
    L"\n\n不同 Markdown 文件禁止跨文档导入标注，请先打开对应的原 .md 文件。",

    L"画笔自动对齐（吸附文字行/直线）",
    L"修改选中文字颜色\tCtrl+Shift+C",
    L"为选中文本添加下划线",
    L"为选中文本添加波浪线",
    L"为选中文本添加删除线",
    L"选中文本样式",
    L"文字标注颜色",
    L"朱红 (#C92A2A)",
    L"钴蓝 (#1864AB)",
    L"翠绿 (#2B8A3E)",
    L"琥珀橙 (#D9480F)",
    L"紫罗兰 (#862E9C)",
    L"暗灰 (#6C757D)",

    L"重做标注\tCtrl+Y",
    L"吸管取色（页面拾色）",
    L"吸管取色",
    L"设为画笔颜色",
    L"设为文本背景色",
    L"设为文字标注颜色",
    L"设为自定义阅读背景",
    L"复制色值",
    L"在文档中查找所选文本",
    L"打开链接",
    L"复制此代码块",
    L"快速切换标注工具",
    L"画笔颜色与粗细",
    L".mdnote 标注文件",
    L"自定义取色并应用...",

    L"选择阅读背景图片...",
    L"清除背景图片",
    L"背景图裁剪模式",
    L"裁切铺满（居中裁剪）",
    L"完整适应（保持比例）",
    L"拉伸填满",
    L"平铺纹理",
    L"原始居中（裁剪超界）",
    L"背景图自动处理与透明度",
    L"自动柔化护眼处理（推荐）",
    L"透明度：20%（极淡护眼）",
    L"透明度：35%（推荐阅读）",
    L"透明度：55%（清晰可见）",
    L"透明度：80%（浓厚背景）",
    L"透明度：100%（原图无遮罩）",
    L"无法加载背景图片（支持 PNG/JPG/BMP/GIF）：\n",

    L"只读示例",
    L"内置示例文档受只读保护，不允许修改。\n\n如需编辑内容，请按 Ctrl+N 新建文档，或按 Ctrl+O 打开其他 Markdown 文件。",
    L"内置示例文档受只读保护，不允许保存或另存为。\n\n如需编写并保存文档，请按 Ctrl+N 新建文档或打开您自己的 Markdown 文件。",

    L"当前文档有未保存的阅读标注，是否在继续前导出为 .mdnote 文件？",
    L"导出标注为 Markdown 复习笔记...",
    L"已成功将阅读标注导出为 Markdown 复习笔记。",
    L"导出复习笔记失败。",
    L"打印 / 导出 PDF(&P)...\tCtrl+P",
    L"打印失败，请检查打印机或 Microsoft Print to PDF 配置。",

    L"源码",
    L"图形",
    L"放大",
    L"复制图",
    L"SVG",
    L"PNG",
    L"切换图表 / 源码视图",
    L"在独立图表查看器中打开（缩放与平移）...",
    L"复制图表 Mermaid 源码",
    L"复制图表为图片",
    L"导出图表为 SVG 矢量图...",
    L"导出图表为 PNG 图片...",
    L"图表查看器（滚轮缩放 / 拖动平移 / 双击适应窗口）",
    L"图表解析失败",
    L"暂未支持的图表类型（已保留并显示源码）",
    L"已将图表图片复制到剪贴板。",
    L"图表导出成功。",
    L"图表导出失败。",

    L"在图片查看器中打开（缩放 / 旋转）...",
    L"复制图片",
    L"图片另存为...",
    L"图片查看器（滚轮缩放 / 拖动平移 / R 旋转 / 双击适应）"
};

/* 繁體中文 (zh-TW) */
static const WCHAR* const STR_ZH_TW[STR_COUNT] = {
    L"Shinkou MDReader",
    L"Shinkou MDReader v2.5.2 - 內建範例",
    L"內建功能範例（拖曳 .md 檔案或按 Ctrl+O 開啟）",
    L"未命名.md",

    L"檔案(&F)",
    L"編輯(&E)",
    L"檢視(&V)",
    L"標註(&A)",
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
    L"平滑捲動(&M)",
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
    L"Shinkou MDReader  v2.5.2\r\n"
    L"跨時代原生高效能 Markdown 閱讀與編輯器\r\n"
    L"====================================================\r\n\r\n"
    L"【軟體資訊】\r\n"
    L"  名稱：Shinkou MDReader\r\n"
    L"  版本：v2.5.2 (Build 2.5.2.0)\r\n"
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
    L"  Ctrl+= / Ctrl+- / Ctrl+0  ：縮放  |  Ctrl+E ：匯出 HTML5\r\n"
    L"  Ctrl+H / Ctrl+Shift+M/I   ：選取文字背景 / 儲存與匯入 .mdnote",

    L"指標選取模式\tEsc",
    L"文字背景螢光筆（拖選設背景）",
    L"自由畫筆（實色）",
    L"半透明麥克筆",
    L"橡皮擦（擦除畫筆/背景）",
    L"為選取文字設定背景色\tCtrl+H",
    L"清除選取區域文字背景",
    L"移除此處文字背景",
    L"文字背景色",
    L"暖黃 (#FFF3A3)",
    L"薄荷綠 (#C6F6D5)",
    L"天空藍 (#BEE3F8)",
    L"櫻花粉 (#FED7E2)",
    L"薰衣草紫 (#E9D8FD)",
    L"自訂顏色...",
    L"畫筆顏色",
    L"朱紅 (#E03131)",
    L"亮橙 (#F76707)",
    L"暖黃 (#FAB005)",
    L"翠綠 (#2F9E44)",
    L"鈷藍 (#1971C2)",
    L"紫羅蘭 (#9C36B5)",
    L"畫筆粗細",
    L"細 (2px)",
    L"中 (4px)",
    L"粗 (7px)",
    L"寬麥克筆 (16px)",
    L"自訂閱讀背景",
    L"自訂閱讀背景色...",
    L"自訂正文文字色...",
    L"預設：豆沙護眼綠",
    L"預設：溫暖羊皮紙",
    L"預設：柔和淺灰",
    L"預設：靜謐深夜藍",
    L"恢復主題預設配色",
    L"復原標註\tCtrl+Z",
    L"清除全部畫筆",
    L"清除全部文字背景",
    L"清除全部標註",
    L"另存標註為 .mdnote...\tCtrl+Shift+M",
    L"匯入標註 .mdnote...\tCtrl+Shift+I",
    L"螢光筆",
    L"畫筆",
    L"麥克筆",
    L"橡皮擦",
    L"標註: ",
    L"已單獨儲存標註至 .mdnote 檔案（原 Markdown 檔案未被修改）。",
    L"無法儲存 .mdnote 標註檔案:\n",
    L"已成功匯入 .mdnote 標註檔案。",
    L"無法讀取 .mdnote 檔案:\n",
    L"無效的 .mdnote 檔案格式。",
    L"拒絕匯入：該 .mdnote 檔案屬於不同的 Markdown 文件！\n\n標註原屬文件：",
    L"\n\n不同 Markdown 檔案禁止跨文件匯入標註，請先開啟對應的原 .md 檔案。",

    L"畫筆自動對齊（吸附文字行/直線）",
    L"修改選取文字顏色\tCtrl+Shift+C",
    L"為選取文字加上底線",
    L"為選取文字加上波浪線",
    L"為選取文字加上刪除線",
    L"選取文字樣式",
    L"文字標註顏色",
    L"朱紅 (#C92A2A)",
    L"鈷藍 (#1864AB)",
    L"翠綠 (#2B8A3E)",
    L"琥珀橙 (#D9480F)",
    L"紫羅蘭 (#862E9C)",
    L"暗灰 (#6C757D)",

    L"重做標註\tCtrl+Y",
    L"吸管取色（頁面拾色）",
    L"吸管取色",
    L"設為畫筆顏色",
    L"設為文字背景色",
    L"設為文字標註顏色",
    L"設為自訂閱讀背景",
    L"複製色碼",
    L"在文件中尋找選取文字",
    L"開啟連結",
    L"複製此程式碼區塊",
    L"快速切換標註工具",
    L"畫筆顏色與粗細",
    L".mdnote 標註檔案",
    L"自訂取色並套用...",

    L"選擇閱讀背景圖片...",
    L"清除背景圖片",
    L"背景圖裁剪模式",
    L"裁切鋪滿（置中裁剪）",
    L"完整適應（保持比例）",
    L"拉伸填滿",
    L"平鋪紋理",
    L"原始置中（裁剪超界）",
    L"背景圖自動處理與透明度",
    L"自動柔化護眼處理（推薦）",
    L"透明度：20%（極淡護眼）",
    L"透明度：35%（推薦閱讀）",
    L"透明度：55%（清晰可見）",
    L"透明度：80%（濃厚背景）",
    L"透明度：100%（原圖無遮罩）",
    L"無法載入背景圖片（支援 PNG/JPG/BMP/GIF）：\n",

    L"唯讀範例",
    L"內建範例文件受唯讀保護，不允許修改。\n\n如需編輯內容，請按 Ctrl+N 新增文件，或按 Ctrl+O 開啟其他 Markdown 檔案。",
    L"內建範例文件受唯讀保護，不允許儲存或另存新檔。\n\n如需編寫並儲存文件，請按 Ctrl+N 新增文件或開啟您自己的 Markdown 檔案。",

    L"目前文件有尚未儲存的閱讀標註，是否在繼續前匯出為 .mdnote 檔案？",
    L"匯出標註為 Markdown 複習筆記...",
    L"已成功將閱讀標註匯出為 Markdown 複習筆記。",
    L"匯出複習筆記失敗。",
    L"列印 / 匯出 PDF(&P)...\tCtrl+P",
    L"列印失敗，請檢查印表機或 PDF 列印設定。",

    L"原始碼",
    L"圖形",
    L"放大",
    L"複製圖",
    L"SVG",
    L"PNG",
    L"切換圖表 / 原始碼檢視",
    L"在獨立圖表檢視器中開啟（縮放與平移）...",
    L"複製圖表 Mermaid 原始碼",
    L"複製圖表為圖片",
    L"匯出圖表為 SVG 向量圖...",
    L"匯出圖表為 PNG 圖片...",
    L"圖表檢視器（滾輪縮放 / 拖曳平移 / 雙擊適應視窗）",
    L"圖表解析失敗",
    L"暫未支援的圖表類型（已保留並顯示原始碼）",
    L"已將圖表圖片複製到剪貼簿。",
    L"圖表匯出成功。",
    L"圖表匯出失敗。",

    L"在圖片檢視器中開啟（縮放 / 旋轉）...",
    L"複製圖片",
    L"圖片另存新檔...",
    L"圖片檢視器（滾輪縮放 / 拖曳平移 / R 旋轉 / 雙擊適應）"
};

/* English (en-US) */
static const WCHAR* const STR_EN_US[STR_COUNT] = {
    L"Shinkou MDReader",
    L"Shinkou MDReader v2.5.2 - Built-in Showcase",
    L"Built-in Showcase (Drop a .md file or press Ctrl+O)",
    L"Untitled.md",

    L"&File",
    L"&Edit",
    L"&View",
    L"&Annotate",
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
    L"Smooth Sc&rolling",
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
    L"Shinkou MDReader  v2.5.2\r\n"
    L"Fast Native Markdown Reader & Editor for Windows XP - Windows 11\r\n"
    L"====================================================\r\n\r\n"
    L"[Application Info]\r\n"
    L"  Product : Shinkou MDReader\r\n"
    L"  Version : v2.5.2 (Build 2.5.2.0)\r\n"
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
    L"  Ctrl+E / F5               : Export HTML5 / Reload\r\n"
    L"  Ctrl+H / Ctrl+Shift+Z     : Highlight Selection / Undo Annotation\r\n"
    L"  Ctrl+Shift+M / Shift+I    : Save / Import .mdnote Annotation File",

    L"&Pointer / Text Select\tEsc",
    L"Text &Highlighter (Drag to Set Background)",
    L"Freehand &Pen (Solid)",
    L"Translucent &Marker Brush",
    L"&Eraser (Erase Strokes / Highlights)",
    L"Set Background for Selection\tCtrl+H",
    L"Clear Background in Selection",
    L"Remove Text Background Here",
    L"Text Background Color",
    L"Warm Yellow (#FFF3A3)",
    L"Mint Green (#C6F6D5)",
    L"Sky Blue (#BEE3F8)",
    L"Sakura Pink (#FED7E2)",
    L"Lavender (#E9D8FD)",
    L"Custom Color...",
    L"Brush Color",
    L"Crimson Red (#E03131)",
    L"Bright Orange (#F76707)",
    L"Amber Yellow (#FAB005)",
    L"Emerald Green (#2F9E44)",
    L"Cobalt Blue (#1971C2)",
    L"Violet (#9C36B5)",
    L"Brush Thickness",
    L"Thin (2px)",
    L"Medium (4px)",
    L"Thick (7px)",
    L"Wide Marker (16px)",
    L"Custom Reading Background",
    L"Custom Reading Background Color...",
    L"Custom Reading Text Color...",
    L"Preset: Eye-Care Green",
    L"Preset: Warm Parchment",
    L"Preset: Soft Gray",
    L"Preset: Deep Navy",
    L"Reset to Theme Default",
    L"Undo Annotation\tCtrl+Z",
    L"Clear All Brush Strokes",
    L"Clear All Text Backgrounds",
    L"Clear All Annotations",
    L"Save Annotations as .mdnote...\tCtrl+Shift+M",
    L"Import Annotations (.mdnote)...\tCtrl+Shift+I",
    L"Highlighter",
    L"Pen",
    L"Marker",
    L"Eraser",
    L"Notes: ",
    L"Annotations saved to standalone .mdnote file (original .md untouched).",
    L"Failed to save .mdnote file:\n",
    L"Imported .mdnote annotations successfully.",
    L"Failed to read .mdnote file:\n",
    L"Invalid .mdnote file format.",
    L"Import Rejected: This .mdnote file belongs to a different Markdown document!\n\nExpected document: ",
    L"\n\nImporting annotations across different Markdown files is blocked. Please open the matching .md file first.",

    L"Auto-Align Brush (Snap to Text Line / Straight)",
    L"Change Selected Text Color\tCtrl+Shift+C",
    L"Underline Selected Text",
    L"Wavy Underline Selected Text",
    L"Strikethrough Selected Text",
    L"Selected Text Styles",
    L"Text Annotation Color",
    L"Crimson Red (#C92A2A)",
    L"Cobalt Blue (#1864AB)",
    L"Emerald Green (#2B8A3E)",
    L"Amber Orange (#D9480F)",
    L"Violet (#862E9C)",
    L"Slate Gray (#6C757D)",

    L"Redo Annotation\tCtrl+Y",
    L"Eyedropper Color Picker (Pick from Page)",
    L"Eyedropper",
    L"Set as Brush Color",
    L"Set as Text Background Color",
    L"Set as Text Font Color",
    L"Set as Custom Reading Background",
    L"Copy Hex Color",
    L"Find Selected Text in Document",
    L"Open Link",
    L"Copy This Code Block",
    L"Quick Annotation Tool",
    L"Brush Color && Thickness",
    L".mdnote Annotation File",
    L"Pick Custom Color && Apply...",

    L"Choose Background Image...",
    L"Clear Background Image",
    L"Image Crop / Fit Mode",
    L"Cover (Center Crop to Fill)",
    L"Contain (Fit Whole Image)",
    L"Stretch to Fill",
    L"Tile Pattern / Texture",
    L"Center (1:1 Crop Overflow)",
    L"Auto-Process && Opacity",
    L"Auto Soften && Readability Veil",
    L"Opacity: 20% (Ultra Soft)",
    L"Opacity: 35% (Recommended)",
    L"Opacity: 55% (Clear)",
    L"Opacity: 80% (Vivid)",
    L"Opacity: 100% (Original)",
    L"Failed to load background image (PNG/JPG/BMP/GIF):\n",

    L"Read-Only Demo",
    L"The built-in showcase document is read-only and cannot be modified.\n\nPress Ctrl+N to create a new document or Ctrl+O to open a Markdown file.",
    L"The built-in showcase document is read-only and cannot be saved.\n\nPress Ctrl+N to create a new document or open your own Markdown file to save.",

    L"You have unsaved reading annotations. Save them as a .mdnote file before continuing?",
    L"Export Annotations as Markdown Review Notes...",
    L"Review notes exported to Markdown successfully.",
    L"Failed to export review notes.",
    L"&Print / Export PDF...\tCtrl+P",
    L"Printing failed. Please check your printer or PDF printer settings.",

    L"Source",
    L"Graph",
    L"Zoom",
    L"Copy Img",
    L"SVG",
    L"PNG",
    L"Toggle Diagram / Source View",
    L"Open in Diagram Viewer (Zoom && Pan)...",
    L"Copy Diagram Mermaid Source",
    L"Copy Diagram Image",
    L"Export Diagram as SVG...",
    L"Export Diagram as PNG...",
    L"Diagram Viewer (Wheel Zoom / Drag Pan / Double-Click Fit)",
    L"Diagram parse error",
    L"Unsupported diagram syntax (showing raw source)",
    L"Diagram image copied to clipboard.",
    L"Diagram exported successfully.",
    L"Failed to export diagram.",

    L"Open in Image Viewer (Zoom / Rotate)...",
    L"Copy Image",
    L"Save Image As...",
    L"Image Viewer (Wheel Zoom / Drag Pan / R Rotate / Double-Click Fit)"
};

/* 日本語 (ja-JP) */
static const WCHAR* const STR_JA_JP[STR_COUNT] = {
    L"Shinkou MDReader",
    L"Shinkou MDReader v2.5.2 - 内蔵デモ",
    L"内蔵デモ（.md ファイルをドロップまたは Ctrl+O で開く）",
    L"無題.md",

    L"ファイル(&F)",
    L"編集(&E)",
    L"表示(&V)",
    L"注釈(&A)",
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
    L"スムーズスクロール(&M)",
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
    L"Shinkou MDReader  v2.5.2\r\n"
    L"Windows XP ～ Windows 11 対応 高速ネイティブ Markdown リーダー＆エディタ\r\n"
    L"====================================================\r\n\r\n"
    L"【ソフトウェア情報】\r\n"
    L"  製品名：Shinkou MDReader\r\n"
    L"  バージョン：v2.5.2 (Build 2.5.2.0)\r\n"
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
    L"  Ctrl+= / Ctrl+- / Ctrl+0  ：ズーム  |  Ctrl+E ：HTML5 出力\r\n"
    L"  Ctrl+H / Ctrl+Shift+M/I   ：選択背景色 / .mdnote 保存・読込",

    L"ポインタ選択モード\tEsc",
    L"テキスト背景マーカー（ドラッグで色付け）",
    L"フリーハンドペン（不透明）",
    L"半透明蛍光ブラシ",
    L"消しゴム（線・背景を削除）",
    L"選択テキストに背景色を設定\tCtrl+H",
    L"選択範囲のテキスト背景を解除",
    L"この箇所のテキスト背景を解除",
    L"テキスト背景色",
    L"ウォームイエロー (#FFF3A3)",
    L"ミントグリーン (#C6F6D5)",
    L"スカイブルー (#BEE3F8)",
    L"サクラピンク (#FED7E2)",
    L"ラベンダー (#E9D8FD)",
    L"カスタムカラー...",
    L"ペン色",
    L"レッド (#E03131)",
    L"オレンジ (#F76707)",
    L"イエロー (#FAB005)",
    L"グリーン (#2F9E44)",
    L"ブルー (#1971C2)",
    L"パープル (#9C36B5)",
    L"ペンの太さ",
    L"細い (2px)",
    L"標準 (4px)",
    L"太い (7px)",
    L"極太マーカー (16px)",
    L"カスタム読書背景",
    L"読書背景色をカスタマイズ...",
    L"本文テキスト色をカスタマイズ...",
    L"プリセット：目に優しい緑",
    L"プリセット：温かみのある羊皮紙",
    L"プリセット：ソフトグレー",
    L"プリセット：ディープネイビー",
    L"テーマの既定配色に戻す",
    L"注釈を元に戻す\tCtrl+Z",
    L"すべてのペン描画を消去",
    L"すべてのテキスト背景を消去",
    L"すべての注釈を消去",
    L"注釈を .mdnote として保存...\tCtrl+Shift+M",
    L"注釈 .mdnote をインポート...\tCtrl+Shift+I",
    L"背景ペン",
    L"ペン",
    L"マーカー",
    L"消しゴム",
    L"注釈: ",
    L"注釈を .mdnote ファイルに個別保存しました（元の .md は変更されません）。",
    L".mdnote ファイルの保存に失敗しました:\n",
    L".mdnote 注釈ファイルをインポートしました。",
    L".mdnote ファイルを読み込めませんでした:\n",
    L".mdnote ファイルの形式が無効です。",
    L"インポート拒否：この .mdnote ファイルは別の Markdown 文書用です！\n\n対象の原文書：",
    L"\n\n異なる Markdown ファイルへの注釈インポートは拒否されます。対応する元の .md ファイルを開いてください。",

    L"ペン自動整列（テキスト行・直線スナップ）",
    L"選択テキストの文字色を変更\tCtrl+Shift+C",
    L"選択テキストに下線を引く",
    L"選択テキストに波線を引く",
    L"選択テキストに取り消し線を引く",
    L"選択テキストの装飾",
    L"文字注釈カラー",
    L"レッド (#C92A2A)",
    L"ブルー (#1864AB)",
    L"グリーン (#2B8A3E)",
    L"オレンジ (#D9480F)",
    L"パープル (#862E9C)",
    L"グレー (#6C757D)",

    L"注釈をやり直す\tCtrl+Y",
    L"スポイト色取得（ページから採取）",
    L"スポイト",
    L"ペン色に設定",
    L"テキスト背景色に設定",
    L"文字注釈色に設定",
    L"カスタム読書背景に設定",
    L"カラーコードをコピー",
    L"選択テキストを文書内検索",
    L"リンクを開く",
    L"このコードブロックをコピー",
    L"注釈ツール切替",
    L"ペンの色と太さ",
    L".mdnote 注釈ファイル",
    L"カスタム色を選んで適用...",

    L"読書背景画像を選択...",
    L"背景画像を解除",
    L"背景画像のトリミング方式",
    L"カバー（中央トリミングで埋める）",
    L"フィット（全体を表示）",
    L"引き伸ばし（画面に合わせる）",
    L"タイル（テクスチャ敷き詰め）",
    L"原寸中央（はみ出しをトリミング）",
    L"自動補正と不透明度",
    L"自動ぼかし・目に優しい補正（推奨）",
    L"不透明度：20%（淡い）",
    L"不透明度：35%（推奨）",
    L"不透明度：55%（くっきり）",
    L"不透明度：80%（濃い）",
    L"不透明度：100%（元画像）",
    L"背景画像を読み込めませんでした（PNG/JPG/BMP/GIF対応）：\n",

    L"読み取り専用サンプル",
    L"内蔵サンプル文書は読み取り専用保護されており、変更できません。\n\n編集するには Ctrl+N で新規作成するか、Ctrl+O で他の Markdown ファイルを開いてください。",
    L"内蔵サンプル文書は読み取り専用保護されており、保存および名前を付けて保存はできません。\n\n保存するには Ctrl+N で新規作成するか、ご自身の Markdown ファイルを開いてください。",

    L"未保存の読書注釈があります。続行する前に .mdnote ファイルとして保存しますか？",
    L"注釈を Markdown 復習ノートとして出力...",
    L"読書注釈を Markdown 復習ノートとして書き出しました。",
    L"復習ノートの書き出しに失敗しました。",
    L"印刷 / PDF 出力(&P)...\tCtrl+P",
    L"印刷を開始できませんでした。プリンタ設定を確認してください。",

    L"ソース",
    L"図表",
    L"拡大",
    L"画像コピー",
    L"SVG",
    L"PNG",
    L"図表 / ソース表示を切替",
    L"図表ビューアで開く（ズーム・パン）...",
    L"図表 Mermaid ソースをコピー",
    L"図表画像をコピー",
    L"図表を SVG として出力...",
    L"図表を PNG として出力...",
    L"図表ビューア（ホイール拡大縮小 / ドラッグ移動 / ダブルクリック適合）",
    L"図表の解析に失敗しました",
    L"未対応の図表タイプです（ソースコードを表示しています）",
    L"図表画像をクリップボードにコピーしました。",
    L"図表を出力しました。",
    L"図表の出力に失敗しました。",

    L"画像ビューアで開く（拡大 / 回転）...",
    L"画像をコピー",
    L"画像を別名で保存...",
    L"画像ビューア（ホイール拡大縮小 / ドラッグ移動 / R 回転 / ダブルクリック適合）"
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
