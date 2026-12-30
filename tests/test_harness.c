/* Comprehensive unit test, i18n, embedded XPMath font, collapsible sidebar,
 * toolbar, stress benchmark, and visual renderer DLL harness for XPMarkdown. */
#include "xp_crt.h"
#include "md_doc.h"
#include "theme.h"
#include "layout.h"
#include "math_render.h"
#include "render.h"
#include "i18n.h"
#include "config.h"
#include "demo_md.h"
#include "diagram/diagram.h"
#include "svg_render.h"

#ifdef TEST_BUILD_DLL

static HMODULE g_dll_mod = NULL;

static int save_hbmp_24_dll(HDC hdc, HBITMAP hbmp, int w, int h, const WCHAR* out_path) {
    BITMAPINFO bi;
    int stride = ((w * 3 + 3) & ~3);
    DWORD img_sz = (DWORD)(stride * h);
    unsigned char* buf;
    BITMAPFILEHEADER fh;
    HANDLE hf;
    DWORD wr = 0;

    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth       = w;
    bi.bmiHeader.biHeight      = h;
    bi.bmiHeader.biPlanes      = 1;
    bi.bmiHeader.biBitCount    = 24;
    bi.bmiHeader.biCompression = BI_RGB;

    buf = (unsigned char*)xp_malloc(img_sz);
    if (!buf) return 0;
    GetDIBits(hdc, hbmp, 0, (UINT)h, buf, &bi, DIB_RGB_COLORS);

    memset(&fh, 0, sizeof(fh));
    fh.bfType    = 0x4D42;
    fh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    fh.bfSize    = fh.bfOffBits + img_sz;

    hf = CreateFileW(out_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf != INVALID_HANDLE_VALUE) {
        WriteFile(hf, &fh, sizeof(fh), &wr, NULL);
        WriteFile(hf, &bi.bmiHeader, sizeof(bi.bmiHeader), &wr, NULL);
        WriteFile(hf, buf, img_sz, &wr, NULL);
        CloseHandle(hf);
    }
    xp_free(buf);
    return (hf != INVALID_HANDLE_VALUE);
}

__declspec(dllexport) int __cdecl test_render_v2(
    const WCHAR* src_path, const WCHAR* out_bmp,
    int w, int h, int theme_id, int scroll_y,
    int lang_id, const WCHAR* custom_lang_path,
    int sidebar_open, int fold_idx, int edit_mode, int is_dirty,
    const WCHAR* find_query, int sel_a, int sel_b,
    int* out_parse_us, int* out_layout_us, int* out_paint_us,
    int* out_blocks, int* out_toc, int* out_matches, int* out_total_h,
    int* out_has_xpmath)
{
    int status_h = 26;
    int side_w = sidebar_open ? 230 : 28;
    int body_h = h - status_h;
    int doc_w = w - side_w;
    char* utf8 = NULL;
    size_t ulen = 0;
    XpEncoding enc = XP_ENC_UTF8;
    WCHAR dir[MAX_PATH];
    MdDoc* doc;
    DocLayout lo;
    FontCache* fc;
    HDC scr, mem;
    HBITMAP bmp;
    HGDIOBJ ob;
    RenderViewState vst;
    RenderSidebarState sst;
    FindMatch* matches = NULL;
    int match_count = 0;
    uint8_t* collapsed = NULL;
    const Theme* th = theme_get((ThemeId)theme_id);
    LARGE_INTEGER tp;
    (void)edit_mode; (void)is_dirty;

    i18n_init();
    if (custom_lang_path && custom_lang_path[0]) {
        if (i18n_load_file(custom_lang_path) <= 0) return -3;
    } else {
        i18n_set_lang((LangId)lang_id);
    }

    fonts_init_embedded(g_dll_mod);
    if (out_has_xpmath) *out_has_xpmath = fonts_has_builtin_math();
    xp_img_init();

    fc = (FontCache*)xp_calloc(1, sizeof(FontCache));
    if (!fc) return -2;
    dir[0] = 0;
    if (!src_path || xp_wcsicmp(src_path, L"demo") == 0) {
        ulen = xp_strlen(DEMO_MARKDOWN_UTF8);
        utf8 = xp_strdup_n(DEMO_MARKDOWN_UTF8, ulen);
    } else {
        utf8 = xp_read_file_as_utf8(src_path, &ulen, &enc);
        xp_path_dirname(src_path, dir, MAX_PATH);
    }
    if (!utf8) { xp_free(fc); return -1; }

    doc = md_doc_parse(utf8, ulen, dir);
    layout_init(&lo);
    scr = GetDC(NULL);
    mem = CreateCompatibleDC(scr);
    bmp = CreateCompatibleBitmap(scr, w, h);
    ob  = SelectObject(mem, bmp);

    font_cache_init(fc, mem, 96, 100);
    layout_build(&lo, doc, mem, fc, doc_w, 0);

    if (find_query && find_query[0]) {
        layout_find_all(&lo, find_query, xp_wcslen(find_query), &matches, &match_count);
    }
    if (doc->toc_count > 0) {
        collapsed = (uint8_t*)xp_calloc(doc->toc_count, 1);
        if (collapsed && fold_idx >= 0 && (uint32_t)fold_idx < doc->toc_count) {
            collapsed[fold_idx] = 1;
        }
    }

    xp_perf_start(&tp);

    /* Sidebar (expanded with tree folding OR collapsed rail) */
    {
        RenderSurface sbs;
        HDC sdc;
        render_surface_init(&sbs);
        sdc = render_surface_begin(&sbs, scr, side_w, body_h);
        if (sidebar_open) {
            memset(&sst, 0, sizeof(sst));
            sst.active_toc        = layout_active_toc_index(&lo, doc, scroll_y);
            sst.hover_vis_row     = -1;
            sst.item_height       = font_scale_px(fc, 28);
            sst.toc_collapsed     = collapsed;
            sst.toc_collapsed_cap = doc->toc_count;
            render_sidebar(sdc, side_w, body_h, doc, th, fc, &sst);
        } else {
            render_sidebar_rail(sdc, side_w, body_h, th, fc, 1);
        }
        render_surface_present(&sbs, mem, 0, 0, side_w, body_h);
        render_surface_free(&sbs);
    }

    /* Document viewport */
    {
        RenderSurface ds;
        HDC ddc;
        render_surface_init(&ds);
        ddc = render_surface_begin(&ds, scr, doc_w, body_h);
        memset(&vst, 0, sizeof(vst));
        vst.scroll_y       = scroll_y;
        vst.has_selection  = (sel_b > sel_a) ? 1 : 0;
        vst.sel_start      = (uint32_t)(sel_a > 0 ? sel_a : 0);
        vst.sel_end        = (uint32_t)(sel_b > 0 ? sel_b : 0);
        vst.hover_link_idx = -1;
        vst.hover_copy_blk = -1;
        vst.copied_blk     = -1;
        vst.matches        = matches;
        vst.match_count    = match_count;
        vst.cur_match      = match_count > 0 ? 0 : -1;
        vst.scroll_w       = 13;
        render_document(ddc, doc_w, body_h, doc, &lo, th, fc, &vst);
        render_surface_present(&ds, mem, side_w, 0, doc_w, body_h);
        render_surface_free(&ds);
    }

    /* Status bar */
    {
        RenderSurface ss;
        HDC sdc;
        WCHAR rtxt[192], n1[16], n2[16];
        xp_int_to_wstr((doc->parse_us + 500) / 1000, n1, 16);
        xp_int_to_wstr((lo.layout_us + 500) / 1000, n2, 16);
        xp_wcscpy_s(rtxt, 192, xp_encoding_name(enc));
        xp_wcscat_s(rtxt, 192, L"  |  ");
        xp_wcscat_s(rtxt, 192, n1);
        xp_wcscat_s(rtxt, 192, L"+");
        xp_wcscat_s(rtxt, 192, n2);
        xp_wcscat_s(rtxt, 192, L" ms  |  ");
        xp_wcscat_s(rtxt, 192, fc->use_builtin_math ? L"XPMath" : fc->sys_math_face);
        xp_wcscat_s(rtxt, 192, L"  |  100%");
        render_surface_init(&ss);
        sdc = render_surface_begin(&ss, scr, w, status_h);
        render_statusbar(sdc, w, status_h, th, fc,
                         (!src_path || xp_wcsicmp(src_path, L"demo") == 0) ? i18n_get(STR_SHOWCASE_STATUS) : src_path, rtxt);
        render_surface_present(&ss, mem, 0, body_h, w, status_h);
        render_surface_free(&ss);
    }
    if (out_paint_us) *out_paint_us = xp_perf_elapsed_us(&tp);

    if (out_bmp && out_bmp[0]) {
        save_hbmp_24_dll(mem, bmp, w, h, out_bmp);
    }

    if (out_parse_us)  *out_parse_us  = doc->parse_us;
    if (out_layout_us) *out_layout_us = lo.layout_us;
    if (out_blocks)    *out_blocks    = (int)doc->block_count;
    if (out_toc)       *out_toc       = (int)doc->toc_count;
    if (out_matches)   *out_matches   = match_count;
    if (out_total_h)   *out_total_h   = lo.total_height;

    xp_free(collapsed);
    xp_free(matches);
    SelectObject(mem, ob);
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(NULL, scr);
    font_cache_free(fc);
    xp_free(fc);
    layout_free(&lo);
    md_doc_free(doc);
    xp_free(utf8);
    xp_img_shutdown();
    i18n_free();
    return 0;
}

__declspec(dllexport) int __cdecl test_export_lang_template(int lang_id, const WCHAR* out_path) {
    int ok;
    i18n_init();
    i18n_set_lang((LangId)lang_id);
    ok = i18n_export_template(out_path);
    i18n_free();
    return ok ? 0 : -1;
}

