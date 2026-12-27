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
dll.test_annotations_and_mdnote.argtypes = [
    ctypes.c_wchar_p, ctypes.c_wchar_p,
    ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int),
    ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int)
]
dll.test_annotations_and_mdnote.restype = ctypes.c_int
dll.test_bg_image_render.argtypes = [
    ctypes.c_wchar_p, ctypes.c_wchar_p, ctypes.c_wchar_p,
    ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int
]
dll.test_bg_image_render.restype = ctypes.c_int
dll.test_config_roundtrip.argtypes = [ctypes.c_wchar_p]
dll.test_config_roundtrip.restype = ctypes.c_int
dll.test_diagrams_and_svg.argtypes = [
    ctypes.c_wchar_p, ctypes.c_wchar_p, ctypes.c_wchar_p, ctypes.c_wchar_p,
    ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int),
    ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int),
    ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int)
]
dll.test_diagrams_and_svg.restype = ctypes.c_int
dll.test_reliability_and_features.argtypes = [
    ctypes.c_wchar_p, ctypes.c_wchar_p, ctypes.POINTER(ctypes.c_int)
]
dll.test_reliability_and_features.restype = ctypes.c_int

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
assert r5['matches'] >= 2600 and r5['has_xpmath'] == 1

# 6. Ephemeral Reading Annotations + .mdnote Save/Import Round-Trip + Strict Mismatch Rejection!
note_path = os.path.join(TESTS, 'demo_test.mdnote')
anno_bmp = os.path.join(TESTS, 'v3_annotations_custom_bg.bmp')
anno_png = os.path.join(TESTS, 'v3_annotations_custom_bg.png')
same_rc, diff_rc, hl_cnt, st_cnt = ctypes.c_int(), ctypes.c_int(), ctypes.c_int(), ctypes.c_int()
rc6 = dll.test_annotations_and_mdnote(
    note_path, anno_bmp,
    ctypes.byref(same_rc), ctypes.byref(diff_rc),
    ctypes.byref(hl_cnt), ctypes.byref(st_cnt)
)
assert rc6 == 0, f'test_annotations_and_mdnote failed: {rc6}'
assert same_rc.value == 0, f'Expected same-doc import OK (0), got {same_rc.value}'
assert diff_rc.value == -3, f'Expected different-doc import REJECTED (-3), got {diff_rc.value}'
assert hl_cnt.value == 6 and st_cnt.value == 3, f'Expected 6 text styles + 3 aligned strokes, got {hl_cnt.value}, {st_cnt.value}'
note_txt = open(note_path, 'r', encoding='utf-8').read()
assert 'ts=' in note_txt and 'hl=' in note_txt and 'custom_bg=#C7EDCC' in note_txt
Image.open(anno_bmp).save(anno_png)
os.remove(anno_bmp)
print(f'6. Annotations + Auto-Align + Font Color + .mdnote OK: same_rc={same_rc.value}, diff_rc={diff_rc.value} (REJECTED!), styles={hl_cnt.value}, aligned_strokes={st_cnt.value}')

# 7. Reading Background Image + Auto-Soften Processing + Crop Modes (Cover & Contain) + .mdnote round-trip!
from PIL import ImageDraw
wp_path = os.path.join(TESTS, 'test_bg_wallpaper.png')
wp = Image.new('RGB', (1200, 750), (30, 80, 140))
dr = ImageDraw.Draw(wp)
for y in range(750):
    r = int(28 + (225 - 28) * y / 750)
    g = int(75 + (170 - 75) * y / 750)
    b = int(145 + (115 - 145) * y / 750)
    dr.line([(0, y), (1200, y)], fill=(r, g, b))
dr.ellipse([860, 90, 1040, 270], fill=(255, 220, 130))
dr.polygon([(0, 750), (240, 420), (520, 620), (780, 360), (1200, 660), (1200, 750)], fill=(45, 70, 95))
dr.polygon([(0, 750), (160, 560), (430, 680), (720, 520), (1050, 700), (1200, 750)], fill=(25, 42, 60))
wp.save(wp_path)

bg_note = os.path.join(TESTS, 'bg_test.mdnote')
bg_bmp1 = os.path.join(TESTS, 'v4_bg_cover_auto.bmp')
bg_png1 = os.path.join(TESTS, 'v4_bg_cover_auto.png')
rc7a = dll.test_bg_image_render(wp_path, bg_note, bg_bmp1, 0, 0, 35, 1)  # Light + Cover + 35% + Auto Soften
assert rc7a == 0, f'test_bg_image_render Light Cover failed: {rc7a}'
Image.open(bg_bmp1).save(bg_png1)
os.remove(bg_bmp1)

