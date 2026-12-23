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

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, void* res) {
    (void)res;
    if (reason == DLL_PROCESS_ATTACH) g_dll_mod = h;
    if (reason == DLL_PROCESS_DETACH) {
        render_cleanup_resources();
        math_cache_clear();
        fonts_shutdown();
    }
    return TRUE;
}
#endif