__declspec(dllexport) int __cdecl test_annotations_and_mdnote(
    const WCHAR* note_path, const WCHAR* out_bmp,
    int* out_same_rc, int* out_diff_rc, int* out_hl_cnt, int* out_stroke_cnt)
{
    AnnoDoc* ad1 = (AnnoDoc*)xp_calloc(1, sizeof(AnnoDoc));
    AnnoDoc* ad2 = (AnnoDoc*)xp_calloc(1, sizeof(AnnoDoc));
    AnnoDoc* ad_diff = (AnnoDoc*)xp_calloc(1, sizeof(AnnoDoc));
    WCHAR exp_name[MAX_PATH];
    char exp_hash[65];
    size_t dlen = xp_strlen(DEMO_MARKDOWN_UTF8);
    const char* other_md = "# Completely Different Markdown File\n\nDifferent content.\n";
    AnnoImportResult r_same, r_diff;

    if (!ad1 || !ad2 || !ad_diff) {
        xp_free(ad1); xp_free(ad2); xp_free(ad_diff);
        return -1;
    }

    i18n_init();
    i18n_set_lang(LANG_ZH_CN);
    fonts_init_embedded(g_dll_mod);
    xp_img_init();

    /* 1. Build live annotations on built-in demo:
     *    - Background highlights + Custom font color + Wavy underline + Solid underline + Strike
     *    - Wobbly pen & marker strokes auto-aligned cleanly onto text lines + vertical margin bar! */
    anno_init(ad1);
    anno_bind_document(ad1, DEMO_MARKDOWN_UTF8, dlen, L"demo.md", 1);
    ad1->has_custom_bg = 1;
    ad1->custom_bg = RGB(199, 237, 204); /* Eye-care green */
    anno_add_highlight(ad1, 130, 175, RGB(255, 243, 163));                   /* Warm yellow bg */
    anno_add_text_style(ad1, 140, 168, RGB(201, 42, 42), ANNO_STYLE_FG);     /* Crimson font color! */
    anno_add_text_style(ad1, 140, 168, RGB(201, 42, 42), ANNO_STYLE_WAVY);   /* Red wavy underline! */
    anno_add_highlight(ad1, 210, 260, RGB(190, 227, 248));                   /* Sky blue bg */
    anno_add_text_style(ad1, 212, 235, RGB(24, 100, 171), ANNO_STYLE_UNDERLINE); /* Blue solid underline */
    anno_add_text_style(ad1, 270, 295, RGB(108, 117, 125), ANNO_STYLE_STRIKE);   /* Reading strikethrough */

    /* Wobbly red pen underline -> test auto-align snapping cleanly to baseline! */
    anno_stroke_begin(ad1, RGB(224, 49, 49), 3, 255, 1100, 3260);
    anno_stroke_add_point(ad1, 2200, 3320);
    anno_stroke_add_point(ad1, 3400, 3220);
    anno_stroke_add_point(ad1, 4700, 3290);
    anno_stroke_auto_align(ad1, 1, 3050, 3240, 3320, 0);
    anno_stroke_end(ad1);

    /* Wobbly translucent yellow marker -> test auto-align snapping to text line center! */
    anno_stroke_begin(ad1, RGB(250, 176, 5), 16, 96, 800, 4180);
    anno_stroke_add_point(ad1, 2500, 4250);
    anno_stroke_add_point(ad1, 5200, 4170);
    anno_stroke_auto_align(ad1, 1, 4100, 4280, 4340, 0);
    anno_stroke_end(ad1);

    /* Wobbly vertical margin bar beside features list -> snaps razor-vertical! */
    anno_stroke_begin(ad1, RGB(25, 113, 194), 4, 255, -120, 5600);
    anno_stroke_add_point(ad1, -150, 6200);
    anno_stroke_add_point(ad1, -90,  6800);
    anno_stroke_add_point(ad1, -130, 7400);
    anno_stroke_auto_align(ad1, 0, 0, 0, 0, 0);
    anno_stroke_end(ad1);

    /* Save standalone .mdnote */
    if (!anno_save_file(ad1, note_path)) {
        anno_free(ad1); xp_free(ad1); xp_free(ad2); xp_free(ad_diff);
        xp_img_shutdown();
        i18n_free();
        return -10;
    }

    /* 2. Re-import into SAME document -> MUST succeed! */
    anno_init(ad2);
    anno_bind_document(ad2, DEMO_MARKDOWN_UTF8, dlen, L"demo.md", 1);
    r_same = anno_import_file(ad2, note_path, exp_name, MAX_PATH, exp_hash);

    /* 3. Try importing into DIFFERENT document -> MUST REJECT with ANNO_IMPORT_ERR_MISMATCH! */
    anno_init(ad_diff);
    anno_bind_document(ad_diff, other_md, xp_strlen(other_md), L"other.md", 1);
    r_diff = anno_import_file(ad_diff, note_path, exp_name, MAX_PATH, exp_hash);

    /* 2b. Verify full snapshot Undo & Redo across clear + custom bg change! */
    if (r_same == ANNO_IMPORT_OK) {
        uint32_t orig_hl = ad2->hl_count;
        uint32_t orig_st = ad2->stroke_count;
        COLORREF orig_bg = ad2->custom_bg;
        anno_push_undo(ad2);
        anno_clear_all(ad2);
        ad2->has_custom_bg = 0;
        if (ad2->hl_count != 0 || ad2->stroke_count != 0) r_same = (AnnoImportResult)-20;
        if (!anno_undo(ad2) || ad2->hl_count != orig_hl || ad2->stroke_count != orig_st ||
            !ad2->has_custom_bg || ad2->custom_bg != orig_bg) r_same = (AnnoImportResult)-21;
        if (!anno_redo(ad2) || ad2->hl_count != 0 || ad2->stroke_count != 0 || ad2->has_custom_bg) r_same = (AnnoImportResult)-22;
        if (!anno_undo(ad2) || ad2->hl_count != orig_hl || ad2->stroke_count != orig_st) r_same = (AnnoImportResult)-23;
    }

    if (out_same_rc)    *out_same_rc    = (int)r_same;
    if (out_diff_rc)    *out_diff_rc    = (int)r_diff;
    if (out_hl_cnt)     *out_hl_cnt     = (int)ad2->hl_count;
    if (out_stroke_cnt) *out_stroke_cnt = (int)ad2->stroke_count;

    /* 4. Render imported annotations + custom reading background to verify visual quality! */
    if (r_same == ANNO_IMPORT_OK && out_bmp && out_bmp[0]) {
        int w = 1280, h = 860, side_w = 230, status_h = 24, body_h = h - status_h, doc_w = w - side_w;
        MdDoc* doc = md_doc_parse(DEMO_MARKDOWN_UTF8, dlen, L"");
        DocLayout lo;
        FontCache* fc = (FontCache*)xp_calloc(1, sizeof(FontCache));
        HDC scr = GetDC(NULL);
        HDC mem = CreateCompatibleDC(scr);
        HBITMAP bmp = CreateCompatibleBitmap(scr, w, h);
        HGDIOBJ ob = SelectObject(mem, bmp);
        Theme doc_th;
        RenderViewState vst;
        RenderSidebarState sst;
        RenderSurface sbs, ds, ss;

        font_cache_init(fc, scr, 96, 100);
        layout_init(&lo);
        layout_build(&lo, doc, scr, fc, doc_w, 0);
        theme_build_effective(&doc_th, THEME_LIGHT, ad2->has_custom_bg, ad2->custom_bg, ad2->has_custom_fg, ad2->custom_fg);

        render_surface_init(&sbs);
        memset(&sst, 0, sizeof(sst));
        sst.hover_vis_row = -1;
        sst.item_height = font_scale_px(fc, 28);
        render_sidebar(render_surface_begin(&sbs, scr, side_w, body_h), side_w, body_h, doc, theme_get(THEME_LIGHT), fc, &sst);
        render_surface_present(&sbs, mem, 0, 0, side_w, body_h);
        render_surface_free(&sbs);

        render_surface_init(&ds);
        memset(&vst, 0, sizeof(vst));
        vst.hover_link_idx = -1;
        vst.hover_copy_blk = -1;
        vst.copied_blk = -1;
        vst.cur_match = -1;
        vst.anno = ad2;
        vst.scroll_w = 13;
        vst.eyedrop_active = 1;
        vst.eyedrop_x = 580;
        vst.eyedrop_y = 325;
        vst.eyedrop_color = RGB(201, 42, 42);
        render_document(render_surface_begin(&ds, scr, doc_w, body_h), doc_w, body_h, doc, &lo, &doc_th, fc, &vst);
        render_surface_present(&ds, mem, side_w, 0, doc_w, body_h);
        render_surface_free(&ds);

        render_surface_init(&ss);
        render_statusbar(render_surface_begin(&ss, scr, w, status_h), w, status_h, theme_get(THEME_LIGHT), fc,
                         L"demo.md  [\x6807\x6CE8: 4]", L"\x9605\x8BFB  |  UTF-8  |  XPMath  |  100%");
        render_surface_present(&ss, mem, 0, body_h, w, status_h);
        render_surface_free(&ss);

        save_hbmp_24_dll(mem, bmp, w, h, out_bmp);

        SelectObject(mem, ob);
        DeleteObject(bmp);
        DeleteDC(mem);
        ReleaseDC(NULL, scr);
        font_cache_free(fc);
        xp_free(fc);
        layout_free(&lo);
        md_doc_free(doc);
    }

    anno_free(ad1); xp_free(ad1);
    anno_free(ad2); xp_free(ad2);
    anno_free(ad_diff); xp_free(ad_diff);
    xp_img_shutdown();
    i18n_free();
    return 0;
}

