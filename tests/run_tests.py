import ctypes
import os
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DLL_PATH = os.path.join(ROOT, 'build', 'x64', 'test_harness.dll')
TESTS = os.path.join(ROOT, 'tests')

dll = ctypes.CDLL(DLL_PATH)
dll.test_render_v2.argtypes = [
    ctypes.c_wchar_p, ctypes.c_wchar_p,
    ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
    ctypes.c_int, ctypes.c_wchar_p,
    ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
    ctypes.c_wchar_p, ctypes.c_int, ctypes.c_int,
    ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int),
    ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int),
    ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int)
]
dll.test_render_v2.restype = ctypes.c_int
dll.test_export_lang_template.argtypes = [ctypes.c_int, ctypes.c_wchar_p]
dll.test_export_lang_template.restype = ctypes.c_int

def run_v2(src, out_png, w=1280, h=860, theme=0, scroll_y=0, lang=0, custom_lang=None,
           sidebar_open=1, fold_idx=-1, edit_mode=0, is_dirty=0, query=None, sel_a=0, sel_b=0):
    bmp = out_png.replace('.png', '.bmp') if out_png else ''
    vals = [ctypes.c_int() for _ in range(8)]
    rc = dll.test_render_v2(
        src, bmp, w, h, theme, scroll_y, lang, custom_lang,
        sidebar_open, fold_idx, edit_mode, is_dirty, query, sel_a, sel_b,
        *[ctypes.byref(v) for v in vals]
    )
    assert rc == 0, f'test_render_v2 failed: rc={rc}'
    if out_png:
        im = Image.open(bmp)
        im.save(out_png)
        os.remove(bmp)
    return dict(
        parse_ms=round(vals[0].value / 1000.0, 2),
        layout_ms=round(vals[1].value / 1000.0, 2),
        paint_ms=round(vals[2].value / 1000.0, 2),
        blocks=vals[3].value,
        toc=vals[4].value,
        matches=vals[5].value,
        total_h=vals[6].value,
        has_xpmath=vals[7].value,
    )

# 1. zh-CN Light + Toolbar + Expanded Sidebar with TOC heading #2 ("排版与语法展示") folded!
r1 = run_v2('demo', os.path.join(TESTS, 'v2_zh_folded_toc.png'), theme=0, lang=0, sidebar_open=1, fold_idx=2, is_dirty=1)
print('1. zh-CN + Folded TOC + Toolbar:', r1)
assert r1['has_xpmath'] == 1, 'Embedded XPMath font MUST be loaded!'

# 2. Dark + Collapsed Sidebar Rail (28px with >> button) + Japanese UI + 2D Math Showcase with XPMath!
math_path = os.path.join(TESTS, 'math_showcase.md')
r2 = run_v2(math_path, os.path.join(TESTS, 'v2_dark_rail_ja_math.png'), theme=1, lang=3, sidebar_open=0, edit_mode=1)
print('2. Dark + Collapsed Rail + ja-JP + Embedded XPMath:', r2)
assert r2['has_xpmath'] == 1

# 3. External Korean Language Pack (dist\lang\ko-KR.lang) + Sepia Theme!
ko_path = os.path.join(ROOT, 'dist', 'lang', 'ko-KR.lang')
r3 = run_v2('demo', os.path.join(TESTS, 'v2_sepia_ko_pack.png'), theme=2, scroll_y=520, custom_lang=ko_path, sidebar_open=1)
print('3. Sepia + External ko-KR.lang:', r3)

# 4. Export language template (.lang) for en-US and verify round-trip load!
tpl_path = os.path.join(TESTS, 'exported_en.lang')
assert dll.test_export_lang_template(2, tpl_path) == 0
tpl_txt = open(tpl_path, 'r', encoding='utf-8').read()
assert 'menu_file=&File' in tpl_txt and 'sidebar_outline=OUTLINE' in tpl_txt
r4 = run_v2('demo', '', custom_lang=tpl_path)
print('4. Language Template Export & Round-trip Load OK, keys bytes:', len(tpl_txt))

# 5. Re-verify 1MB Stress Benchmark (41,600 lines)
big_path = os.path.join(TESTS, 'stress_1mb.md')
if not os.path.exists(big_path):
    chunk = (
        "## Section Heading Benchmark\n\n"
        "This is a **performance benchmark** paragraph with *italic*, `code()`, "
        "and a link to [MD4C](https://github.com/mity/md4c) plus inline math $E = mc^2$.\n\n"
        "- Item alpha with `const int x = 42;`\n"
        "- Item beta with ~~strike~~ and ==highlight==\n\n"
        "```c\nint sum(int a, int b) { return a + b; }\n```\n\n"
    )
    with open(big_path, 'w', encoding='utf-8') as f:
        f.write(chunk * 2600)
r5 = run_v2(big_path, '', scroll_y=500000, query='benchmark')
print('5. 1MB Stress Benchmark:', r5)
assert r5['matches'] == 2600 and r5['has_xpmath'] == 1
print('ALL V2 TESTS PASSED!')
