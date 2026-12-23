# Third-Party Libraries & External Assets

Shinkou MDReader does **not** vendor full upstream third-party libraries directly in this repository. External dependencies are referenced by upstream link / Git submodule below:

## 1. MD4C — Markdown Parser (MIT License)

- **Repository**: https://github.com/mity/md4c
- **Author**: Martin Mitáš
- **License**: MIT License
- **Integration**: Linked as a Git submodule at `third_party/md4c` (`.gitmodules`).
- **Files used at build time**: `third_party/md4c/src/md4c.{h,c}` and `third_party/md4c/src/entity.{h,c}`.

Clone with submodules or initialize after cloning:

```bat
git clone --recursive https://github.com/cuupe/Shinkou-MDReader.git
:: or inside an existing clone:
git submodule update --init --recursive
```

## 2. STIX Fonts — Math & Symbol Font Source (SIL OFL 1.1)

- **Upstream**: https://github.com/stipub/stixfonts (and https://www.stixfonts.org/)
- **Copyright**: STI Pub Companies
- **License**: SIL Open Font License 1.1 (`third_party/fonts/LICENSE_STIX`)
- **Integration**: Full upstream STIX font binaries (`STIXGeneral.ttf`, `STIXGeneralItalic.ttf`) are **not** stored in this repository.
  - Only the minimal build-time resource subset (`src/fonts/XPMath-Regular.ttf` 756 glyphs / 84 KB and `src/fonts/XPMath-Italic.ttf` 287 glyphs / 37 KB, renamed to `XPMath` in compliance with OFL Reserved Font Name rules) is included so Windows XP builds work out of the box.
  - To regenerate the subset fonts from upstream `STIXGeneral.ttf` & `STIXGeneralItalic.ttf`, place them in `third_party/fonts/` and run:

```bat
pip install fonttools
python third_party/fonts/build_xpmath.py
```