__declspec(dllexport) int __cdecl test_bg_image_render(
    const WCHAR* img_path, const WCHAR* note_path, const WCHAR* out_bmp,
    int theme_id, int fit_mode, int opacity_pct, int auto_proc)
{
    AnnoDoc* ad1 = (AnnoDoc*)xp_calloc(1, sizeof(AnnoDoc));
    AnnoDoc* ad2 = (AnnoDoc*)xp_calloc(1, sizeof(AnnoDoc));
    RenderBgCache bc;
    size_t dlen = xp_strlen(DEMO_MARKDOWN_UTF8);
    WCHAR exp_name[MAX_PATH];
    char exp_hash[65];
    AnnoImportResult r_same;

    if (!ad1 || !ad2) { xp_free(ad1); xp_free(ad2); return -1; }

    i18n_init();
    i18n_set_lang(LANG_ZH_CN);
    fonts_init_embedded(g_dll_mod);
    xp_img_init();
    render_bg_cache_init(&bc);

    anno_init(ad1);
    anno_bind_document(ad1, DEMO_MARKDOWN_UTF8, dlen, L"demo.md", 1);
    ad1->has_bg_img     = 1;
    xp_wcscpy_s(ad1->bg_img_path, MAX_PATH, img_path);
    ad1->bg_img_fit     = (AnnoBgFit)fit_mode;
    ad1->bg_img_opacity = opacity_pct;
    ad1->bg_img_auto    = auto_proc;

    /* Test Undo/Redo on bg image switch */
    anno_push_undo(ad1);
    ad1->bg_img_fit = ANNO_BGFIT_TILE;
    if (!anno_undo(ad1) || ad1->bg_img_fit != (AnnoBgFit)fit_mode) {
        anno_free(ad1); anno_free(ad2); xp_free(ad1); xp_free(ad2);
        render_bg_cache_free(&bc); xp_img_shutdown(); i18n_free();
        return -2;
    }

    if (!anno_save_file(ad1, note_path)) {
        anno_free(ad1); anno_free(ad2); xp_free(ad1); xp_free(ad2);
        render_bg_cache_free(&bc); xp_img_shutdown(); i18n_free();
        return -3;
    }

    anno_init(ad2);
    anno_bind_document(ad2, DEMO_MARKDOWN_UTF8, dlen, L"demo.md", 1);
    r_same = anno_import_file(ad2, note_path, exp_name, MAX_PATH, exp_hash);
    if (r_same != ANNO_IMPORT_OK || !ad2->has_bg_img || ad2->bg_img_fit != (AnnoBgFit)fit_mode ||
        ad2->bg_img_opacity != opacity_pct || ad2->bg_img_auto != auto_proc) {
        anno_free(ad1); anno_free(ad2); xp_free(ad1); xp_free(ad2);
        render_bg_cache_free(&bc); xp_img_shutdown(); i18n_free();
        return -4;
    }

    if (out_bmp && out_bmp[0]) {
        int w = 1280, h = 860, side_w = 230, status_h = 24, body_h = h - status_h, doc_w = w - side_w;
        MdDoc* doc = md_doc_parse(DEMO_MARKDOWN_UTF8, dlen, L"");
        DocLayout lo;
        FontCache* fc = (FontCache*)xp_calloc(1, sizeof(FontCache));
        HDC scr = GetDC(NULL);
        HDC mem = CreateCompatibleDC(scr);
        HBITMAP bmp = CreateCompatibleBitmap(scr, w, h);
        HGDIOBJ ob = SelectObject(mem, bmp);
        const Theme* th = theme_get((ThemeId)theme_id);
        RenderViewState vst;
        RenderSidebarState sst;
        RenderSurface sbs, ds, ss;

        font_cache_init(fc, scr, 96, 100);
        layout_init(&lo);
        layout_build(&lo, doc, scr, fc, doc_w - 13, 0);

        render_surface_init(&sbs);
        memset(&sst, 0, sizeof(sst));
        sst.hover_vis_row = -1;
        sst.item_height = font_scale_px(fc, 28);
        render_sidebar(render_surface_begin(&sbs, scr, side_w, body_h), side_w, body_h, doc, th, fc, &sst);
        render_surface_present(&sbs, mem, 0, 0, side_w, body_h);
        render_surface_free(&sbs);

        render_surface_init(&ds);
        memset(&vst, 0, sizeof(vst));
        vst.hover_link_idx = -1;
        vst.hover_copy_blk = -1;
        vst.copied_blk = -1;
        vst.cur_match = -1;
        vst.anno = ad2;
        vst.bg_cache = &bc;
        vst.scroll_w = 13;
        render_document(render_surface_begin(&ds, scr, doc_w, body_h), doc_w, body_h, doc, &lo, th, fc, &vst);
        render_surface_present(&ds, mem, side_w, 0, doc_w, body_h);
        render_surface_free(&ds);

        render_surface_init(&ss);
        render_statusbar(render_surface_begin(&ss, scr, w, status_h), w, status_h, th, fc,
                         L"demo.md  [BG Image]", L"UTF-8  |  XPMath  |  100%");
        render_surface_present(&ss, mem, 0, body_h, w, status_h);
        render_surface_free(&ss);

        save_hbmp_24_dll(mem, bmp, w, h, out_bmp);

        SelectObject(mem, ob);
        DeleteObject(bmp);
        DeleteDC(mem);
        ReleaseDC(NULL, scr);
        font_cache_free(fc);
        xp_free(fc);
        layout_free(&lo);
        md_doc_free(doc);
    }

    render_bg_cache_free(&bc);
    anno_free(ad1); xp_free(ad1);
    anno_free(ad2); xp_free(ad2);
    xp_img_shutdown();
    i18n_free();
    return 0;
}

__declspec(dllexport) int __cdecl test_perf_bench(
    const WCHAR* bg_img_path,
    int* out_bg_first_us,
    int* out_scroll_bg_avg_us,
    int* out_scroll_anno_avg_us,
    int* out_scroll_plain_avg_us,
    int* out_hover_2k_us)
{
    int w = 1600, h = 960;
    size_t dlen = xp_strlen(DEMO_MARKDOWN_UTF8);
    MdDoc* doc;
    DocLayout lo;
    FontCache* fc;
    HDC scr, ddc;
    RenderSurface ds;
    RenderBgCache bc;
    AnnoDoc* ad;
    RenderViewState vst;
    const Theme* th = theme_get(THEME_LIGHT);
    LARGE_INTEGER t0;
    int f, frames = 40;

    i18n_init();
    i18n_set_lang(LANG_ZH_CN);
    fonts_init_embedded(g_dll_mod);
    xp_img_init();

    fc = (FontCache*)xp_calloc(1, sizeof(FontCache));
    ad = (AnnoDoc*)xp_calloc(1, sizeof(AnnoDoc));
    doc = md_doc_parse(DEMO_MARKDOWN_UTF8, dlen, L"");
    layout_init(&lo);
    render_surface_init(&ds);
    render_bg_cache_init(&bc);
    anno_init(ad);
    anno_bind_document(ad, DEMO_MARKDOWN_UTF8, dlen, L"demo.md", 1);

    scr = GetDC(NULL);
    font_cache_init(fc, scr, 96, 100);
    layout_build(&lo, doc, scr, fc, w - 13, 0);
    ddc = render_surface_begin(&ds, scr, w, h);

    /* 1. Plain scrolling (text + math + code + tables, no bg image) */
    memset(&vst, 0, sizeof(vst));
    vst.hover_link_idx = -1;
    vst.hover_copy_blk = -1;
    vst.copied_blk     = -1;
    vst.cur_match      = -1;
    vst.scroll_w       = 13;
    render_document(ddc, w, h, doc, &lo, th, fc, &vst); /* warmup */
    xp_perf_start(&t0);
    for (f = 0; f < frames; f++) {
        vst.scroll_y = (f * 45) % (lo.total_height > h ? lo.total_height - h : 1);
        render_document(ddc, w, h, doc, &lo, th, fc, &vst);
    }
    if (out_scroll_plain_avg_us) *out_scroll_plain_avg_us = xp_perf_elapsed_us(&t0) / frames;

    /* 2. Background image first-load + auto-soften + render */
    ad->has_bg_img     = 1;
    xp_wcscpy_s(ad->bg_img_path, MAX_PATH, bg_img_path);
    ad->bg_img_fit     = ANNO_BGFIT_COVER;
    ad->bg_img_opacity = 35;
    ad->bg_img_auto    = 1;
    vst.anno     = ad;
    vst.bg_cache = &bc;
    vst.scroll_y = 0;

    xp_perf_start(&t0);
    render_document(ddc, w, h, doc, &lo, th, fc, &vst);
    if (out_bg_first_us) *out_bg_first_us = xp_perf_elapsed_us(&t0);

    /* 3. Scrolling with 1920x1080 Cover + Auto-Soften background image */
    xp_perf_start(&t0);
    for (f = 0; f < frames; f++) {
        vst.scroll_y = (f * 45) % (lo.total_height > h ? lo.total_height - h : 1);
        render_document(ddc, w, h, doc, &lo, th, fc, &vst);
    }
    if (out_scroll_bg_avg_us) *out_scroll_bg_avg_us = xp_perf_elapsed_us(&t0) / frames;

    /* 4. Scrolling with bg image + 12 text styles + 8 translucent marker strokes (straight + curved) */
    {
        int i;
        for (i = 0; i < 12; i++) {
            uint32_t p = (uint32_t)(80 + i * 75);
            anno_add_highlight(ad, p, p + 40, RGB(255, 243, 163));
            anno_add_text_style(ad, p + 5, p + 30, RGB(201, 42, 42), ANNO_STYLE_FG);
        }
        for (i = 0; i < 6; i++) {
            int32_t y10 = 1200 + i * 1100;
            anno_stroke_begin(ad, RGB(250, 176, 5), 16, 96, 400, y10);
            anno_stroke_add_point(ad, 6200, y10);
            anno_stroke_end(ad);
        }
        for (i = 0; i < 2; i++) {
            int32_t y10 = 2000 + i * 2400;
            int k;
            anno_stroke_begin(ad, RGB(47, 158, 68), 16, 96, 600, y10);
            for (k = 1; k <= 16; k++) {
                anno_stroke_add_point(ad, 600 + k * 300, y10 + ((k & 1) ? 180 : -180));
            }
            anno_stroke_end(ad);
        }
    }
    xp_perf_start(&t0);
    for (f = 0; f < frames; f++) {
        vst.scroll_y = (f * 20) % 600;
        render_document(ddc, w, h, doc, &lo, th, fc, &vst);
    }
    if (out_scroll_anno_avg_us) *out_scroll_anno_avg_us = xp_perf_elapsed_us(&t0) / frames;

    /* 5. 2,000 mouse-move hover tests (zero-GDI layout_hover_test!) */
    xp_perf_start(&t0);
    for (f = 0; f < 2000; f++) {
        int32_t lk = -1, cb = -1;
        int mx = lo.content_x + 40 + (f * 37) % (lo.content_w > 80 ? lo.content_w - 80 : 100);
        int my = 120 + (f * 13) % 700;
        layout_hover_test(&lo, doc, mx, my, &lk, &cb);
    }
    if (out_hover_2k_us) *out_hover_2k_us = xp_perf_elapsed_us(&t0);

    ReleaseDC(NULL, scr);
    render_bg_cache_free(&bc);
    render_surface_free(&ds);
    anno_free(ad); xp_free(ad);
    font_cache_free(fc); xp_free(fc);
    layout_free(&lo);
    md_doc_free(doc);
    render_cleanup_resources();
    math_cache_clear();
    xp_img_shutdown();
    i18n_free();
    return 0;
}

