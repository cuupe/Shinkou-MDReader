# Shinkou MDReader v2.5.0

一款 **零外部运行时依赖、兼容 Windows XP (SP0/SP2/SP3) 至 Windows 11** 的极速原生 Markdown 阅读与编辑工具。

## 核心特性

- **极致兼容性（Windows XP 5.01 ~ Windows 11）**
  - **纯 C + Zero-CRT（`/NODEFAULTLIB`）**：不依赖 `UCRT`、`VCRuntime`、`MSVCRT`、`.NET`、`IE/MSHTML` 或 `WebView2`。
  - **32 位全平台通用版 `dist/ShinkouMDReader.exe`**（~638 KB）：`IA-32`（无 SSE2 要求）、PE Subsystem `5.01`，仅静态导入 `KERNEL32 / USER32 / GDI32 / COMDLG32 / SHELL32` 的 Windows 2000/XP 基础 API。
  - **64 位原生版 `dist/ShinkouMDReader_x64.exe`**（~763 KB）：PE Subsystem `5.02`（XP x64 ~ Win11 x64）。

- **原生纯 C Mermaid 图表引擎（10 类 P0 + P1 图表）与 SVG 1.1 解析器**
  - **统一绘制指令列表架构（`src/diagram/`）**：解析、布局与后端解耦，共享同一套矢量指令输出到抗锯齿 GDI+（动态加载）、纯 GDI（打印/XP 回退）、SVG 1.1 与 PNG/BMP。
  - **完整支持 10 类 Mermaid 图表**：
    - **P0 核心图表**：流程图（`flowchart`/`graph`/`flow`，含 Sugiyama 分层布局、TD/TB/BT/LR/RL、子图 `subgraph`、多种节点形状、自环/回边避让、`style`/`classDef`、中文自动换行）、时序图（`sequenceDiagram`/`sequence`，含 `actor`/`participant` 别名、激活条、`alt`/`else`/`loop`/`opt`/`par`、`Note`、`autonumber`）、UML 类图（`classDiagram`，含继承/实现/组合/聚合/关联/依赖、泛型、构造型、多重性）、状态图（`stateDiagram-v2`）、ER 数据库图（`erDiagram`，含 `PK`/`FK`/`UK` 与 Crow's Foot 鸟爪符号）。
    - **P1 扩展图表**：饼图（`pie`）、甘特图（`gantt`）、时间线（`timeline`）、思维导图（`mindmap`）、XY 柱状/折线图（`xychart-beta`）。
  - **图表交互与错误处理**：每个图表内置浮动工具栏（`[放大] [SVG] [源码] [复制]`）与右键菜单；双击或点击放大进入**独立图表/图片查看器**（光标中心滚轮缩放 25%–600%、拖拽平移、图片 90° 旋转、复制图片、导出 SVG/PNG）；语法错误时显示精确行列错误卡片并高亮错误源码行，未支持图表优雅回退显示源码；32 槽场景 LRU + 16 槽离屏位图缓存 + 2-Pass GDI+/GDI 分层光栅化，多图滚动 ~0.77 ms/帧（1,300 FPS）。
  - **原生纯 C SVG 1.1 渲染器（`src/svg_render.c`）**：直接支持文档内嵌 `.svg` 矢量图（支持 `viewBox`、`<g transform>`、基本几何图元、`<path d="MLHVCSQTAZ">`、`<text>` 与行内 CSS）。

- **极致解析、排版与渲染性能**
  - **超大文档秒开**：哈希表 $O(1)$ 标题锚点去重 + 单遍 ASCII 零 API 宽字符转换 + 字体级 ClearType 精确字符宽度表（零 GDI 换行测宽），**1 MB 文档解析+完整排版仅 ~30 ms**（提速 10.2x），**5 MB 文档仅 ~140 ms**（提速 7.2x）。
  - **高帧率滚动与绘制**：保留文档离屏缓冲 + 局部脏矩形裁剪（开关菜单/窗口遮挡恢复/吸管取色 < 0.1 ms 零重绘）；`ExtTextOutW(..., lpDx)` 按语法高亮颜色合批绘制代码块（单行 GDI 调用数缩减 ~6x）；1 MB 文档滚动 ~1.39 ms/帧（700+ FPS），开启 1080p 背景图滚动稳定 ~2.1 ms/帧（470+ FPS）。
  - **全链路缓存与数据结构优化**：256 槽 4 路组相联二维 LaTeX 公式 AST 缓存（内联小缓冲优化 + Murmur3 哈希雪崩）、O(1) 哈希字体缓存、32 槽图表场景 + 16 槽离屏位图缓存、$O(\log H)$ 二分活跃目录定位、零分配侧边栏流式绘制，以及纯阅读模式延迟同步与按文档体积自适应编辑防抖（100–260 ms）。

