#include "print.h"
#include "layout.h"
#include "render.h"
#include "theme.h"
#include <commdlg.h>

/* =========================================================================
 * Native Win32 Printing & PDF Output Engine (Pure C, Zero-CRT, XP 5.01+)
 * Uses standard PrintDlgW + StartDocW / StartPage / EndPage / EndDoc.
 * Produces crisp, searchable vector text, vector LaTeX math, vector Mermaid
 * diagrams, and smart block/line pagination (no sliced text lines or orphan
 * headings!). Works natively with Microsoft Print to PDF & physical printers.
 * ========================================================================= */

#define PRINT_MAX_PAGES 512

typedef struct PrintPageSlice {
    int y_start;
    int y_end;
} PrintPageSlice;

/* Compute clean pagination slices that never cut through text lines,
 * keep diagrams/small blocks intact, and prevent orphan headings at page bottom. */
static int compute_page_slices(const MdDoc* doc, const DocLayout* lo,
                               int page_h, PrintPageSlice* pages, int max_pages) {
    int count = 0;
    int cur_y = 0;

    if (!lo || lo->total_height <= 0 || page_h < 64) return 0;

    while (cur_y < lo->total_height && count < max_pages) {
        int target_end = cur_y + page_h;
        int best_end = target_end;
        uint32_t bi;

        if (target_end >= lo->total_height) {
            pages[count].y_start = cur_y;
            pages[count].y_end   = lo->total_height;
            count++;
            break;
        }

        /* Inspect the block straddling target_end */
        for (bi = 0; bi < lo->block_count; bi++) {
            const LayoutBlock* lb = &lo->blocks[bi];
            const DocBlock* db = &doc->blocks[lb->doc_block_idx];
            if (lb->y_bottom <= cur_y) continue;
            if (lb->y_top >= target_end) break;

            if (lb->y_top > cur_y && lb->y_bottom > target_end) {
                int blk_h = lb->y_bottom - lb->y_top;

                /* 1. Keep diagrams, display math, HR, and compact blocks whole on next page! */
                if (db->type == BLK_DIAGRAM || db->type == BLK_MATH_DISPLAY ||
                    db->type == BLK_HEADING || blk_h <= page_h * 45 / 100) {
                    best_end = lb->y_top;
                    break;
                }

                /* 2. For multi-line blocks (paragraphs / code), break cleanly between lines */
                if (lb->line_count > 0) {
                    uint32_t li;
                    int split_y = lb->y_top;
                    for (li = 0; li < lb->line_count; li++) {
                        const LayoutLine* ln = &lo->lines[lb->line_start + li];
                        if (ln->y + ln->height <= target_end) {
                            split_y = ln->y + ln->height;
                        } else {
                            break;
                        }
                    }
                    if (split_y > cur_y + page_h / 4) {
                        best_end = split_y;
                        break;
                    }
                }

                /* 3. For tall tables, break cleanly on row boundary */
                if (db->type == BLK_TABLE && lb->cell_count > 0 && lb->col_count > 0) {
                    uint32_t ci;
                    int split_y = lb->y_top;
                    for (ci = 0; ci < lb->cell_count; ci += lb->col_count) {
                        const LayoutCellBox* cb = &lo->cells[lb->cell_start + ci];
                        if (cb->y + cb->h <= target_end) {
                            split_y = cb->y + cb->h;
                        } else {
                            break;
                        }
                    }
                    if (split_y > cur_y + page_h / 4) {
                        best_end = split_y;
                        break;
                    }
                }
            }

            /* 4. Avoid orphan heading sitting alone at the very bottom of a page */
            if (db->type == BLK_HEADING && lb->y_top > cur_y + page_h * 78 / 100 &&
                bi + 1 < lo->block_count && lo->blocks[bi + 1].y_bottom > target_end) {
                best_end = lb->y_top;
                break;
            }
        }

        if (best_end <= cur_y + 32) best_end = target_end;
        pages[count].y_start = cur_y;
        pages[count].y_end   = best_end;
        count++;
        cur_y = best_end;
    }

    return count;
}