__declspec(dllexport) int __cdecl test_config_roundtrip(const WCHAR* ini_path) {
    AppConfig* a = (AppConfig*)xp_calloc(1, sizeof(AppConfig));
    AppConfig* b = (AppConfig*)xp_calloc(1, sizeof(AppConfig));
    int rc = 0;
    if (!a || !b) { xp_free(a); xp_free(b); return -1; }

    config_init_defaults(a);
    a->has_win_rect     = 1;
    a->win_x            = 120;
    a->win_y            = 80;
    a->win_w            = 1440;
    a->win_h            = 900;
    a->win_maximized    = 1;
    a->theme_id         = 1;
    a->zoom_pct         = 130;
    a->show_sidebar     = 0;
    a->sidebar_w_96     = 280;
    a->wide_mode        = 1;
    a->auto_reload      = 0;
    a->edit_split_pct   = 60;
    a->use_builtin_math = 0;
    a->has_lang         = 1;
    a->lang_id          = 3;
    a->has_custom_bg    = 1;
    a->custom_bg        = RGB(22, 32, 42);
    a->has_custom_fg    = 1;
    a->custom_fg        = RGB(240, 240, 220);
    a->has_bg_img       = 1;
    xp_wcscpy_s(a->bg_img_path, MAX_PATH, L"D:\\\x58C1\x7EB8\\scenic_bg.png");
    a->bg_img_fit       = 3;
    a->bg_img_opacity   = 55;
    a->bg_img_auto      = 0;
    a->hl_color         = RGB(190, 227, 248);
    a->fg_color         = RGB(43, 138, 62);
    a->pen_color        = RGB(156, 54, 181);
    a->pen_width        = 7;
    a->auto_align       = 0;
    a->custom_colors[0] = RGB(12, 34, 56);
    a->custom_colors[15]= RGB(210, 180, 90);
    xp_wcscpy_s(a->last_file, MAX_PATH, L"D:\\\x7B14\x8BB0\\readme.md");
    a->last_scroll_y    = 640;

    if (!config_save_file(a, ini_path)) rc = -2;
    config_init_defaults(b);
    if (rc == 0 && !config_load_file(b, ini_path)) rc = -3;

    if (rc == 0) {
        if (!b->has_win_rect || b->win_x != 120 || b->win_y != 80 || b->win_w != 1440 || b->win_h != 900 || !b->win_maximized) rc = -10;
        else if (b->theme_id != 1 || b->zoom_pct != 130 || b->show_sidebar != 0 || b->sidebar_w_96 != 280) rc = -11;
        else if (b->wide_mode != 1 || b->auto_reload != 0 || b->edit_split_pct != 60 || b->use_builtin_math != 0) rc = -12;
        else if (!b->has_lang || b->lang_id != 3) rc = -13;
        else if (!b->has_custom_bg || b->custom_bg != RGB(22, 32, 42) || !b->has_custom_fg || b->custom_fg != RGB(240, 240, 220)) rc = -14;
        else if (!b->has_bg_img || xp_wcscmp(b->bg_img_path, L"D:\\\x58C1\x7EB8\\scenic_bg.png") != 0 || b->bg_img_fit != 3 || b->bg_img_opacity != 55 || b->bg_img_auto != 0) rc = -15;
        else if (b->hl_color != RGB(190, 227, 248) || b->fg_color != RGB(43, 138, 62) || b->pen_color != RGB(156, 54, 181) || b->pen_width != 7 || b->auto_align != 0) rc = -16;
        else if (b->custom_colors[0] != RGB(12, 34, 56) || b->custom_colors[15] != RGB(210, 180, 90)) rc = -17;
        else if (xp_wcscmp(b->last_file, L"D:\\\x7B14\x8BB0\\readme.md") != 0 || b->last_scroll_y != 640) rc = -18;
    }

    xp_free(a);
    xp_free(b);
    return rc;
}

static int str_contains_n(const char* hay, size_t hlen, const char* needle) {
    size_t nlen = xp_strlen(needle);
    size_t i;
    if (nlen == 0) return 1;
    if (!hay || hlen < nlen) return 0;
    for (i = 0; i + nlen <= hlen; i++) {
        if (memcmp(hay + i, needle, nlen) == 0) return 1;
    }
    return 0;
}

static int wstr_find_sub(const WCHAR* hay, size_t hlen, const WCHAR* needle) {
    size_t nlen = xp_wcslen(needle);
    size_t i, j;
    if (nlen == 0 || !hay || hlen < nlen) return -1;
    for (i = 0; i + nlen <= hlen; i++) {
        int eq = 1;
        for (j = 0; j < nlen; j++) {
            if (hay[i + j] != needle[j]) { eq = 0; break; }
        }
        if (eq) return (int)i;
    }
    return -1;
}

static int render_md_full_bmp(const char* md_utf8, const WCHAR* base_dir,
                              int w, int max_h, int theme_id, const WCHAR* out_bmp)
{
    size_t ulen = xp_strlen(md_utf8);
    MdDoc* doc = md_doc_parse(md_utf8, ulen, base_dir ? base_dir : L"");
    DocLayout lo;
    FontCache* fc;
    HDC scr, ddc;
    RenderSurface ds;
    RenderViewState vst;
    const Theme* th = theme_get((ThemeId)theme_id);
    int h, ok = 0;
    if (!doc) return 0;
    fc = (FontCache*)xp_calloc(1, sizeof(FontCache));
    if (!fc) { md_doc_free(doc); return 0; }
    layout_init(&lo);
    scr = GetDC(NULL);
    font_cache_init(fc, scr, 96, 100);
    layout_build(&lo, doc, scr, fc, w - 13, 0);
    h = lo.total_height + 24;
    if (h < 320) h = 320;
    if (max_h > 0 && h > max_h) h = max_h;
    render_surface_init(&ds);
    ddc = render_surface_begin(&ds, scr, w, h);
    memset(&vst, 0, sizeof(vst));
    vst.hover_link_idx = -1;
    vst.hover_copy_blk = -1;
    vst.copied_blk     = -1;
    vst.cur_match      = -1;
    vst.scroll_w       = 13;
    render_document(ddc, w, h, doc, &lo, th, fc, &vst);
    if (out_bmp && out_bmp[0]) {
        ok = save_hbmp_24_dll(ddc, ds.bmp, w, h, out_bmp);
    } else {
        ok = 1;
    }
    render_surface_free(&ds);
    ReleaseDC(NULL, scr);
    font_cache_free(fc);
    xp_free(fc);
    layout_free(&lo);
    md_doc_free(doc);
    return ok;
}

static const char TEST_DIAG_P0_MD[] =
    "# Shinkou Native Mermaid Engine — P0 Charts\n\n"
    "## 1. Flowchart (TD + Subgraph + Shapes + CJK + Style)\n\n"
    "```mermaid\n"
    "flowchart TD\n"
    "    A([开始请求]) --> B{用户是否登录?}\n"
    "    B -->|是| C[执行业务逻辑]\n"
    "    B -->|否| D[跳转登录页]\n"
    "    subgraph 核心服务\n"
    "        C ==> E[(主数据库)]\n"
    "        E -.-> F{{缓存更新}}\n"
    "    end\n"
    "    F --> G((返回响应))\n"
    "    D --> A\n"
    "    style C fill:#d3f9d8,stroke:#2b8a3e,color:#1b4332\n"
    "```\n\n"
    "## 2. Sequence Diagram (Autonumber + Activation + Alt + Loop + Note)\n\n"
    "```mermaid\n"
    "sequenceDiagram\n"
    "    autonumber\n"
    "    actor U as 用户\n"
    "    participant G as 网关\n"
    "    participant S as 业务服务\n"
    "    participant D as 数据库\n"
    "    U->>+G: 发起请求\n"
    "    G->>+S: 转发调用\n"
    "    alt 缓存命中\n"
    "        S-->>G: 直接返回\n"
    "    else 缓存未命中\n"
    "        S->>+D: 查询数据\n"
    "        D-->>-S: 返回记录\n"
    "    end\n"
    "    Note right of S: 自动写入缓存\n"
    "    S-->>-G: 响应结果\n"
    "    G-->>-U: HTTP 200 OK\n"
    "```\n\n"
    "## 3. UML Class Diagram\n\n"
    "```mermaid\n"
    "classDiagram\n"
    "    class Repository~T~ {\n"
    "        <<interface>>\n"
    "        +findById(int id) T\n"
    "        +save(T entity) bool\n"
    "    }\n"
    "    class User {\n"
    "        +int id\n"
    "        -String name\n"
    "        +login() bool\n"
    "    }\n"
    "    class Order {\n"
    "        +int orderId\n"
    "        +double amount\n"
    "        +create()\n"
    "    }\n"
    "    class OrderService {\n"
    "        +createOrder()\n"
    "        +cancelOrder()\n"
    "    }\n"
    "    Repository <|.. OrderService\n"
    "    User \"1\" *-- \"*\" Order : places\n"
    "    OrderService --> Order : manages\n"
    "```\n\n"
    "## 4. State Diagram v2\n\n"
    "```mermaid\n"
    "stateDiagram-v2\n"
    "    [*] --> 待支付\n"
    "    待支付 --> 已支付 : 支付成功\n"
    "    待支付 --> 已取消 : 超时关闭\n"
    "    已支付 --> 已发货 : 仓库出库\n"
    "    已发货 --> 已完成 : 确认收货\n"
    "    已支付 --> 已支付 : 补充备注\n"
    "    已完成 --> [*]\n"
    "    已取消 --> [*]\n"
    "```\n\n"
    "## 5. ER Diagram (Crow's Foot)\n\n"
    "```mermaid\n"
    "erDiagram\n"
    "    USER {\n"
    "        int id PK\n"
    "        string name\n"
    "        string email UK\n"
    "    }\n"
    "    ORDER {\n"
    "        int id PK\n"
    "        int user_id FK\n"
    "        decimal amount\n"
    "    }\n"
    "    PRODUCT {\n"
    "        int id PK\n"
    "        string title\n"
    "    }\n"
    "    USER ||--o{ ORDER : places\n"
    "    ORDER }|--|{ PRODUCT : contains\n"
    "```\n";