- **内置数学字体与防 XP 方框机制**
  - 直接将开源 **SIL OFL STIXGeneral** 精简子集化为 **XPMath-Regular（756 字形）+ XPMath-Italic（287 字形）** TrueType 字体并内嵌于 EXE 资源段，启动时通过 Windows 2000/XP 原生 API `AddFontMemResourceEx` 私有加载到进程内存，无需系统安装或管理员权限。
  - **正文与公式双重 `GetGlyphIndicesW` 缺字回退**：在早期 Windows XP 上，不仅二维 LaTeX 公式（`∑`、`∫`、`∞`、`ℝ`、`∀`、`∃`、`∈`、`≤`、`⇒`、`∇`、`∂`、`⟨⟩`、`‖` 等）绝不出现豆腐块方框，正文段落中的希腊字母与特殊数学/箭头符号也会自动回退到内置 `XPMath` 字体。
  - 支持在程序同级 `fonts\` 目录放入自定义 `.ttf` / `.otf` 字体（通过 `AddFontResourceExW(..., FR_PRIVATE, NULL)` 私有加载），并可在 `视图` 菜单一键切换内置 `XPMath` 与系统字体。

- **完整 Markdown 解析、增强 2D 公式与多格式导出/打印**
  - 基于开源 [MD4C](https://github.com/mity/md4c)（MIT，CommonMark 0.31.2 + GFM），完整支持表格、任务列表、嵌套引用、GitHub 提示块（`NOTE/TIP/IMPORTANT/WARNING/CAUTION`）、脚注、`[TOC]` 自动目录展开、2,125 个 HTML5 实体、YAML Frontmatter、35+ 编程语言代码高亮 + 行号 + 一键复制、本地 PNG/JPG/GIF/BMP/SVG 图片及 `<img width height>` 尺寸控制。
  - 原生纯 GDI **二维 TeX 盒模型公式渲染器**：支持分数 `\frac` / `\binom`、根号 `\sqrt[n]{x}`、嵌套上下标、大型运算符上下限 `\sum` / `\int` / `\lim`、自适应定界符 `\left(...\right)`、矩阵/对齐/分段函数（`pmatrix`/`bmatrix`/`vmatrix`/`cases`/`aligned`/`split`）、`\boxed`、`\cancel`、`\overbrace`/`\underbrace`（自动居中堆叠注释）、`\overset`/`\underset`、`\textcolor`、`\phantom` 与 `\tag` 公式编号。
  - **升级版 HTML 导出与原生打印 / PDF 导出（`Ctrl+P`）**：HTML 导出保留 `<code class="language-...">` 并将 Mermaid 图表直接内嵌为矢量 `<svg>`（附可折叠 Mermaid 源码）；新增 Win32 原生矢量分页打印引擎（`src/print.c`），智能避免截断文字行、公式、图表或孤立标题，配合系统“Microsoft Print to PDF”可直接输出高清矢量 PDF。

- **单行左对齐全主题化界面 + 侧边栏收纳与目录树折叠**
  - 无额外冗余工具栏行、无重复菜单项：全部功能整洁归类在原生 Win32 左侧菜单栏（`文件 / 编辑 / 视图 / 标注 / 导航 / 语言 / 帮助`）。
  - **全窗口一致主题切换**：菜单栏、全部下拉/右键菜单、文档与侧边栏自绘圆角滚动滑块、查找栏、图表/图片查看器及关于窗口按钮均实时跟随浅色 / 深色 / 护眼与自定义阅读背景。
  - 侧边目录大纲支持 **面板一键收纳**（侧栏标题栏 `«` 或 `Ctrl+B`），收纳后自动保留 28px 极简侧边栏轨道与 `»` 一键展开按钮；支持按标题层级独立折叠/展开与拖拽调宽。

- **高可靠文件保存与专业批注系统（不污染原 `.md`）**
  - **文件保存可靠性**：所有文件/配置/批注写入均采用原子写入（临时文件 + `FlushFileBuffers` + `MoveFileExW`），保存 `.md` 时严格校验编辑器缓冲区同步并完整保留原编码（UTF-8 / UTF-8 BOM / UTF-16 LE/BE / ANSI）及换行符（CRLF / LF）。
  - **绝不修改原 Markdown 文件 & 防丢失保护**：阅读过程中的画笔、荧光笔、文字变色与阅读背景设置均为即时内存态，退出或切换文件时独立检查未保存批注并提示保存；支持 `标注 -> 导出批注为复习笔记 (.md)...` 一键汇总高亮重点。
  - **严格文件绑定与文本锚点重定位**：`.mdnote` 内置基于纯 C SHA-256 的文档指纹校验防止跨文档误导入；编辑当前文档时自动基于上下文文本锚点重新定位已有批注，避免行文增删导致高亮错位。
  - **画笔自动对齐、文本变色/背景、吸管取色、回退重做与阅读背景图**：
    - 支持实色自由画笔、半透明马克笔（零接缝重叠合成）、橡皮擦、64 步完整深快照**回退/重做（`Ctrl+Z` / `Ctrl+Y`）**；默认开启**画笔自动对齐**（自动将横向划线吸附至文字行中心或基线下划线、将纵向划线矫正为笔直边栏线，按住 `Shift` 可实时拉出直线尺）。
    - 支持**页面吸管取色**（光标悬浮实时显示色块与 `#RRGGBB`，点击即可分配给画笔/文本背景/文字颜色/阅读背景或复制色值），所有颜色菜单内置圆角真实色块预览，右键菜单按是否选中文本智能切换高频操作。
    - 支持选中文本后一键**修改文字颜色（`Ctrl+Shift+C`）**、**设置文本背景（`Ctrl+H`）**、添加**波浪下划线 / 实线下划线 / 阅读删除线**与页内查找选中词，并支持多项叠加。
    - 支持**自定义阅读背景色 / 正文文字色**及**自定义阅读背景图片**（支持拖拽 PNG/JPG/BMP/GIF 直接设为背景），内置**自动柔化护眼处理**（双遍柔化 + 极亮/极暗压制 + 主题遮罩，5 档透明度）与 **5 种裁剪模式**（裁切铺满、完整适应、拉伸填满、平铺纹理、原始居中），全部随 `.mdnote` 独立保存。