bg_bmp2 = os.path.join(TESTS, 'v4_bg_dark_contain.bmp')
bg_png2 = os.path.join(TESTS, 'v4_bg_dark_contain.png')
rc7b = dll.test_bg_image_render(wp_path, bg_note, bg_bmp2, 1, 1, 45, 1)  # Dark + Contain + 45% + Auto Soften
assert rc7b == 0, f'test_bg_image_render Dark Contain failed: {rc7b}'
Image.open(bg_bmp2).save(bg_png2)
os.remove(bg_bmp2)
print('7. Background Image + Auto-Soften + Cover/Contain Crop + .mdnote + Undo OK!')

# 8. Persistent UTF-8 Configuration Save & Load Round-Trip (window, theme, bg image, Unicode paths, palette, last_file)
cfg_ini = os.path.join(TESTS, 'test_config.ini')
rc8 = dll.test_config_roundtrip(cfg_ini)
assert rc8 == 0, f'test_config_roundtrip failed: {rc8}'
os.remove(cfg_ini)
print('8. Persistent UTF-8 Configuration Round-Trip OK!')

# 9. Native Pure-C Mermaid Engine (all 10 P0+P1 types) + Error Card + Unsupported Fallback + SVG 1.1 + HTML Export + Cache Perf
p0_bmp = os.path.join(TESTS, 'v5_diagrams_p0_light.bmp')
p1_bmp = os.path.join(TESTS, 'v5_diagrams_p1_dark.bmp')
svg_rt_bmp = os.path.join(TESTS, 'v5_svg_roundtrip.bmp')
svg_cu_bmp = os.path.join(TESTS, 'v5_svg_custom.bmp')
ok_cnt, err_ok, unsup_ok, svg_ok, html_ok, cached_us = (
    ctypes.c_int(), ctypes.c_int(), ctypes.c_int(),
    ctypes.c_int(), ctypes.c_int(), ctypes.c_int()
)
rc9 = dll.test_diagrams_and_svg(
    p0_bmp, p1_bmp, svg_rt_bmp, svg_cu_bmp,
    ctypes.byref(ok_cnt), ctypes.byref(err_ok), ctypes.byref(unsup_ok),
    ctypes.byref(svg_ok), ctypes.byref(html_ok), ctypes.byref(cached_us)
)
assert rc9 == 0, f'test_diagrams_and_svg failed: {rc9}'
for b in (p0_bmp, p1_bmp, svg_rt_bmp, svg_cu_bmp):
    if os.path.exists(b):
        Image.open(b).save(b.replace('.bmp', '.png'))
        os.remove(b)
print(
    f'9. Mermaid (10/10) + SVG 1.1 + HTML Export + Cache Perf: '
    f'compiled={ok_cnt.value}/10, err_card={err_ok.value}, unsup={unsup_ok.value}, '
    f'svg_roundtrip={svg_ok.value}, html_export={html_ok.value}, '
    f'scroll_cached={cached_us.value / 1000.0:.2f} ms/frame'
)
assert ok_cnt.value == 10, f'Expected 10 compiled Mermaid charts, got {ok_cnt.value}'
assert err_ok.value == 1, 'Expected Mermaid syntax error card detection'
assert unsup_ok.value == 1, 'Expected unsupported Mermaid type fallback'
assert svg_ok.value == 1, 'Expected valid SVG export & native SVG 1.1 rasterization round-trip'
assert html_ok.value == 1, 'Expected upgraded HTML export with language-* class and inline <svg>'

# 10. File Reliability (Atomic, BOM/UTF-16/CRLF) + Anno Dirty/Anchors/Notes + [TOC] + <img w/h> + Expanded Syntax + Enhanced Math
math_bmp = os.path.join(TESTS, 'v5_math_enhanced.bmp')
pass_mask = ctypes.c_int()
rc10 = dll.test_reliability_and_features(TESTS, math_bmp, ctypes.byref(pass_mask))
assert rc10 == 0, f'test_reliability_and_features failed: {rc10}'
if os.path.exists(math_bmp):
    Image.open(math_bmp).save(math_bmp.replace('.bmp', '.png'))
    os.remove(math_bmp)
print(f'10. Reliability, Anchors, Notes, [TOC], <img w/h>, Syntax & Math: mask=0x{pass_mask.value:02X} (expect 0xFF)')
assert pass_mask.value == 0xFF, f'Some V5 feature checks failed! mask=0x{pass_mask.value:02X}'

print('ALL V2/V3/V4/V5 TESTS PASSED!')