static const char TEST_DIAG_P1_MD[] =
    "# Shinkou Native Mermaid Engine — P1 Charts & Error Handling\n\n"
    "## 6. Pie Chart\n\n"
    "```mermaid\n"
    "pie showData\n"
    "    title 模块体积占比 (KB)\n"
    "    \"图表引擎\" : 95\n"
    "    \"数学排版\" : 62\n"
    "    \"Markdown解析\" : 88\n"
    "    \"批注与导出\" : 54\n"
    "    \"内置字体\" : 290\n"
    "```\n\n"
    "## 7. Gantt Chart\n\n"
    "```mermaid\n"
    "gantt\n"
    "    title Shinkou v2.5 研发里程碑\n"
    "    dateFormat YYYY-MM-DD\n"
    "    section 核心稳定性\n"
    "    原子保存与批注锚点 :done, s1, 2026-01-01, 5d\n"
    "    section 图表与导出\n"
    "    原生Mermaid引擎 :active, s2, after s1, 10d\n"
    "    SVG解析与打印PDF :crit, s3, after s2, 6d\n"
    "```\n\n"
    "## 8. Timeline\n\n"
    "```mermaid\n"
    "timeline\n"
    "    title Shinkou 版本演进\n"
    "    section 奠基期\n"
    "        v1.0 : 纯C Zero-CRT : Windows XP 兼容\n"
    "        v2.0 : 2D 数学公式 : 阅读批注\n"
    "    section 进阶期\n"
    "        v2.5 : 10类原生Mermaid : SVG与PDF打印\n"
    "```\n\n"
    "## 9. Mindmap\n\n"
    "```mermaid\n"
    "mindmap\n"
    "  root((Shinkou MDReader))\n"
    "    轻量原生\n"
    "      纯C Zero-CRT\n"
    "      XP 5.01 兼容\n"
    "    图表渲染\n"
    "      P0 流程与UML\n"
    "      P1 统计与脑图\n"
    "    专业批注\n"
    "      锚点重定位\n"
    "      复习笔记导出\n"
    "```\n\n"
    "## 10. XY Chart (Bar + Line)\n\n"
    "```mermaid\n"
    "xychart-beta\n"
    "    title \"月度渲染性能对比 (FPS)\"\n"
    "    x-axis [1月, 2月, 3月, 4月, 5月]\n"
    "    y-axis \"帧率\" 0 --> 500\n"
    "    bar [180, 240, 310, 390, 460]\n"
    "    line [160, 220, 290, 370, 445]\n"
    "```\n\n"
    "## 11. Syntax Error Card & Unsupported Fallback\n\n"
    "```mermaid\n"
    "flowchart TD\n"
    "    A[未闭合节点 --> B[结束]\n"
    "```\n\n"
    "```mermaid\n"
    "sankey-beta\n"
    "A,B,10\n"
    "B,C,5\n"
    "```\n";

static const char TEST_CUSTOM_SVG[] =
    "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"360\" height=\"220\" viewBox=\"0 0 360 220\">"
    "<rect x=\"8\" y=\"8\" width=\"344\" height=\"204\" rx=\"14\" fill=\"#f8f9fa\" stroke=\"#228be6\" stroke-width=\"2\"/>"
    "<g transform=\"translate(180, 110)\">"
    "  <circle cx=\"-90\" cy=\"0\" r=\"42\" fill=\"#d0ebff\" stroke=\"#1971c2\" stroke-width=\"2\"/>"
    "  <polygon points=\"0,-44 46,36 -46,36\" fill=\"#ffe8cc\" stroke=\"#e8590c\" stroke-width=\"2\"/>"
    "  <path d=\"M 65 -35 C 95 -55, 130 -15, 100 20 C 80 42, 55 25, 65 -35 Z\" fill=\"#d3f9d8\" stroke=\"#2b8a3e\" stroke-width=\"2\"/>"
    "</g>"
    "<text x=\"180\" y=\"34\" text-anchor=\"middle\" font-size=\"15\" font-weight=\"bold\" fill=\"#1864ab\">Shinkou Pure-C SVG 1.1</text>"
    "</svg>";

__declspec(dllexport) int __cdecl test_diagrams_and_svg(
    const WCHAR* out_p0_bmp,
    const WCHAR* out_p1_bmp,
    const WCHAR* out_svg_rt_bmp,
    const WCHAR* out_svg_custom_bmp,
    int* out_ok_count,
    int* out_err_ok,
    int* out_unsup_ok,
    int* out_svg_ok,
    int* out_html_ok,
    int* out_cached_us)
{
    int ok_cnt = 0, err_ok = 0, unsup_ok = 0, svg_ok = 1, html_ok = 0, cached_us = 0;
    MdDoc *doc0, *doc1;
    FontCache* fc;
    HDC scr;
    const Theme* th_light = theme_get(THEME_LIGHT);
    const Theme* th_dark  = theme_get(THEME_DARK);
    uint32_t i;
    int svg_rt_done = 0;

    i18n_init();
    i18n_set_lang(LANG_ZH_CN);
    fonts_init_embedded(g_dll_mod);
    xp_img_init();

    fc = (FontCache*)xp_calloc(1, sizeof(FontCache));
    if (!fc) return -1;
    scr = GetDC(NULL);
    font_cache_init(fc, scr, 96, 100);

    doc0 = md_doc_parse(TEST_DIAG_P0_MD, xp_strlen(TEST_DIAG_P0_MD), L"");
    doc1 = md_doc_parse(TEST_DIAG_P1_MD, xp_strlen(TEST_DIAG_P1_MD), L"");
    if (!doc0 || !doc1) {
        md_doc_free(doc0); md_doc_free(doc1);
        font_cache_free(fc); xp_free(fc); ReleaseDC(NULL, scr);
        return -2;
    }

    /* 1. Verify all 5 P0 charts compile cleanly & export valid SVG */
    for (i = 0; i < doc0->block_count; i++) {
        const DocBlock* b = &doc0->blocks[i];
        if (b->type != BLK_DIAGRAM) continue;
        {
            const DiagScene* sc = diagram_cache_get(
                doc0->pool.data + b->extra_off, b->extra_len,
                doc0->pool.data + b->diag_src_off, b->diag_src_len,
                th_light, scr, fc);
            if (sc && !sc->has_error && !sc->unsupported && sc->cmd_count > 0 && sc->width > 0 && sc->height > 0) {
                DiagTheme dth;
                size_t slen = 0;
                char* svg;
                ok_cnt++;
                diagram_theme_from_app(&dth, th_light);
                svg = diagram_export_svg(sc, &dth, &slen);
                if (!svg || slen < 40 || !str_contains_n(svg, slen, "<svg") || !str_contains_n(svg, slen, "</svg>")) {
                    svg_ok = 0;
                } else if (!svg_rt_done) {
                    /* Round-trip Flowchart SVG through our native SVG 1.1 rasterizer! */
                    int sw = 0, sh = 0;
                    HBITMAP hbmp = svg_render_utf8_to_bitmap(svg, slen, &sw, &sh);
                    if (hbmp && sw > 20 && sh > 20) {
                        if (out_svg_rt_bmp && out_svg_rt_bmp[0]) {
                            HDC mdc = CreateCompatibleDC(scr);
                            HGDIOBJ ob = SelectObject(mdc, hbmp);
                            save_hbmp_24_dll(mdc, hbmp, sw, sh, out_svg_rt_bmp);
                            SelectObject(mdc, ob);
                            DeleteDC(mdc);
                        }
                        DeleteObject(hbmp);
                        svg_rt_done = 1;
                    } else {
                        if (hbmp) DeleteObject(hbmp);
                        svg_ok = 0;
                    }
                }
                xp_free(svg);
            }
        }
    }

    /* 2. Verify all 5 P1 charts + syntax error + unsupported fallback */
    for (i = 0; i < doc1->block_count; i++) {
        const DocBlock* b = &doc1->blocks[i];
        if (b->type != BLK_DIAGRAM) continue;
        {
            const DiagScene* sc = diagram_cache_get(
                doc1->pool.data + b->extra_off, b->extra_len,
                doc1->pool.data + b->diag_src_off, b->diag_src_len,
                th_dark, scr, fc);
            if (!sc) continue;
            if (sc->has_error) {
                if (sc->error_line >= 1 && sc->error_col >= 1) err_ok = 1;
            } else if (sc->unsupported) {
                unsup_ok = 1;
            } else if (sc->cmd_count > 0 && sc->width > 0 && sc->height > 0) {
                DiagTheme dth;
                size_t slen = 0;
                char* svg;
                ok_cnt++;
                diagram_theme_from_app(&dth, th_dark);
                svg = diagram_export_svg(sc, &dth, &slen);
                if (!svg || slen < 40 || !str_contains_n(svg, slen, "<svg") || !str_contains_n(svg, slen, "</svg>")) {
                    svg_ok = 0;
                }
                xp_free(svg);
            }
        }
    }

    /* 3. Rasterize custom SVG 1.1 showcase with transforms, bezier paths, polygon, text */
    {
        int cw = 0, ch = 0;
        HBITMAP hbmp = svg_render_utf8_to_bitmap(TEST_CUSTOM_SVG, xp_strlen(TEST_CUSTOM_SVG), &cw, &ch);
        if (hbmp && cw == 360 && ch == 220) {
            if (out_svg_custom_bmp && out_svg_custom_bmp[0]) {
                HDC mdc = CreateCompatibleDC(scr);
                HGDIOBJ ob = SelectObject(mdc, hbmp);
                save_hbmp_24_dll(mdc, hbmp, cw, ch, out_svg_custom_bmp);
                SelectObject(mdc, ob);
                DeleteDC(mdc);
            }
            DeleteObject(hbmp);
        } else {
            if (hbmp) DeleteObject(hbmp);
            svg_ok = 0;
        }
    }
    if (!svg_rt_done) svg_ok = 0;

    /* 4. Verify upgraded HTML export (<code class="language-c"> + inline <svg> diagram) */
    {
        static const char html_src[] =
            "# HTML Export Check\n\n"
            "```c\nint main(void) { return 0; }\n```\n\n"
            "```mermaid\nflowchart LR\n  A[Start] --> B[Done]\n```\n";
        MdDoc* hdoc = md_doc_parse(html_src, xp_strlen(html_src), L"");
        if (hdoc) {
            size_t hlen = 0;
            char* html = md_doc_export_html(hdoc, L"ExportTest", 0, &hlen);
            if (html &&
                str_contains_n(html, hlen, "class=\"language-c\"") &&
                str_contains_n(html, hlen, "<figure class=\"diagram\">") &&
                str_contains_n(html, hlen, "<svg ") &&
                str_contains_n(html, hlen, "<details")) {
                html_ok = 1;
            }
            xp_free(html);
            md_doc_free(hdoc);
        }
    }

    /* 5. Render full P0 (Light) and P1 (Dark) visual snapshots */
    render_md_full_bmp(TEST_DIAG_P0_MD, L"", 1180, 4200, THEME_LIGHT, out_p0_bmp);
    render_md_full_bmp(TEST_DIAG_P1_MD, L"", 1180, 4200, THEME_DARK,  out_p1_bmp);

    /* 6. Benchmark 40 cached scroll frames over the 5-diagram P0 document */
    {
        DocLayout lo;
        RenderSurface ds;
        RenderViewState vst;
        HDC ddc;
        LARGE_INTEGER t0;
        int f, frames = 40;
        layout_init(&lo);
        layout_build(&lo, doc0, scr, fc, 1280 - 13, 0);
        render_surface_init(&ds);
        ddc = render_surface_begin(&ds, scr, 1280, 860);
        memset(&vst, 0, sizeof(vst));
        vst.hover_link_idx = -1;
        vst.hover_copy_blk = -1;
        vst.copied_blk     = -1;
        vst.cur_match      = -1;
        vst.scroll_w       = 13;
        /* Warm up diagram bitmap cache across the document */
        for (f = 0; f < 6; f++) {
            vst.scroll_y = (f * 450) % (lo.total_height > 860 ? lo.total_height - 860 : 1);
            render_document(ddc, 1280, 860, doc0, &lo, th_light, fc, &vst);
        }
        xp_perf_start(&t0);
        for (f = 0; f < frames; f++) {
            vst.scroll_y = (f * 60) % (lo.total_height > 860 ? lo.total_height - 860 : 1);
            render_document(ddc, 1280, 860, doc0, &lo, th_light, fc, &vst);
        }
        cached_us = xp_perf_elapsed_us(&t0) / frames;
        render_surface_free(&ds);
        layout_free(&lo);
    }

    if (out_ok_count)  *out_ok_count  = ok_cnt;
    if (out_err_ok)    *out_err_ok    = err_ok;
    if (out_unsup_ok)  *out_unsup_ok  = unsup_ok;
    if (out_svg_ok)    *out_svg_ok    = svg_ok;
    if (out_html_ok)   *out_html_ok   = html_ok;
    if (out_cached_us) *out_cached_us = cached_us;

    md_doc_free(doc0);
    md_doc_free(doc1);
    font_cache_free(fc);
    xp_free(fc);
    ReleaseDC(NULL, scr);
    diagram_bmp_cache_clear();
    diagram_cache_clear();
    xp_img_shutdown();
    i18n_free();
    return 0;
}