- **内置 Markdown 编辑器与只读示例保护**
  - 通过 `编辑` 菜单或快捷键（`F2` / `Ctrl+M`）一键切换 **阅读 / 分栏编辑 / 全屏编辑** 三种模式。
  - 分栏模式下左侧编辑按文档大小自动 100–260ms 自适应防抖同步右侧实时渲染预览，支持拖拽分栏比例、主题配色同步、Tab 缩进、中文输入法、`Ctrl+N` 新建、`Ctrl+S` 保存、`Ctrl+Shift+S` 另存为及关闭/切换文件前未保存提醒。
  - **内置完整功能示例文档为唯一只读受保护文档**（禁止修改与保存/另存为），其他新建或打开的 `.md` 文档均自由编辑与保存。

- **持久化用户配置（便携 `.ini` + `%APPDATA%` 自动回退）**
  - 自动保存并恢复窗口大小/位置/最大化、主题、缩放比例、侧边栏开关与宽度、分栏比例、语言与外部 `.lang` 路径、数学字体、自定义阅读背景色与背景图片（含裁剪/柔化/透明度）、标注工具默认配色与 16 自定义色板，以及上次阅读的文件与滚动进度。
  - 优先读写程序同目录 UTF-8 `ShinkouMDReader.ini`，只读安装目录下自动回退至 `%APPDATA%\ShinkouMDReader\config.ini`。

- **完整多语言包系统（i18n）**
  - 自动匹配系统界面语言（`GetUserDefaultUILanguage`），内置 **简体中文 (`zh-CN`)、繁體中文 (`zh-TW`)、English (`en-US`)、日本語 (`ja-JP`)** 4 套完整语言包，支持实时热切换无需重启。
  - 支持外部 UTF-8 `key=value` 语言包加载与模板导出（已附带韩语示例 [dist/lang/ko-KR.lang](dist/lang/ko-KR.lang)）。

## 编译方法

本仓库不直接内嵌完整第三方源码，通过 Git Submodule 引用 [MD4C](https://github.com/mity/md4c)，克隆时请附带 `--recursive`：

```bat
git clone --recursive https://github.com/cuupe/Shinkou-MDReader.git
cd Shinkou-MDReader

build.bat      :: 编译 32 位 Windows XP 5.01 IA-32 版 -> dist\ShinkouMDReader.exe
build_x64.bat  :: 编译 64 位 Windows XP x64 5.02 版 -> dist\ShinkouMDReader_x64.exe
```

若此前已普通 `git clone`，先执行 `git submodule update --init --recursive` 拉取 `third_party/md4c` 即可。

## 开源协议与第三方库引用

详细说明与重建方式见 [third_party/README.md](third_party/README.md)：

- **MD4C**（Martin Mitáš，[https://github.com/mity/md4c](https://github.com/mity/md4c)）— **MIT License**：通过 Git Submodule 引用（`third_party/md4c`），用于 CommonMark 0.31.2 + GFM 解析及 HTML5 命名实体表。
- **STIX Fonts**（STI Pub Companies，[https://github.com/stipub/stixfonts](https://github.com/stipub/stixfonts) / [https://www.stixfonts.org/](https://www.stixfonts.org/)）— **SIL Open Font License 1.1 (OFL-1.1)**：仓库不包含完整上游字库，仅随构建资源附带精简子集 `src/fonts/XPMath-{Regular,Italic}.ttf` 及子集构建脚本 [third_party/fonts/build_xpmath.py](third_party/fonts/build_xpmath.py)。