int print_document_dialog(HWND owner, MdDoc* doc, const AnnoDoc* anno,
                          const WCHAR* doc_title, int use_builtin_math) {
    PRINTDLGW pd;
    HDC pdc;
    DOCINFOW di;
    int dpi_x, dpi_y, page_w, page_h;
    int margin_x, margin_y, hdr_h, ftr_h, body_w, body_h;
    FontCache* pfc;
    DocLayout plo;
    PrintPageSlice* pages;
    int page_count, p_from, p_to, p;
    Theme prn_th;
    const WCHAR* title = (doc_title && doc_title[0]) ? doc_title : L"Shinkou MDReader";
    int ok = 1;

    if (!doc) return 0;

    memset(&pd, 0, sizeof(pd));
    pd.lStructSize = sizeof(pd);
    pd.hwndOwner   = owner;
    pd.Flags       = PD_RETURNDC | PD_USEDEVMODECOPIESANDCOLLATE | PD_NOSELECTION | PD_HIDEPRINTTOFILE;
    pd.nFromPage   = 1;
    pd.nToPage     = 1;
    pd.nMinPage    = 1;
    pd.nMaxPage    = PRINT_MAX_PAGES;
    pd.nCopies     = 1;

    if (!PrintDlgW(&pd)) {
        return 0; /* user cancelled */
    }
    pdc = pd.hDC;
    if (!pdc) return -1;

    dpi_x  = GetDeviceCaps(pdc, LOGPIXELSX);
    dpi_y  = GetDeviceCaps(pdc, LOGPIXELSY);
    page_w = GetDeviceCaps(pdc, HORZRES);
    page_h = GetDeviceCaps(pdc, VERTRES);
    if (dpi_x < 72) dpi_x = 300;
    if (dpi_y < 72) dpi_y = 300;
    if (page_w < 200 || page_h < 200) {
        DeleteDC(pdc);
        if (pd.hDevMode) GlobalFree(pd.hDevMode);
        if (pd.hDevNames) GlobalFree(pd.hDevNames);
        return -1;
    }

    margin_x = MulDiv(dpi_x, 55, 100); /* ~0.55 inch (~14 mm) margins */
    margin_y = MulDiv(dpi_y, 55, 100);
    hdr_h    = MulDiv(dpi_y, 28, 100);
    ftr_h    = MulDiv(dpi_y, 28, 100);
    body_w   = page_w - margin_x * 2;
    body_h   = page_h - margin_y * 2 - hdr_h - ftr_h;
    if (body_w < 100 || body_h < 100) {
        DeleteDC(pdc);
        if (pd.hDevMode) GlobalFree(pd.hDevMode);
        if (pd.hDevNames) GlobalFree(pd.hDevNames);
        return -1;
    }

    pfc   = (FontCache*)xp_calloc(1, sizeof(FontCache));
    pages = (PrintPageSlice*)xp_calloc(PRINT_MAX_PAGES, sizeof(PrintPageSlice));
    if (!pfc || !pages) {
        xp_free(pfc);
        xp_free(pages);
        DeleteDC(pdc);
        if (pd.hDevMode) GlobalFree(pd.hDevMode);
        if (pd.hDevNames) GlobalFree(pd.hDevNames);
        return -1;
    }

    /* Clean Light paper theme for crisp black-on-white printing / PDF */
    prn_th = *theme_get(THEME_LIGHT);
    prn_th.bg = RGB(255, 255, 255);

    font_cache_init(pfc, pdc, dpi_y, 100);
    font_cache_set_builtin_math(pfc, use_builtin_math);

    layout_init(&plo);
    layout_build(&plo, doc, pdc, pfc, body_w, 1);

    page_count = compute_page_slices(doc, &plo, body_h, pages, PRINT_MAX_PAGES);
    if (page_count <= 0) {
        layout_free(&plo);
        font_cache_free(pfc);
        xp_free(pfc);
        xp_free(pages);
        DeleteDC(pdc);
        if (pd.hDevMode) GlobalFree(pd.hDevMode);
        if (pd.hDevNames) GlobalFree(pd.hDevNames);
        return -1;
    }

    p_from = 0;
    p_to   = page_count - 1;
    if (pd.Flags & PD_PAGENUMS) {
        if (pd.nFromPage >= 1) p_from = (int)pd.nFromPage - 1;
        if (pd.nToPage >= 1 && (int)pd.nToPage - 1 < p_to) p_to = (int)pd.nToPage - 1;
        if (p_from > p_to) p_from = p_to;
    }

    memset(&di, 0, sizeof(di));
    di.cbSize      = sizeof(di);
    di.lpszDocName = title;

    if (StartDocW(pdc, &di) <= 0) {
        ok = -1;
    } else {
        const CachedFont* hf = font_cache_get(pfc, pdc, 0, 10, 0, 0, 0, 0);
        for (p = p_from; p <= p_to; p++) {
            int slice_h = pages[p].y_end - pages[p].y_start;
            int saved;
            RenderViewState vst;
            WCHAR pg_txt[48], n1[16], n2[16];

            if (StartPage(pdc) <= 0) { ok = -1; break; }

            /* Page header (document title + subtle rule) */
            if (hf && hf->hfont) {
                HGDIOBJ of = SelectObject(pdc, hf->hfont);
                HPEN rpen = CreatePen(PS_SOLID, MulDiv(1, dpi_y, 96), RGB(210, 215, 222));
                HGDIOBJ op = SelectObject(pdc, rpen);
                RECT hrc = { margin_x, margin_y, page_w - margin_x, margin_y + hdr_h - MulDiv(4, dpi_y, 96) };
                SetBkMode(pdc, TRANSPARENT);
                SetTextColor(pdc, RGB(110, 118, 128));
                DrawTextW(pdc, title, -1, &hrc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                MoveToEx(pdc, margin_x, margin_y + hdr_h - MulDiv(2, dpi_y, 96), NULL);
                LineTo(pdc, page_w - margin_x, margin_y + hdr_h - MulDiv(2, dpi_y, 96));

                /* Page footer (Page X / Y) */
                xp_int_to_wstr(p + 1, n1, 16);
                xp_int_to_wstr(page_count, n2, 16);
                xp_wcscpy_s(pg_txt, 48, n1);
                xp_wcscat_s(pg_txt, 48, L" / ");
                xp_wcscat_s(pg_txt, 48, n2);
                {
                    int fy = page_h - margin_y - ftr_h;
                    RECT frc = { margin_x, fy + MulDiv(4, dpi_y, 96), page_w - margin_x, page_h - margin_y };
                    MoveToEx(pdc, margin_x, fy + MulDiv(2, dpi_y, 96), NULL);
                    LineTo(pdc, page_w - margin_x, fy + MulDiv(2, dpi_y, 96));
                    DrawTextW(pdc, pg_txt, -1, &frc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                }

                SelectObject(pdc, op);
                DeleteObject(rpen);
                SelectObject(pdc, of);
            }

            /* Render page body slice with pure vector GDI! */
            saved = SaveDC(pdc);
            IntersectClipRect(pdc, margin_x, margin_y + hdr_h, margin_x + body_w, margin_y + hdr_h + slice_h);
            SetViewportOrgEx(pdc, margin_x, margin_y + hdr_h, NULL);

            memset(&vst, 0, sizeof(vst));
            vst.scroll_y       = pages[p].y_start;
            vst.hover_link_idx = -1;
            vst.hover_copy_blk = -1;
            vst.copied_blk     = -1;
            vst.hover_diag_blk = -1;
            vst.cur_match      = -1;
            vst.anno           = anno;
            vst.scroll_w       = 0;
            vst.is_print       = 1;

            render_document(pdc, body_w, slice_h, doc, &plo, &prn_th, pfc, &vst);
            RestoreDC(pdc, saved);

            if (EndPage(pdc) <= 0) { ok = -1; break; }
        }
        EndDoc(pdc);
    }

    layout_free(&plo);
    font_cache_free(pfc);
    xp_free(pfc);
    xp_free(pages);
    DeleteDC(pdc);
    if (pd.hDevMode) GlobalFree(pd.hDevMode);
    if (pd.hDevNames) GlobalFree(pd.hDevNames);
    return ok;
}
