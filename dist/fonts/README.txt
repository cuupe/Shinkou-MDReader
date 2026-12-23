Shinkou MDReader Custom Fonts Directory
=======================================
Shinkou MDReader v2.0.0 already embeds the SIL OFL "XPMath" TrueType fonts
(Regular 756 glyphs & Italic 287 glyphs, derived from STIXGeneral) directly
inside ShinkouMDReader.exe via AddFontMemResourceEx — so mathematical formulas
and symbols render cleanly without tofu boxes even on early Windows XP SP0/SP2/SP3
with zero installation!

You may optionally place any additional .ttf or .otf fonts into this directory;
Shinkou MDReader loads them privately (AddFontResourceExW FR_PRIVATE) on startup
or when you select "View -> Reload Custom Fonts (fonts\)...".