static int read_raw_head(const WCHAR* path, unsigned char* out, DWORD cap, DWORD* out_rd) {
    HANDLE hf = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD rd = 0;
    if (hf == INVALID_HANDLE_VALUE) return 0;
    ReadFile(hf, out, cap, &rd, NULL);
    CloseHandle(hf);
    if (out_rd) *out_rd = rd;
    return 1;
}

__declspec(dllexport) int __cdecl test_reliability_and_features(
    const WCHAR* work_dir,
    const WCHAR* out_math_bmp,
    int* out_pass_mask)
{
    int mask = 0;
    WCHAR p1[MAX_PATH], p2[MAX_PATH], p3[MAX_PATH], ptmp[MAX_PATH];

    i18n_init();
    i18n_set_lang(LANG_ZH_CN);
    fonts_init_embedded(g_dll_mod);
    xp_img_init();

    /* Bit 0 (1): Atomic file write + no stray .tmp */
    xp_wcscpy_s(p1, MAX_PATH, work_dir);
    xp_wcscat_s(p1, MAX_PATH, L"\\v5_atomic.txt");
    xp_wcscpy_s(ptmp, MAX_PATH, p1);
    xp_wcscat_s(ptmp, MAX_PATH, L".tmp");
    {
        const char* payload = "Atomic write test \xE4\xB8\xAD\xE6\x96\x87 12345\n";
        size_t plen = xp_strlen(payload);
        size_t rlen = 0;
        XpEncoding enc = XP_ENC_UTF8;
        if (xp_write_file_atomic(p1, payload, plen)) {
            char* back = xp_read_file_as_utf8(p1, &rlen, &enc);
            if (back && rlen == plen && memcmp(back, payload, plen) == 0 &&
                GetFileAttributesW(ptmp) == INVALID_FILE_ATTRIBUTES) {
                mask |= 1;
            }
            xp_free(back);
        }
        DeleteFileW(p1);
    }

    /* Bit 1 (2): Encoding + BOM + CRLF preservation round-trip */
    xp_wcscpy_s(p2, MAX_PATH, work_dir);
    xp_wcscat_s(p2, MAX_PATH, L"\\v5_bom_crlf.md");
    xp_wcscpy_s(p3, MAX_PATH, work_dir);
    xp_wcscat_s(p3, MAX_PATH, L"\\v5_utf16_crlf.md");
    {
        const char* src_lf = "Line 1 \xE6\xB5\x8B\xE8\xAF\x95\nLine 2\n";
        unsigned char head[16];
        DWORD rd = 0;
        int ok_bom = 0, ok_u16 = 0;
        if (xp_write_file_encoded(p2, src_lf, xp_strlen(src_lf), XP_ENC_UTF8_BOM, 1)) {
            size_t rlen = 0;
            XpEncoding enc = XP_ENC_UTF8;
            char* back = xp_read_file_as_utf8(p2, &rlen, &enc);
            if (read_raw_head(p2, head, sizeof(head), &rd) && rd >= 3 &&
                head[0] == 0xEF && head[1] == 0xBB && head[2] == 0xBF &&
                enc == XP_ENC_UTF8_BOM && back && xp_detect_crlf(back, rlen) == 1) {
                ok_bom = 1;
            }
            xp_free(back);
        }
        if (xp_write_file_encoded(p3, src_lf, xp_strlen(src_lf), XP_ENC_UTF16_LE, 1)) {
            size_t rlen = 0;
            XpEncoding enc = XP_ENC_UTF8;
            char* back = xp_read_file_as_utf8(p3, &rlen, &enc);
            if (read_raw_head(p3, head, sizeof(head), &rd) && rd >= 2 &&
                head[0] == 0xFF && head[1] == 0xFE &&
                enc == XP_ENC_UTF16_LE && back && xp_detect_crlf(back, rlen) == 1) {
                ok_u16 = 1;
            }
            xp_free(back);
        }
        if (ok_bom && ok_u16) mask |= 2;
        DeleteFileW(p2);
        DeleteFileW(p3);
    }

    /* Bits 2, 3, 4 (4, 8, 16): anno_has_unsaved, anchor relocation, Markdown review notes export */
    {
        static const char md_v1[] =
            "# Compiler Notes\n\n"
            "First intro sentence about parsing.\n\n"
            "The Core Algorithm handles layered Sugiyama layout cleanly.\n";
        static const char md_v2[] =
            "# Compiler Notes\n\n"
            "Newly inserted preamble paragraph pushing everything down by many characters!\n\n"
            "Second inserted paragraph with extra context.\n\n"
            "First intro sentence about parsing.\n\n"
            "The Core Algorithm handles layered Sugiyama layout cleanly.\n";
        AnnoDoc* ad = (AnnoDoc*)xp_calloc(1, sizeof(AnnoDoc));
        FontCache* fc = (FontCache*)xp_calloc(1, sizeof(FontCache));
        HDC scr = GetDC(NULL);
        MdDoc* d1 = md_doc_parse(md_v1, xp_strlen(md_v1), L"");
        MdDoc* d2 = md_doc_parse(md_v2, xp_strlen(md_v2), L"");
        DocLayout lo1, lo2;
        WCHAR note_p[MAX_PATH];
        xp_wcscpy_s(note_p, MAX_PATH, work_dir);
        xp_wcscat_s(note_p, MAX_PATH, L"\\v5_anchor_test.mdnote");

        if (ad && fc && d1 && d2) {
            int pos1, pos2;
            font_cache_init(fc, scr, 96, 100);
            layout_init(&lo1);
            layout_init(&lo2);
            layout_build(&lo1, d1, scr, fc, 900, 0);
            layout_build(&lo2, d2, scr, fc, 900, 0);

            anno_init(ad);
            anno_bind_document(ad, md_v1, xp_strlen(md_v1), L"notes.md", 1);
            pos1 = wstr_find_sub(lo1.flat_text.data, lo1.flat_text.len, L"Core Algorithm");
            pos2 = wstr_find_sub(lo2.flat_text.data, lo2.flat_text.len, L"Core Algorithm");

            if (!anno_has_unsaved(ad) && pos1 >= 0 && pos2 > pos1) {
                int unsaved_ok = 1;
                anno_add_highlight(ad, (uint32_t)pos1, (uint32_t)(pos1 + 14), RGB(255, 243, 163));
                anno_capture_anchors(ad, lo1.flat_text.data, lo1.flat_text.len);
                if (!anno_has_unsaved(ad)) unsaved_ok = 0;
                if (!anno_save_file(ad, note_p) || anno_has_unsaved(ad)) unsaved_ok = 0;
                anno_add_text_style(ad, (uint32_t)pos1, (uint32_t)(pos1 + 4), RGB(201, 42, 42), ANNO_STYLE_UNDERLINE);
                if (!anno_has_unsaved(ad)) unsaved_ok = 0;
                if (unsaved_ok) mask |= 4;

                /* Relocate highlight anchors onto edited document V2 */
                anno_relocate_anchors(ad, lo2.flat_text.data, lo2.flat_text.len);
                if (ad->hl_count >= 1 &&
                    ad->highlights[0].flat_start == (uint32_t)pos2 &&
                    ad->highlights[0].flat_end == (uint32_t)(pos2 + 14)) {
                    mask |= 8;
                }

                /* Export Markdown review notes */
                {
                    size_t nlen = 0;
                    char* notes = anno_export_markdown(ad, lo2.flat_text.data, lo2.flat_text.len, L"notes.md", &nlen);
                    if (notes && str_contains_n(notes, nlen, "Core Algorithm") && str_contains_n(notes, nlen, "- **[")) {
                        mask |= 16;
                    }
                    xp_free(notes);
                }
            }
            layout_free(&lo1);
            layout_free(&lo2);
            font_cache_free(fc);
            anno_free(ad);
        }
        DeleteFileW(note_p);
        md_doc_free(d1);
        md_doc_free(d2);
        ReleaseDC(NULL, scr);
        xp_free(fc);
        xp_free(ad);
    }

    /* Bit 5 (32): [TOC] expansion & <img width height> attribute parsing */
    {
        static const char toc_img_md[] =
            "[TOC]\n\n"
            "# Alpha Section\n\n"
            "<img src=\"sample_chart.png\" width=\"180\" height=\"90\" alt=\"chart\" />\n\n"
            "## Beta Section\n\n"
            "### Gamma Section\n";
        MdDoc* doc = md_doc_parse(toc_img_md, xp_strlen(toc_img_md), work_dir);
        if (doc) {
            uint32_t i, int_links = 0;
            for (i = 0; i < doc->link_count; i++) {
                if (doc->links[i].is_internal) int_links++;
            }
            if (int_links >= 3 && doc->image_count >= 1 &&
                doc->images[0].req_w == 180 && doc->images[0].req_h == 90) {
                mask |= 32;
            }
            md_doc_free(doc);
        }
    }

    /* Bit 6 (64): Expanded syntax language detection */
    {
        static const WCHAR* langs[] = {
            L"cmake", L"makefile", L"dockerfile", L"glsl", L"hlsl", L"wgsl",
            L"php", L"matlab", L"julia", L"vue", L"asm", L"postgresql", L"kotlin", L"batch"
        };
        int all_ok = 1;
        size_t i;
        for (i = 0; i < sizeof(langs) / sizeof(langs[0]); i++) {
            if (syn_detect_lang(langs[i], xp_wcslen(langs[i])) == SYN_LANG_NONE) {
                all_ok = 0;
                break;
            }
        }
        if (all_ok) mask |= 64;
    }

    /* Bit 7 (128): Enhanced LaTeX Math visual render */
    {
        static const char math_v5_md[] =
            "# Enhanced 2D LaTeX Math Engine\n\n"
            "1. Boxed & Cancel & Colored Equation:\n\n"
            "$$\\boxed{E = mc^2} \\qquad \\frac{\\cancel{(x-1)}(x+2)}{\\cancel{x-1}} = x+2 \\qquad \\textcolor{#c92a2a}{\\nabla \\times \\mathbf{E} = -\\frac{\\partial \\mathbf{B}}{\\partial t}} \\tag{1}$$\n\n"
            "2. Overbrace & Underbrace:\n\n"
            "$$\\overbrace{a + b + \\cdots + z}^{26\\text{ terms}} \\qquad \\underbrace{1 + 2 + \\cdots + n}_{\\frac{n(n+1)}{2}} \\tag{2}$$\n\n"
            "3. Overset, Underset & Split Alignment:\n\n"
            "$$f(x) \\overset{\\text{def}}{=} \\underset{h \\to 0}{\\lim} \\frac{g(x+h) - g(x)}{h} \\tag{3}$$\n\n"
            "$$\\begin{split} (a+b)^3 &= (a+b)(a^2 + 2ab + b^2) \\\\ &= a^3 + 3a^2 b + 3ab^2 + b^3 \\end{split} \\tag{4}$$\n";
        if (render_md_full_bmp(math_v5_md, work_dir, 1080, 1200, THEME_LIGHT, out_math_bmp)) {
            mask |= 128;
        }
    }

    if (out_pass_mask) *out_pass_mask = mask;

    math_cache_clear();
    xp_img_shutdown();
    i18n_free();
    return 0;
}

