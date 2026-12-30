#ifndef XP_CRT_H
#define XP_CRT_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#ifndef WINVER
#define WINVER 0x0501
#endif

#include <windows.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Dynamic byte buffer */
typedef struct XpBuf {
    char*  data;
    size_t len;
    size_t cap;
} XpBuf;

/* Dynamic wide char buffer */
typedef struct XpWBuf {
    WCHAR* data;
    size_t len;
    size_t cap;
} XpWBuf;

/* Encoding detection result */
typedef enum XpEncoding {
    XP_ENC_UTF8 = 0,
    XP_ENC_UTF8_BOM,
    XP_ENC_UTF16_LE,
    XP_ENC_UTF16_BE,
    XP_ENC_ANSI
} XpEncoding;

/* Memory helpers */
void* xp_malloc(size_t sz);
void* xp_calloc(size_t n, size_t sz);
void* xp_realloc(void* p, size_t sz);
void  xp_free(void* p);
void  __cdecl qsort(void* base, size_t num, size_t size,
                    int (__cdecl *cmp)(const void*, const void*));

/* String helpers (pure, zero-CRT) */
size_t xp_strlen(const char* s);
int    xp_strcmp(const char* a, const char* b);
int    xp_strncmp(const char* a, const char* b, size_t n);
int    xp_stricmp(const char* a, const char* b);
int    xp_strnicmp(const char* a, const char* b, size_t n);
char*  xp_strdup_n(const char* s, size_t n);

size_t xp_wcslen(const WCHAR* s);
int    xp_wcscmp(const WCHAR* a, const WCHAR* b);
int    xp_wcsicmp(const WCHAR* a, const WCHAR* b);
int    xp_wcsnicmp(const WCHAR* a, const WCHAR* b, size_t n);
void   xp_wcscpy_s(WCHAR* dst, size_t dst_cap, const WCHAR* src);
void   xp_wcscat_s(WCHAR* dst, size_t dst_cap, const WCHAR* src);
WCHAR* xp_wcsdup_n(const WCHAR* s, size_t n);
WCHAR  xp_towlower(WCHAR c);

/* Integer formatting (no stdio needed) */
int    xp_int_to_wstr(int val, WCHAR* out, size_t cap);
int    xp_int_to_str(int val, char* out, size_t cap);
int    xp_uint_to_str(unsigned int val, char* out, size_t cap);

/* Pure integer / fixed-point math (Zero-CRT, IA-32 safe, no float/64-bit div) */
int    xp_isqrt(int v);
int    xp_sin_q12(int deg10);      /* deg10 = degrees * 10, returns sin * 4096 */
int    xp_cos_q12(int deg10);      /* deg10 = degrees * 10, returns cos * 4096 */
int    xp_atan2_deg10(int dy, int dx); /* returns -1800..1800 (degrees * 10) */
int    xp_parse_fixed100(const char* s, size_t len, int* out_val, size_t* out_consumed);

/* Buffers */
void   xp_buf_init(XpBuf* b);
void   xp_buf_free(XpBuf* b);
int    xp_buf_reserve(XpBuf* b, size_t extra);
int    xp_buf_append(XpBuf* b, const char* data, size_t len);
int    xp_buf_append_str(XpBuf* b, const char* s);
int    xp_buf_append_ch(XpBuf* b, char c);
int    xp_buf_append_int(XpBuf* b, int val);

void   xp_wbuf_init(XpWBuf* b);
void   xp_wbuf_free(XpWBuf* b);
int    xp_wbuf_reserve(XpWBuf* b, size_t extra);
int    xp_wbuf_append(XpWBuf* b, const WCHAR* data, size_t len);
int    xp_wbuf_append_str(XpWBuf* b, const WCHAR* s);
int    xp_wbuf_append_ch(XpWBuf* b, WCHAR c);
int    xp_wbuf_append_utf8(XpWBuf* b, const char* utf8, size_t len);
int    xp_wbuf_append_codepoint(XpWBuf* b, unsigned int cp);

/* UTF-8 / UTF-16 / File I/O */
WCHAR* xp_utf8_to_wide(const char* s, size_t len, size_t* out_len);
char*  xp_wide_to_utf8(const WCHAR* s, size_t len, size_t* out_len);
char*  xp_read_file_as_utf8(const WCHAR* path, size_t* out_len, XpEncoding* out_enc);
int    xp_detect_crlf(const char* utf8, size_t len);
int    xp_write_file_bytes(const WCHAR* path, const void* data, size_t len);
int    xp_write_file_atomic(const WCHAR* path, const void* data, size_t len);
int    xp_write_file_encoded(const WCHAR* path, const char* utf8, size_t len, XpEncoding enc, int use_crlf);
const WCHAR* xp_encoding_name(XpEncoding enc);

/* High-resolution timer (milliseconds, XP-safe) */
DWORD  xp_tick_ms(void);
void   xp_perf_start(LARGE_INTEGER* t);
int    xp_perf_elapsed_us(const LARGE_INTEGER* start);

/* XP-safe dynamic modern Windows APIs */
void   xp_init_dpi_awareness(void);
int    xp_get_window_dpi(HWND hwnd);
void   xp_set_dark_titlebar(HWND hwnd, BOOL dark);
void   xp_set_control_dark_theme(HWND hwnd, BOOL dark);
int    xp_dwm_flush(void);
BOOL   xp_alpha_fill_rect(HDC hdc, const RECT* rc, COLORREF color, BYTE alpha);
BOOL   xp_alpha_blit_premul(HDC dst, int dx, int dy, int w, int h, HDC src, int sx, int sy);

/* XP-safe GDI+ dynamic image loader (falls back to GDI LoadImageW for BMP) */
void   xp_img_init(void);
void   xp_img_shutdown(void);
HMODULE xp_img_gdip_module(void);
int    xp_img_probe_size(const WCHAR* path, int* out_w, int* out_h);
HBITMAP xp_img_load_file(const WCHAR* path, int* out_w, int* out_h);
int    xp_img_save_bmp(HDC hdc, HBITMAP hbmp, int w, int h, const WCHAR* path);
int    xp_img_save_png(HDC hdc, HBITMAP hbmp, int w, int h, const WCHAR* path);
int    xp_img_copy_clipboard(HWND hwnd, HDC hdc, HBITMAP hbmp, int w, int h);

/* Path utilities */
void   xp_path_dirname(const WCHAR* filepath, WCHAR* dir_out, size_t cap);
void   xp_path_resolve_relative(const WCHAR* base_dir, const WCHAR* rel_utf16, WCHAR* out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* XP_CRT_H */
