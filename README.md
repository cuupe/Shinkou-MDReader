<div align="center">

# Shinkou MDReader

**零外部运行时依赖、兼容 Windows XP (5.01) 至 Windows 11 的极致轻量原生 Markdown 阅读与编辑器**

*A Blazing-Fast, Pure-C, Zero-CRT Native Win32 Markdown Reader & Editor — with Built-in Mermaid Engine, 2D LaTeX Math, SVG 1.1, Non-Destructive Annotations, and Windows XP ~ 11 Compatibility.*

[![Release](https://img.shields.io/github/v/release/cuupe/Shinkou-MDReader?style=flat-square&color=0969da)](https://github.com/cuupe/Shinkou-MDReader/releases/latest)
[![License: MIT](https://img.shields.io/badge/License-MIT-2da44e?style=flat-square)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20XP%20~%2011-0078d4?style=flat-square)](https://github.com/cuupe/Shinkou-MDReader/releases/latest)
[![Arch](https://img.shields.io/badge/Arch-x86%20IA--32%20%7C%20x64-6e7781?style=flat-square)](build.bat)
[![Runtime](https://img.shields.io/badge/Runtime-Pure%20C%20%2F%20Zero--CRT-d97706?style=flat-square)](src/xp_crt.c)
[![Size](https://img.shields.io/badge/EXE%20Size-~638%20KB-8250df?style=flat-square)](https://github.com/cuupe/Shinkou-MDReader/releases/latest)

[核心特性](#-核心特性) · [界面与功能截图](#-界面与功能截图) · [快速下载](#-快速下载与使用) · [性能基准](#-实测性能基准) · [从源码编译](#-从源码编译) · [项目架构](#-项目架构) · [快捷键](#-快捷键速查) · [开源协议](#-开源协议与自由使用)

<br/>

<img src="docs/screenshots/hero-light.png" alt="Shinkou MDReader 主界面预览（浅色主题 + 可折叠目录大纲）" width="100%" />

</div>

---

## ✨ 为什么选择 Shinkou MDReader？

大多数现代 Markdown 工具依赖 Electron、WebView2 或数百 MB 的运行环境，在低配电脑、老旧系统或面对数 MB 级技术文档时往往启动缓慢、内存占用高昂。**Shinkou MDReader** 从底层用纯 C 与原生 Win32 API 打造，致力于提供兼具**极速响应、专业排版、无损批注与跨代兼容**的开源桌面阅读与写作体验：

- **🪶 单文件 ~638 KB · 纯 C + Zero-CRT（`/NODEFAULTLIB`）**：不依赖 `UCRT`、`VCRuntime`、`MSVCRT`、`.NET`、`IE/MSHTML` 或 `WebView2`，仅静态导入 Windows 2000/XP 原生基础系统库，拷贝即用、完全离线便携。
- **🏛️ 跨越二十余年系统兼容**：32 位版本（`IA-32`，不要求 SSE2，PE Subsystem `5.01`）原生运行于 **Windows XP SP0/SP2/SP3 至 Windows 11**；同步提供 64 位原生版本（Subsystem `5.02`）。
- **📊 原生纯 C Mermaid（10 类图表）+ SVG 1.1 引擎**：无需 Node.js、浏览器内核或外部 CLI，内置 Sugiyama 分层布局与统一矢量绘制指令集，支持放大查看器与直接导出 SVG/PNG。
- **📐 自研 2D LaTeX 数学引擎 + 内嵌 `XPMath` 字体**：内嵌源自 STIX Fonts（SIL OFL 1.1）的精简数学符号字体子集并私有加载至进程内存，彻底消除早期 Windows XP 数学符号显示“豆腐块”方框问题。
- **🖍️ 不污染原文的专业批注系统（`.mdnote`）**：荧光笔、自定义文字色、波浪/实线下划线、自动对齐画笔、吸管取色与阅读背景图全部独立存储，内置 SHA-256 严格文件绑定、文本锚点重定位与一键导出复习笔记。
- **⚡ 毫秒级超大文档体验**：1 MB 文档首次可读仅 **~30 ms**，5 MB 文档仅 **~140 ms**；正文滚动 **700+ FPS**，多图表滚动 **1,300 FPS**。

---

## 🖼️ 界面与功能截图

### 1. 原生纯 C Mermaid 图表引擎 — P0 核心图表（浅色主题）
> 支持 **流程图**（Sugiyama 分层 / 子图 / 自环 / 样式）、**时序图**（自动编号 / 激活条 / `alt`/`loop`/`Note`）、**UML 类图**（泛型 / 构造型 / 6 类关系）、**状态图 v2** 与 **ER 数据库图**（`PK`/`FK`/`UK` 与 Crow's Foot 鸟爪符号）。

<img src="docs/screenshots/mermaid-p0-light.png" alt="原生纯 C Mermaid P0 核心图表渲染效果（浅色主题）" width="100%" />

### 2. 原生纯 C Mermaid 图表引擎 — P1 扩展图表与错误卡片（深色主题）
> 支持 **饼图**、**甘特图**、**时间线**、**思维导图**、**XY 柱状/折线图**；语法错误时精确标出行号列号并高亮源码行，未支持图表优雅回退显示原文。

<img src="docs/screenshots/mermaid-p1-dark.png" alt="原生纯 C Mermaid P1 扩展图表与错误提示（深色主题）" width="100%" />

### 3. 原生 2D LaTeX 数学引擎与极简收纳侧边栏（深色主题）
> 内嵌 `XPMath` TrueType 字体，原生支持分数、多重根号、大型运算符上下限、分段函数 `cases`、矩阵 `pmatrix/bmatrix/vmatrix`、`\boxed`、`\overbrace`/`\underbrace`、`\cancel`、`\textcolor` 与 `\tag` 公式编号。

<img src="docs/screenshots/math-dark.png" alt="原生 2D LaTeX 数学公式渲染（深色主题 + 收纳侧栏）" width="100%" />

### 4. `ExtTextOutW lpDx` 合批语法高亮与 GFM 表格（深色主题）
> 支持 35+ 编程语言语法高亮、行号显示与一键复制；同色 Token 按色合批绘制，单行 GDI 调用数缩减约 6×，500 行代码滚动稳定 228 FPS。

<img src="docs/screenshots/code-table-dark.png" alt="深色主题语法高亮代码块与 GFM 表格" width="100%" />

### 5. 无损阅读批注、画笔自动对齐、吸管取色与护眼背景
> 文本高亮背景、文字改色、波浪/实线下划线、阅读删除线、自动对齐画笔与半透明马克笔、页内吸管取色（`#RRGGBB`）与自定义阅读背景色/背景图，绝不改动原 `.md` 文件。

<img src="docs/screenshots/annotations-eyecare.png" alt="阅读批注、吸管取色与自定义护眼背景" width="100%" />

---

## 🚀 核心特性

### Markdown 与文档解析
- 基于开源 [MD4C](https://github.com/mity/md4c)（MIT，CommonMark 0.31.2 + GFM），完整支持表格、任务列表、多层嵌套引用、GitHub 提示块（`NOTE` / `TIP` / `IMPORTANT` / `WARNING` / `CAUTION`）、脚注与双向跳转、`[TOC]` 自动目录展开、YAML Front Matter、2,125 个 HTML5 实体及 `<img width height>` 尺寸控制。
- 自动识别与保真保存多编码文件：**UTF-8 / UTF-8 BOM / UTF-16 LE / UTF-16 BE / 系统 ANSI (GBK 等)**，完整保留原始换行符（CRLF / LF）。
- 35+ 编程语言代码高亮、行号栏、一键复制按钮与文档文件变更自动热重载。

### 原生纯 C Mermaid 与 SVG 1.1 引擎
- **10 类内置 Mermaid 图表**：`flowchart`/`graph`/`flow`、`sequenceDiagram`/`sequence`、`classDiagram`、`stateDiagram-v2`、`erDiagram`、`pie`、`gantt`、`timeline`、`mindmap`、`xychart-beta`。
- **统一绘制指令列表架构（`src/diagram/`）**：一套排版结果共享输出到抗锯齿 GDI+（动态加载）、纯 GDI（打印 / XP 回退）、SVG 1.1 与 PNG/BMP。
- **独立图表/图片查看器（`src/viewer.c`）**：每个图表内置浮动工具栏（`放大 / SVG / 源码 / 复制`）与右键菜单；双击或点击放大进入独立查看窗口，支持光标中心滚轮缩放（25%–600%）、拖拽平移、图片 90° 旋转、复制图片与导出 SVG/PNG。
- **原生纯 C SVG 1.1 渲染器（`src/svg_render.c`）**：直接支持 Markdown 中引用的本地 `.svg` 矢量图（支持 `viewBox`、`<g transform>`、基本几何图元、`<path d="MLHVCSQTAZ">`、`<text>` 与行内样式）。

### 专业批注与文件可靠性
- **原子写入防损坏**：所有 `.md`、`.ini`、`.mdnote` 均通过临时文件 + `FlushFileBuffers` + `MoveFileExW` 原子替换；保存 `.md` 时严格校验编辑器缓冲区同步状态。
- **绝不污染原 `.md`**：阅读过程中的一切标注与阅读背景均保存在独立 `.mdnote` 伴随文件；内置纯 C SHA-256 文档指纹校验防止跨文档误导入；原文修改后支持基于上下文文本锚点自动重定位批注。
- **复习笔记导出 & 64 步撤销**：支持 `标注 -> 导出批注为复习笔记 (.md)...` 一键汇总全文高亮重点；关闭/切换文档时独立检查未保存批注；支持 64 步完整深快照 `Ctrl+Z` / `Ctrl+Y`。
- **自定义阅读背景图**：拖入 `PNG / JPG / BMP / GIF` 即刻设为阅读背景，内置双遍柔化护眼处理 + 5 档透明度 + 5 种裁剪模式（裁切铺满、完整适应、拉伸、平铺、居中）。

### 编辑器、导出/打印、主题与多语言
- **三模式自由切换**：纯阅读（`F2`）、分栏编辑与实时预览（`Ctrl+M`，按文档大小 100–260 ms 自适应防抖）、全屏源码编辑；内置完整功能演示文档为唯一受只读保护文档，其他新建或打开文档均可自由编辑保存。
- **多格式导出与原生矢量打印**：HTML5 导出保留 `<code class="language-...">` 并内嵌矢量 `<svg>` 图表（附可折叠源码）；原生 Win32 矢量分页打印（`Ctrl+P`）智能避让孤立标题与跨页截断，配合“Microsoft Print to PDF”可直接输出高清矢量 PDF。
- **全窗口主题统一与多语言包**：浅色 / 深色 / 护眼三套全窗口一致主题（含自绘单行菜单栏、圆角滚动条与深色标题栏）；内置简体中文、繁體中文、English、日本語，并支持外部 UTF-8 `.lang` 语言包热加载与模板导出（仓库附带韩语示例 [dist/lang/ko-KR.lang](dist/lang/ko-KR.lang)）。
- **便携持久化配置**：优先读写程序同目录 `ShinkouMDReader.ini`，只读安装目录下自动回退至 `%APPDATA%\ShinkouMDReader\config.ini`。

---

## ⚡ 实测性能基准

所有指标均由内置自动化基准测试套件（`tests/test_harness.c` 中的 `test_perf_audit_suite`）在同机稳态条件下实测验证：

| 测试场景 | v2.5.0 实测 | 关键优化手段 |
| :--- | ---: | :--- |
| **1 MB 文档首次可读**（解析 + 完整排版，13k 块） | **30.37 ms** | `O(1)` 哈希锚点去重 + 用户态 ClearType 字符宽表（零 GDI 换行测宽） |
| **5 MB 文档首次可读**（解析 + 完整排版，65k 块 / 13k 标题） | **140.04 ms** | 单遍零 API ASCII 宽字符转换 + 字长展开 `memcpy/memset` + 预留容量 |
| **1 MB 正文滚动** | **1.39 ms/帧（719 FPS）** | 保留离屏帧缓冲 + 局部脏矩形裁剪 + 视口虚拟化 |
| **500 行 C 语法高亮滚动** | **4.39 ms/帧（228 FPS）** | `ExtTextOutW(..., lpDx)` 同色合批绘制（GDI 调用缩减 ~6×）+ 首字母拒绝 |
| **1 MB 全文查找**（5,000 处匹配） | **0.47 ms** | 预小写查询 + 首尾字符快筛 + 单调行游标 `O(1)` 均摊定位 |
| **活跃目录定位**（10,000 次查询） | **0.52 ms** | `O(log H)` 二分查找 |
| **侧边栏目录重绘** | **0.48 ms/帧** | 零堆分配流式绘制 + `ExtTextOutW` 快速路径 |
| **120 个复杂 2D 公式排版 / 滚动** | **12.54 ms / 3.74 ms（267 FPS）** | 256 槽 4 路组相联 AST 缓存 + 内联小缓冲 + Murmur3 雪崩哈希 |
| **10 类 Mermaid 图表滚动** | **0.77 ms/帧（1,300 FPS）** | 32 槽场景 LRU + 16 槽位图缓存 + 2-Pass GDI+/GDI 分层光栅化 |

### 产物体积与 PE 静态导入核验

| 构建版本 | 产物路径 | 文件大小 | PE Subsystem / 架构 | 静态导入 DLL（零 CRT） |
| :--- | :--- | ---: | :--- | :--- |
| **32 位全平台版** | `dist/ShinkouMDReader.exe` | **~638 KB** | `5.01` / `IA-32`（无 SSE2） | `KERNEL32` `USER32` `GDI32` `COMDLG32` `SHELL32` |
| **64 位原生版** | `dist/ShinkouMDReader_x64.exe` | **~763 KB** | `5.02` / `x86-64` | `KERNEL32` `USER32` `GDI32` `COMDLG32` `SHELL32` |

---

## 📦 快速下载与使用

前往 [**GitHub Releases**](https://github.com/cuupe/Shinkou-MDReader/releases/latest) 直接下载预编译便携版，**无需安装、双击即用**：

| 发行包 | 适用系统 | 推荐场景 |
| :--- | :--- | :--- |
| `ShinkouMDReader.exe` / `ShinkouMDReader-vX.Y.Z-win32-xp.zip` | **Windows XP (5.01) ~ Windows 11（32/64 位通吃）** | 推荐全平台单文件便携使用，老机器 / XP / PE 环境首选 |
| `ShinkouMDReader_x64.exe` / `ShinkouMDReader-vX.Y.Z-win64.zip` | **Windows XP x64 (5.02) ~ Windows 11 x64** | 现代 64 位系统与超大文档日常阅读编辑 |

### 便携扩展目录（可选）
- **自定义字体**：将 `.ttf` / `.otf` 字体放入程序同级 `fonts\` 目录即可通过 `AddFontResourceExW(..., FR_PRIVATE, NULL)` 私有加载，无需安装到系统字体库。
- **自定义语言包**：通过菜单 `语言 -> 导出语言包模板 (.lang)...` 导出 UTF-8 `key=value` 模板，翻译后随时热加载（参考 [dist/lang/ko-KR.lang](dist/lang/ko-KR.lang)）。

---

## 🛠️ 从源码编译

### 编译依赖
- **Git**（需拉取 `third_party/md4c` 子模块）
- **Visual Studio 2022 / 2026**（或 Build Tools，勾选“使用 C++ 的桌面开发”及 x86/x64 MSVC 工具链）

### 克隆与一键构建

```bat
git clone --recursive https://github.com/cuupe/Shinkou-MDReader.git
cd Shinkou-MDReader

:: 编译 32 位 Windows XP 5.01 IA-32 零 CRT 版 -> dist\ShinkouMDReader.exe
build.bat

:: 编译 64 位 Windows XP x64 5.02 零 CRT 版 -> dist\ShinkouMDReader_x64.exe
build_x64.bat
```

> 若此前未带 `--recursive` 克隆仓库，请先执行 `git submodule update --init --recursive` 拉取 `third_party/md4c`。

### 运行自动化回归测试（可选）

需要 Python 3 与 `Pillow`（`pip install pillow`），在编译完 `build\x64\test_harness.dll` 后运行：

```bat
python tests\run_tests.py
```

---

## 🗂️ 项目架构

```text
Shinkou-MDReader/
├── build.bat / build_x64.bat     # 32 位 XP 5.01 / 64 位 5.02 一键构建脚本（自动 vswhere 探测）
├── LICENSE                       # MIT 开源协议（允许任何人自由使用、修改与分发）
├── src/
│   ├── main.c                    # Win32 主窗口、菜单/快捷键、编辑器同步与交互状态机
│   ├── xp_crt.{h,c}              # Zero-CRT 基础设施（堆管理、SIMD-free 字长拷贝、UTF 转换、原子写、SHA-256）
│   ├── md_doc.{h,c}              # MD4C 文档模型构建、O(1) 锚点去重、YAML Front Matter、HTML5 导出
│   ├── layout.{h,c}              # 自动换行排版引擎、表格列宽、O(log H) TOC 与全文查找
│   ├── render.{h,c}              # 离屏双缓冲视口虚拟化渲染、lpDx 语法高亮合批、侧边栏与背景图
│   ├── theme.{h,c}               # Light/Dark/Sepia 主题、O(1) 哈希字体缓存、ClearType 精确宽表与 XPMath 加载
│   ├── syntax.{h,c}              # 35+ 语言词法高亮引擎
│   ├── math_render.{h,c}         # 原生 2D TeX 盒模型公式引擎 + 256 槽 4 路组相联 AST 缓存
│   ├── diagram/                  # 原生纯 C Mermaid 图表引擎（10 类图表 + 统一绘制指令集）
│   │   ├── diagram.{h,c}         # 图表入口、统一指令列表、场景 LRU 缓存、SVG 导出与错误卡片
│   │   ├── diagram_render.c      # 2-Pass GDI+/GDI 光栅化与 16 槽位图缓存
│   │   ├── algorithms/layered.*  # Sugiyama 分层有向图布局与边路由避让
│   │   └── types/                # flowchart / sequence / class / state / er / pie / gantt / timeline / mindmap / xy_chart
│   ├── svg_render.{h,c}          # 原生纯 C SVG 1.1 解析与矢量渲染器
│   ├── viewer.{h,c}              # 独立图表/图片查看器（滚轮缩放、平移、旋转、导出）
│   ├── print.{h,c}               # 原生 Win32 矢量分页打印 / PDF 导出引擎
│   ├── anno.{h,c}                # 无损批注模型、.mdnote 持久化、锚点重定位、64 步快照与复习笔记导出
│   ├── config.{h,c}              # UTF-8 便携 .ini 与 %APPDATA% 自动回退配置管理
│   ├── i18n.{h,c}                # 多语言引擎与外部 .lang 读写
│   ├── demo_md.h                 # 内置只读功能演示文档
│   ├── resource.rc / _x64.rc     # 图标、XP 清单、版本信息与内嵌 XPMath 字体资源
│   └── fonts/                    # 内嵌精简 XPMath-Regular / XPMath-Italic TrueType 子集
├── dist/lang/                    # 外部语言包示例（含 ko-KR.lang）
├── docs/screenshots/             # README 演示截图
├── tests/                        # C 测试桩、自动化回归脚本与基准套件
└── third_party/                  # MD4C Git Submodule、STIX 字体子集构建脚本与第三方许可说明
```

---

## ⌨️ 快捷键速查

| 快捷键 | 功能 | 快捷键 | 功能 |
| :--- | :--- | :--- | :--- |
| `Ctrl+N` / `Ctrl+O` | 新建 / 打开 Markdown 文件 | `F2` / `Ctrl+M` | 切换纯阅读 / 分栏实时编辑 |
| `Ctrl+S` / `Ctrl+Shift+S` | 保存 / 另存为 | `Ctrl+P` / `Ctrl+E` | 打印与导出 PDF / 导出 HTML5 |
| `Ctrl+F` / `F3` / `Shift+F3` | 查找 / 下一个 / 上一个 | `Ctrl+B` / `Ctrl+T` | 收纳展开目录侧边栏 / 切换主题 |
| `Ctrl+W` / `Ctrl+U` | 宽屏阅读 / 原始源码视图 | `Ctrl+=` / `Ctrl+-` / `Ctrl+0` | 放大 / 缩小 / 重置缩放 100% |
| `Ctrl+H` / `Ctrl+Shift+C` | 选中文本高亮背景 / 修改文字色 | `Ctrl+Z` / `Ctrl+Y` | 撤销 / 重做（批注支持 64 步快照） |
| `Alt+Left` / `Alt+Right` | 历史导航后退 / 前进 | `F5` / `Home` / `End` | 重新加载 / 回到顶部 / 跳至底部 |

---

## 📄 开源协议与自由使用

本项目核心代码采用极其宽松的 **[MIT License](LICENSE)** 开源发布：

> **任何人均可自由地免费使用、复制、学习、修改、二次开发、打包分发，或将本项目的全部或部分源码（例如纯 C Mermaid 图表引擎、2D LaTeX 数学引擎、SVG 1.1 渲染器或 Zero-CRT 基础库）直接集成到您自己的个人或商业项目中**，只需保留原始版权声明与 [LICENSE](LICENSE) 许可文本即可。

### 第三方开源组件与字体声明

完整说明与子集重建方式请参阅 [third_party/README.md](third_party/README.md)：

| 组件 | 协议 | 说明 |
| :--- | :--- | :--- |
| **[MD4C](https://github.com/mity/md4c)**（Martin Mitáš） | **MIT License** | 通过 Git Submodule 引用（`third_party/md4c`），用于 CommonMark 0.31.2 + GFM 解析及 2,125 个 HTML5 命名实体表 |
| **[STIX Fonts](https://github.com/stipub/stixfonts)**（STI Pub Companies） | **SIL OFL 1.1** | 仓库仅附带按 OFL 保留字名规范重命名后的精简构建子集 `src/fonts/XPMath-{Regular,Italic}.ttf` 及重建脚本 [build_xpmath.py](third_party/fonts/build_xpmath.py)，详见 [LICENSE_STIX](third_party/fonts/LICENSE_STIX) |

---

## 🤝 参与贡献

欢迎任何形式的开源贡献——无论是提交 Bug 报告、功能建议、代码 Pull Request、新增 `.lang` 语言包翻译，还是直接 Fork 定制属于自己的版本！

如提交代码 PR，请尽量遵循本项目的三项核心工程约定：
1. **保持纯 C 与 Zero-CRT（`/NODEFAULTLIB`）**：不引入 C 运行库 DLL 依赖，栈帧大对象尽量走堆分配以兼容 x64 无 `__chkstk` 链接。
2. **保持 Windows XP 5.01 (IA-32) 静态导入兼容**：新系统 API（如 GDI+、DWMAPI、SHCORE）一律通过 `LoadLibraryW` + `GetProcAddress` 动态探测并保留纯 GDI 回退路径。
3. **验证双架构编译**：提交前请确保 `build.bat` 与 `build_x64.bat` 均可零警告通过。

---

<div align="center">

如果这个项目对你有帮助，欢迎点亮一颗 ⭐ **Star** 或分享给同样喜欢轻量原生软件的朋友！

</div>