typedef struct PerfAuditMetrics {
    int parse_1mb_us;
    int layout_1mb_us;
    int scroll_1mb_avg_us;
    int find_1mb_us;
    int toc_10k_us;
    int sidebar_100_us;
    int parse_5mb_us;
    int layout_5mb_us;
    int diag_cold_dark_us;
    int diag_scroll_avg_us;
    int math_layout_us;
    int math_scroll_avg_us;
    int code_scroll_avg_us;
} PerfAuditMetrics;

__declspec(dllexport) int __cdecl test_perf_audit_suite(
    const WCHAR* stress_1mb_path,
    PerfAuditMetrics* out)
{
    char* mb1 = NULL;
    size_t mb1_len = 0;
    XpEncoding enc = XP_ENC_UTF8;
    FontCache* fc;
    HDC scr;
    LARGE_INTEGER t0;
    const Theme* th_light = theme_get(THEME_LIGHT);
    const Theme* th_dark  = theme_get(THEME_DARK);

    if (!out) return -1;
    memset(out, 0, sizeof(*out));

    i18n_init();
    i18n_set_lang(LANG_ZH_CN);
    fonts_init_embedded(g_dll_mod);
    xp_img_init();

    fc = (FontCache*)xp_calloc(1, sizeof(FontCache));
    if (!fc) return -2;
    scr = GetDC(NULL);
    font_cache_init(fc, scr, 96, 100);

    /* 1..6: 1 MB stress document (parse, layout, scroll, find, active_toc, sidebar) */
    mb1 = xp_read_file_as_utf8(stress_1mb_path, &mb1_len, &enc);
    if (mb1 && mb1_len > 0) {
        MdDoc* doc;
        DocLayout lo;
        RenderSurface ds, sbs;
        RenderViewState vst;
        RenderSidebarState sst;
        HDC ddc, sdc;
        FindMatch* matches = NULL;
        int mcnt = 0;
        int f;

        /* Warm font cache once so timing measures algorithmic speed */
        {
            MdDoc* wd = md_doc_parse(DEMO_MARKDOWN_UTF8, xp_strlen(DEMO_MARKDOWN_UTF8), L"");
            DocLayout wlo;
            layout_init(&wlo);
            layout_build(&wlo, wd, scr, fc, 1267, 0);
            layout_free(&wlo);
            md_doc_free(wd);
        }

        xp_perf_start(&t0);
        doc = md_doc_parse(mb1, mb1_len, L"");
        out->parse_1mb_us = xp_perf_elapsed_us(&t0);

        layout_init(&lo);
        xp_perf_start(&t0);
        layout_build(&lo, doc, scr, fc, 1267, 0);
        out->layout_1mb_us = xp_perf_elapsed_us(&t0);

        render_surface_init(&ds);
        ddc = render_surface_begin(&ds, scr, 1280, 860);
        memset(&vst, 0, sizeof(vst));
        vst.hover_link_idx = -1;
        vst.hover_copy_blk = -1;
        vst.copied_blk     = -1;
        vst.cur_match      = -1;
        vst.scroll_w       = 13;
        render_document(ddc, 1280, 860, doc, &lo, th_light, fc, &vst);
        xp_perf_start(&t0);
        for (f = 0; f < 60; f++) {
            vst.scroll_y = (f * 8765) % (lo.total_height > 860 ? lo.total_height - 860 : 1);
            render_document(ddc, 1280, 860, doc, &lo, th_light, fc, &vst);
        }
        out->scroll_1mb_avg_us = xp_perf_elapsed_us(&t0) / 60;
        render_surface_free(&ds);

        xp_perf_start(&t0);
        layout_find_all(&lo, L"benchmark", 9, &matches, &mcnt);
        out->find_1mb_us = xp_perf_elapsed_us(&t0);
        xp_free(matches);

        xp_perf_start(&t0);
        {
            volatile int sink = 0;
            for (f = 0; f < 10000; f++) {
                int sy = (f * 67) % (lo.total_height > 1 ? lo.total_height : 1);
                sink += layout_active_toc_index(&lo, doc, sy);
            }
            (void)sink;
        }
        out->toc_10k_us = xp_perf_elapsed_us(&t0);

        render_surface_init(&sbs);
        sdc = render_surface_begin(&sbs, scr, 240, 840);
        memset(&sst, 0, sizeof(sst));
        sst.active_toc    = 1200;
        sst.hover_vis_row = -1;
        sst.item_height   = 28;
        sst.scroll_y      = 24000;
        xp_perf_start(&t0);
        for (f = 0; f < 100; f++) {
            sst.scroll_y = (f * 300) % 40000;
            render_sidebar(sdc, 240, 840, doc, th_light, fc, &sst);
        }
        out->sidebar_100_us = xp_perf_elapsed_us(&t0);
        render_surface_free(&sbs);

        layout_free(&lo);
        md_doc_free(doc);

        /* 7. 5 MB large document parse + layout */
        {
            size_t mb5_len = mb1_len * 5;
            char* mb5 = (char*)xp_malloc(mb5_len + 1);
            if (mb5) {
                int k;
                MdDoc* d5;
                DocLayout lo5;
                for (k = 0; k < 5; k++) memcpy(mb5 + k * mb1_len, mb1, mb1_len);
                mb5[mb5_len] = 0;
                xp_perf_start(&t0);
                d5 = md_doc_parse(mb5, mb5_len, L"");
                out->parse_5mb_us = xp_perf_elapsed_us(&t0);
                layout_init(&lo5);
                xp_perf_start(&t0);
                layout_build(&lo5, d5, scr, fc, 1267, 0);
                out->layout_5mb_us = xp_perf_elapsed_us(&t0);
                layout_free(&lo5);
                md_doc_free(d5);
                xp_free(mb5);
            }
        }
        xp_free(mb1);
    }

    /* 8. Mermaid 10 charts cold layout + dark-theme first render + cached scroll */
    {
        XpBuf comb;
        MdDoc* ddoc;
        DocLayout dlo;
        RenderSurface ds;
        RenderViewState vst;
        HDC ddc;
        int f;
        xp_buf_init(&comb);
        xp_buf_append_str(&comb, TEST_DIAG_P0_MD);
        xp_buf_append_str(&comb, "\n");
        xp_buf_append_str(&comb, TEST_DIAG_P1_MD);
        diagram_bmp_cache_clear();
        diagram_cache_clear();
        ddoc = md_doc_parse(comb.data, comb.len, L"");
        layout_init(&dlo);
        render_surface_init(&ds);
        ddc = render_surface_begin(&ds, scr, 1280, 860);
        memset(&vst, 0, sizeof(vst));
        vst.hover_link_idx = -1; vst.hover_copy_blk = -1; vst.copied_blk = -1; vst.cur_match = -1; vst.scroll_w = 13;

        xp_perf_start(&t0);
        layout_build(&dlo, ddoc, scr, fc, 1267, 0);
        for (f = 0; f * 700 < dlo.total_height; f++) {
            vst.scroll_y = f * 700;
            render_document(ddc, 1280, 860, ddoc, &dlo, th_dark, fc, &vst);
        }
        out->diag_cold_dark_us = xp_perf_elapsed_us(&t0);

        xp_perf_start(&t0);
        for (f = 0; f < 40; f++) {
            vst.scroll_y = (f * 130) % (dlo.total_height > 860 ? dlo.total_height - 860 : 1);
            render_document(ddc, 1280, 860, ddoc, &dlo, th_dark, fc, &vst);
        }
        out->diag_scroll_avg_us = xp_perf_elapsed_us(&t0) / 40;

        render_surface_free(&ds);
        layout_free(&dlo);
        md_doc_free(ddoc);
        xp_buf_free(&comb);
    }

    /* 9. Math-dense document (120 distinct formulas -> tests cache thrashing & scroll!) */
    {
        XpBuf mb;
        MdDoc* mdoc;
        DocLayout mlo;
        RenderSurface ds;
        RenderViewState vst;
        HDC ddc;
        int k, f;
        xp_buf_init(&mb);
        xp_buf_append_str(&mb, "# Math Dense Benchmark\n\n");
        for (k = 1; k <= 120; k++) {
            char nb[16];
            xp_int_to_str(k, nb, 16);
            xp_buf_append_str(&mb, "Formula ");
            xp_buf_append_str(&mb, nb);
            xp_buf_append_str(&mb, ": $$\\sum_{i=1}^{");
            xp_buf_append_str(&mb, nb);
            xp_buf_append_str(&mb, "} \\frac{x^i + \\sqrt{i + ");
            xp_buf_append_str(&mb, nb);
            xp_buf_append_str(&mb, "}}{i!} = \\int_0^{\\infty} e^{-t} t^{");
            xp_buf_append_str(&mb, nb);
            xp_buf_append_str(&mb, "} \\, dt$$\n\n");
        }
        math_cache_clear();
        mdoc = md_doc_parse(mb.data, mb.len, L"");
        layout_init(&mlo);
        xp_perf_start(&t0);
        layout_build(&mlo, mdoc, scr, fc, 1267, 0);
        out->math_layout_us = xp_perf_elapsed_us(&t0);

        render_surface_init(&ds);
        ddc = render_surface_begin(&ds, scr, 1280, 860);
        memset(&vst, 0, sizeof(vst));
        vst.hover_link_idx = -1; vst.hover_copy_blk = -1; vst.copied_blk = -1; vst.cur_match = -1; vst.scroll_w = 13;
        xp_perf_start(&t0);
        for (f = 0; f < 40; f++) {
            vst.scroll_y = (f * 240) % (mlo.total_height > 860 ? mlo.total_height - 860 : 1);
            render_document(ddc, 1280, 860, mdoc, &mlo, th_light, fc, &vst);
        }
        out->math_scroll_avg_us = xp_perf_elapsed_us(&t0) / 40;

        render_surface_free(&ds);
        layout_free(&mlo);
        md_doc_free(mdoc);
        xp_buf_free(&mb);
    }

    /* 10. Syntax-highlighted code block heavy scrolling (500 lines of C) */
    {
        XpBuf cb;
        MdDoc* cdoc;
        DocLayout clo;
        RenderSurface ds;
        RenderViewState vst;
        HDC ddc;
        int k, f;
        xp_buf_init(&cb);
        xp_buf_append_str(&cb, "# Code Scroll Benchmark\n\n```c\n");
        for (k = 0; k < 500; k++) {
            xp_buf_append_str(&cb, "static int compute_node_rank(const uint32_t* edges, size_t n, int depth) { /* fast loop */ return (int)(n * 3 + depth); }\n");
        }
        xp_buf_append_str(&cb, "```\n");
        cdoc = md_doc_parse(cb.data, cb.len, L"");
        layout_init(&clo);
        layout_build(&clo, cdoc, scr, fc, 1267, 0);
        render_surface_init(&ds);
        ddc = render_surface_begin(&ds, scr, 1280, 860);
        memset(&vst, 0, sizeof(vst));
        vst.hover_link_idx = -1; vst.hover_copy_blk = -1; vst.copied_blk = -1; vst.cur_match = -1; vst.scroll_w = 13;
        render_document(ddc, 1280, 860, cdoc, &clo, th_dark, fc, &vst);
        xp_perf_start(&t0);
        for (f = 0; f < 60; f++) {
            vst.scroll_y = (f * 120) % (clo.total_height > 860 ? clo.total_height - 860 : 1);
            render_document(ddc, 1280, 860, cdoc, &clo, th_dark, fc, &vst);
        }
        out->code_scroll_avg_us = xp_perf_elapsed_us(&t0) / 60;
        render_surface_free(&ds);
        layout_free(&clo);
        md_doc_free(cdoc);
        xp_buf_free(&cb);
    }

    ReleaseDC(NULL, scr);
    font_cache_free(fc);
    xp_free(fc);
    render_cleanup_resources();
    math_cache_clear();
    xp_img_shutdown();
    i18n_free();
    return 0;
}

