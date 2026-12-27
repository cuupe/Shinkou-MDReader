#ifndef SHINKOU_PRINT_H
#define SHINKOU_PRINT_H

#include "xp_crt.h"
#include "md_doc.h"
#include "anno.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Show native Win32 Print Dialog (supports physical printers on XP~Win11
 * and Microsoft Print to PDF on Win10/11) and print document with vector pagination.
 * Returns 1 on success, 0 on user cancel, -1 on print error. */
int print_document_dialog(HWND owner, MdDoc* doc, const AnnoDoc* anno,
                          const WCHAR* doc_title, int use_builtin_math);

#ifdef __cplusplus
}
#endif

#endif /* SHINKOU_PRINT_H */
