"""
Build compact, Windows XP (5.01) compatible embedded TrueType math fonts
(XPMath-Regular.ttf & XPMath-Italic.ttf) from SIL OFL STIX Two Math & Text.
- Subsets to comprehensive Latin + Greek + Math Operators + Arrows + Blackboard
  Bold + Letterlike + Misc Math + Punctuation (~700 codepoints)
- Normalizes hhea/OS2 ascent/descent for crisp GDI metrics on XP through Win11
- Drops unused GSUB/GPOS/MATH bloat to keep embedded binary size tiny (~70 KB)
- Renames font family to 'XPMath' so it never conflicts with system fonts
"""
import os
from fontTools.ttLib import TTFont
from fontTools.subset import Subsetter, Options

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC_REG = os.path.join(ROOT, 'third_party', 'fonts', 'STIXGeneral.ttf')
SRC_ITA = os.path.join(ROOT, 'third_party', 'fonts', 'STIXGeneralItalic.ttf')
OUT_REG = os.path.join(ROOT, 'src', 'fonts', 'XPMath-Regular.ttf')
OUT_ITA = os.path.join(ROOT, 'src', 'fonts', 'XPMath-Italic.ttf')

# Comprehensive Unicode coverage so XP never renders tofu boxes for math/symbols
REG_CODEPOINTS = set()
# Basic Latin + Latin-1 Supplement
REG_CODEPOINTS.update(range(0x0020, 0x0100))
# Greek and Coptic (alpha..omega, Gamma..Omega, variants)
REG_CODEPOINTS.update(range(0x0370, 0x0400))
# General Punctuation (dashes, quotes, bullets, primes, ellipsis, double vert)
REG_CODEPOINTS.update([
    0x2013, 0x2014, 0x2016, 0x2018, 0x2019, 0x201C, 0x201D, 0x2020, 0x2021,
    0x2022, 0x2026, 0x2032, 0x2033, 0x2034, 0x2039, 0x203A,
])
# Superscripts & Subscripts
REG_CODEPOINTS.update(range(0x2070, 0x209F))
# Letterlike Symbols (C, H, N, P, Q, R, Z blackboard bold, hbar, ell, Re, Im, aleph, etc.)
REG_CODEPOINTS.update(range(0x2100, 0x2150))
# Arrows (all standard arrows + double arrows + mapsto)
REG_CODEPOINTS.update(range(0x2190, 0x2200))
# Mathematical Operators (COMPLETE block U+2200..U+22FF: sum, prod, int, forall, exists, in, le, ge, approx, etc.!)
REG_CODEPOINTS.update(range(0x2200, 0x2300))
# Misc Technical (lfloor, rfloor, lceil, rceil, angle brackets)
REG_CODEPOINTS.update([0x2308, 0x2309, 0x230A, 0x230B, 0x2329, 0x232A])
# Geometric Shapes & Dingbats (triangles, bullets, checkmarks, stars)
REG_CODEPOINTS.update([0x25A0, 0x25A1, 0x25B2, 0x25B3, 0x25B6, 0x25B8, 0x25BC, 0x25BE, 0x25C6, 0x25CB, 0x25CF, 0x2605, 0x2606, 0x2713, 0x2714, 0x2717, 0x2718])
# Misc Math Symbols-A & Supplemental Arrows/Operators (langle, rangle, long arrows, bigoplus, bigotimes)
REG_CODEPOINTS.update([0x27E8, 0x27E9, 0x27EA, 0x27EB, 0x27F5, 0x27F6, 0x27F7, 0x27F8, 0x27F9, 0x27FA, 0x27FC, 0x2A00, 0x2A01, 0x2A02, 0x2A7D, 0x2A7E])

# Italic font needs Basic Latin, Latin-1, and Greek letters (variables + lowercase Greek!)
ITA_CODEPOINTS = set()
ITA_CODEPOINTS.update(range(0x0020, 0x0100))
ITA_CODEPOINTS.update(range(0x0370, 0x0400))
ITA_CODEPOINTS.update([0x2013, 0x2014, 0x2026, 0x2032, 0x210F, 0x2113])

def set_font_names(font, family, subfamily, full_name, ps_name, is_italic):
    name_tbl = font['name']
    # Keep only Windows Unicode BMP (platformID=3, platEncID=1, langID=0x409)
    name_tbl.names = []
    entries = {
        1: family,
        2: subfamily,
        3: f'XPMarkdown:{ps_name}:1.0',
        4: full_name,
        5: 'Version 1.000',
        6: ps_name,
    }
    for nid, val in entries.items():
        name_tbl.setName(val, nid, 3, 1, 0x0409)
        name_tbl.setName(val, nid, 1, 0, 0)

    # Normalize metrics cleanly for Windows XP..Win11 GDI
    upm = font['head'].unitsPerEm
    asc = int(upm * 0.88)
    desc = -int(upm * 0.24)
    if 'hhea' in font:
        font['hhea'].ascent = asc
        font['hhea'].descent = desc
        font['hhea'].lineGap = 0
    if 'OS/2' in font:
        os2 = font['OS/2']
        os2.sTypoAscender = asc
        os2.sTypoDescender = desc
        os2.sTypoLineGap = 0
        os2.usWinAscent = asc
        os2.usWinDescent = -desc
        os2.fsSelection = (os2.fsSelection & ~0x0041) | (0x0001 if is_italic else 0x0040)
        os2.usWeightClass = 400
    if 'head' in font:
        if is_italic:
            font['head'].macStyle = 2
        else:
            font['head'].macStyle = 0

def build_subset(src_path, out_path, codepoints, subfamily, full_name, ps_name, is_italic):
    font = TTFont(src_path)
    # Filter to codepoints present in source cmap
    cmap = font.getBestCmap()
    avail = sorted(cp for cp in codepoints if cp in cmap)

    opts = Options()
    opts.layout_features = []
    opts.drop_tables += ['MATH', 'GSUB', 'GPOS', 'GDEF', 'DSIG', 'FFTM', 'STAT']
    opts.hinting = True
    opts.glyph_names = False
    opts.legacy_kern = False
    opts.notdef_outline = True
    opts.name_IDs = []
    subsetter = Subsetter(options=opts)
    subsetter.populate(unicodes=avail)
    subsetter.subset(font)

    set_font_names(font, 'XPMath', subfamily, full_name, ps_name, is_italic)
    font.save(out_path)
    sz = os.path.getsize(out_path)
    print(f'Built {os.path.basename(out_path)}: {len(avail)} glyphs, {sz:,} bytes ({sz/1024:.1f} KB)')
    return avail

reg_avail = build_subset(SRC_REG, OUT_REG, REG_CODEPOINTS, 'Regular', 'XPMath Regular', 'XPMath-Regular', False)
ita_avail = build_subset(SRC_ITA, OUT_ITA, ITA_CODEPOINTS, 'Italic', 'XPMath Italic', 'XPMath-Italic', True)

# Verify critical XP-missing math symbols are present in XPMath-Regular!
critical = [0x2211, 0x222B, 0x221E, 0x211D, 0x2115, 0x2124, 0x2200, 0x2203, 0x2205, 0x2208,
            0x2209, 0x2264, 0x2265, 0x2260, 0x2248, 0x2207, 0x2202, 0x2192, 0x21D2, 0x21D4,
            0x2212, 0x22C5, 0x03B1, 0x03B2, 0x03C0, 0x27E8, 0x27E9, 0x2016]
missing = [hex(c) for c in critical if c not in reg_avail]
print('Missing critical symbols:', missing)
assert not missing, f'Missing critical symbols: {missing}'
print('SUCCESS: XPMath embedded fonts verified!')
