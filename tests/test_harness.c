/* Comprehensive unit test, i18n, embedded XPMath font, collapsible sidebar,
 * toolbar, stress benchmark, and visual renderer DLL harness for XPMarkdown. */
#include "xp_crt.h"
#include "md_doc.h"
#include "theme.h"
#include "layout.h"
#include "render.h"
#include "i18n.h"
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

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, void* res) {
    (void)res;
    if (reason == DLL_PROCESS_ATTACH) g_dll_mod = h;
    if (reason == DLL_PROCESS_DETACH) fonts_shutdown();
    return TRUE;
}
#endif