typedef struct StressBenchOut {
    int layout_us;
    int decoded_hbmp_after_layout;
    int full_scroll_avg_us;
    int strip_scroll_avg_us;
    int gdi_before;
    int gdi_after;
    int gdi_peak;
    int total_height;
} StressBenchOut;

__declspec(dllexport) int __cdecl test_mem_leak_and_scroll_stress(
    const WCHAR* md_path, int cycles, StressBenchOut* out)
{
    size_t len = 0;
    XpEncoding enc = XP_ENC_UTF8;
    char* utf8;
    WCHAR dir[MAX_PATH];
    int c;
    HANDLE hproc = GetCurrentProcess();

    if (!md_path || !md_path[0] || !out) return -1;
    memset(out, 0, sizeof(*out));
    if (cycles < 1) cycles = 1;

    utf8 = xp_read_file_as_utf8(md_path, &len, &enc);
    if (!utf8 || len == 0) return -2;
    xp_path_dirname(md_path, dir, MAX_PATH);

    i18n_init();
    i18n_set_lang(LANG_ZH_CN);
    fonts_init_embedded(g_dll_mod);
    xp_img_init();

    /* Warm up persistent singletons once before baseline GDI measurement */
    {
        HDC scr = GetDC(NULL);
        FontCache* fc = (FontCache*)xp_calloc(1, sizeof(FontCache));
        MdDoc* doc = md_doc_parse("# Warmup\n\nHello $x^2$", 21, dir);
        DocLayout lo;
        RenderSurface ds;
        RenderViewState vst;
        font_cache_init(fc, scr, 96, 100);
        layout_init(&lo);
        layout_build(&lo, doc, scr, fc, 1267, 0);
        render_surface_init(&ds);
        memset(&vst, 0, sizeof(vst));
        vst.hover_link_idx = -1; vst.hover_copy_blk = -1; vst.copied_blk = -1; vst.cur_match = -1; vst.scroll_w = 13;
        render_document(render_surface_begin(&ds, scr, 1280, 860), 1280, 860, doc, &lo, theme_get(THEME_LIGHT), fc, &vst);
        render_surface_free(&ds);
        layout_free(&lo);
        render_img_cache_clear();
        md_doc_free(doc);
        font_cache_free(fc);
        xp_free(fc);
        ReleaseDC(NULL, scr);
        render_cleanup_resources();
        math_cache_clear();
    }

    out->gdi_before = (int)GetGuiResources(hproc, GR_GDIOBJECTS);
    out->gdi_peak   = out->gdi_before;

    for (c = 0; c < cycles; c++) {
        HDC scr = GetDC(NULL);
        FontCache* fc = (FontCache*)xp_calloc(1, sizeof(FontCache));
        MdDoc* doc;
        DocLayout lo;
        RenderSurface ds;
        HDC ddc;
        RenderViewState vst;
        const Theme* th = theme_get(THEME_LIGHT);
        LARGE_INTEGER t0;
        uint32_t i;
        int f, max_s, gcur;

        font_cache_init(fc, scr, 96, 100);
        doc = md_doc_parse(utf8, len, dir);
        layout_init(&lo);

        xp_perf_start(&t0);
        layout_build(&lo, doc, scr, fc, 1267, 0);
        if (c == 0) out->layout_us = xp_perf_elapsed_us(&t0);

        if (c == 0) {
            int cnt = 0;
            for (i = 0; i < doc->image_count; i++) {
                if (doc->images[i].hbmp) cnt++;
            }
            out->decoded_hbmp_after_layout = cnt;
            out->total_height = lo.total_height;
        }

        render_surface_init(&ds);
        ddc = render_surface_begin(&ds, scr, 1280, 860);
        memset(&vst, 0, sizeof(vst));
        vst.hover_link_idx = -1; vst.hover_copy_blk = -1; vst.copied_blk = -1; vst.cur_match = -1; vst.scroll_w = 13;
        max_s = (lo.total_height > 860) ? (lo.total_height - 860) : 1;

        /* Pass A: Scroll through entire doc (warms LRU caches, exercises eviction) */
        for (f = 0; f < 60; f++) {
            vst.scroll_y = MulDiv(f, max_s, 60);
            vst.has_clip = 0;
            render_document(ddc, 1280, 860, doc, &lo, th, fc, &vst);
            gcur = (int)GetGuiResources(hproc, GR_GDIOBJECTS);
            if (gcur > out->gdi_peak) out->gdi_peak = gcur;
        }

        if (c == 0) {
            /* Pass B: Measure steady-state full-viewport scroll over cached images/content */
            xp_perf_start(&t0);
            for (f = 0; f < 60; f++) {
                vst.scroll_y = (f * 35) % max_s;
                vst.has_clip = 0;
                render_document(ddc, 1280, 860, doc, &lo, th, fc, &vst);
            }
            out->full_scroll_avg_us = xp_perf_elapsed_us(&t0) / 60;

            /* Pass C: Measure steady-state 16px smooth-scroll strip repaint (actual app hot path!) */
            xp_perf_start(&t0);
            for (f = 0; f < 120; f++) {
                vst.scroll_y = (f * 16) % max_s;
                vst.has_clip = 1;
                vst.clip_rc.left = 0; vst.clip_rc.top = 860 - 18;
                vst.clip_rc.right = 1267; vst.clip_rc.bottom = 860;
                render_document(ddc, 1280, 860, doc, &lo, th, fc, &vst);
            }
            out->strip_scroll_avg_us = xp_perf_elapsed_us(&t0) / 120;
        }

        render_surface_free(&ds);
        layout_free(&lo);
        render_img_cache_clear();
        md_doc_free(doc);
        font_cache_free(fc);
        xp_free(fc);
        ReleaseDC(NULL, scr);
        render_cleanup_resources();
        math_cache_clear();
    }

    out->gdi_after = (int)GetGuiResources(hproc, GR_GDIOBJECTS);

    xp_free(utf8);
    xp_img_shutdown();
    i18n_free();
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, void* res) {
    (void)res;
    if (reason == DLL_PROCESS_ATTACH) g_dll_mod = h;
    if (reason == DLL_PROCESS_DETACH) {
        render_cleanup_resources();
        diagram_bmp_cache_clear();
        diagram_cache_clear();
        math_cache_clear();
        fonts_shutdown();
    }
    return TRUE;
}
#endif
