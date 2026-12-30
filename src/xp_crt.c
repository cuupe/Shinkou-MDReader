#include "xp_crt.h"
#include "svg_render.h"

/* =========================================================================
 * Minimal Zero-CRT Runtime for Windows XP (5.01) through Windows 11
 * Provides exact standard C symbols needed by MD4C + Entity table + app,
 * backed solely by XP-compatible Win32 APIs (kernel32/user32/gdi32).
 * ========================================================================= */

#ifdef _MSC_VER
#pragma function(memcpy, memmove, memset, memcmp, memchr, strlen, strcmp, strncmp)
#endif

int _fltused = 0;

static HANDLE g_heap = NULL;

static HANDLE get_heap(void) {
    if (!g_heap) {
        g_heap = GetProcessHeap();
    }
    return g_heap;
}

void* __cdecl malloc(size_t sz) {
    if (sz == 0) sz = 1;
    return HeapAlloc(get_heap(), 0, sz);
}

void* __cdecl calloc(size_t n, size_t sz) {
    size_t total;
    if (n != 0 && sz > ((size_t)-1) / n) return NULL;
    total = n * sz;
    if (total == 0) total = 1;
    return HeapAlloc(get_heap(), HEAP_ZERO_MEMORY, total);
}

void* __cdecl realloc(void* p, size_t sz) {
    if (!p) return malloc(sz);
    if (sz == 0) {
        HeapFree(get_heap(), 0, p);
        return NULL;
    }
    return HeapReAlloc(get_heap(), 0, p, sz);
}

void __cdecl free(void* p) {
    if (p) {
        HeapFree(get_heap(), 0, p);
    }
}

void* __cdecl memcpy(void* dst, const void* src, size_t n) {
    unsigned char* d = (unsigned char*)dst;
    const unsigned char* s = (const unsigned char*)src;
    while (n >= sizeof(size_t) * 4) {
        ((size_t*)d)[0] = ((const size_t*)s)[0];
        ((size_t*)d)[1] = ((const size_t*)s)[1];
        ((size_t*)d)[2] = ((const size_t*)s)[2];
        ((size_t*)d)[3] = ((const size_t*)s)[3];
        d += sizeof(size_t) * 4;
        s += sizeof(size_t) * 4;
        n -= sizeof(size_t) * 4;
    }
    while (n >= sizeof(size_t)) {
        *(size_t*)d = *(const size_t*)s;
        d += sizeof(size_t);
        s += sizeof(size_t);
        n -= sizeof(size_t);
    }
    while (n--) *d++ = *s++;
    return dst;
}

void* __cdecl memmove(void* dst, const void* src, size_t n) {
    unsigned char* d = (unsigned char*)dst;
    const unsigned char* s = (const unsigned char*)src;
    if (d == s || n == 0) return dst;
    if (d < s || d >= s + n) {
        return memcpy(dst, src, n);
    }
    d += n;
    s += n;
    while (n--) *--d = *--s;
    return dst;
}

void* __cdecl memset(void* dst, int c, size_t n) {
    unsigned char* d = (unsigned char*)dst;
    unsigned char v = (unsigned char)c;
    size_t vw = (size_t)v;
    vw |= vw << 8;
    vw |= vw << 16;
#if defined(_WIN64)
    vw |= vw << 32;
#endif
    while (n >= sizeof(size_t) * 4) {
        ((size_t*)d)[0] = vw;
        ((size_t*)d)[1] = vw;
        ((size_t*)d)[2] = vw;
        ((size_t*)d)[3] = vw;
        d += sizeof(size_t) * 4;
        n -= sizeof(size_t) * 4;
    }
    while (n >= sizeof(size_t)) {
        *(size_t*)d = vw;
        d += sizeof(size_t);
        n -= sizeof(size_t);
    }
    while (n--) *d++ = v;
    return dst;
}

int __cdecl memcmp(const void* a, const void* b, size_t n) {
    const unsigned char* p = (const unsigned char*)a;
    const unsigned char* q = (const unsigned char*)b;
    while (n--) {
        if (*p != *q) return (int)*p - (int)*q;
        p++; q++;
    }
    return 0;
}

void* __cdecl memchr(const void* ptr, int ch, size_t n) {
    const unsigned char* p = (const unsigned char*)ptr;
    unsigned char c = (unsigned char)ch;
    while (n--) {
        if (*p == c) return (void*)p;
        p++;
    }
    return NULL;
}

size_t __cdecl strlen(const char* s) {
    const char* p = s;
    while (*p) p++;
    return (size_t)(p - s);
}

int __cdecl strcmp(const char* a, const char* b) {
    while (*a && (*a == *b)) { a++; b++; }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int __cdecl strncmp(const char* a, const char* b, size_t n) {
    while (n--) {
        unsigned char ca = (unsigned char)*a++;
        unsigned char cb = (unsigned char)*b++;
        if (ca != cb) return (int)ca - (int)cb;
        if (ca == 0) return 0;
    }
    return 0;
}

char* __cdecl strchr(const char* s, int c) {
    char ch = (char)c;
    while (*s) {
        if (*s == ch) return (char*)s;
        s++;
    }
    return (ch == 0) ? (char*)s : NULL;
}

void* __cdecl bsearch(const void* key, const void* base, size_t num, size_t size,
                      int (__cdecl *cmp)(const void*, const void*)) {
    size_t lo = 0, hi = num;
    const unsigned char* b = (const unsigned char*)base;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        const void* elem = b + mid * size;
        int r = cmp(key, elem);
        if (r == 0) return (void*)elem;
        if (r < 0) hi = mid;
        else lo = mid + 1;
    }
    return NULL;
}

static void qsort_swap(unsigned char* a, unsigned char* b, size_t size) {
    unsigned char tmp;
    if (a == b) return;
    while (size--) {
        tmp = *a; *a++ = *b; *b++ = tmp;
    }
}

/* Iterative heapsort / quicksort hybrid: O(N log N) guaranteed worst-case, O(1) stack */
void __cdecl qsort(void* base, size_t num, size_t size,
                   int (__cdecl *cmp)(const void*, const void*)) {
    unsigned char* arr = (unsigned char*)base;
    size_t start, end;
    if (num < 2 || size == 0) return;

    /* Build max-heap */
    start = num / 2;
    while (start > 0) {
        size_t root = --start;
        while (root * 2 + 1 < num) {
            size_t child = root * 2 + 1;
            size_t sw = root;
            if (cmp(arr + sw * size, arr + child * size) < 0) sw = child;
            if (child + 1 < num && cmp(arr + sw * size, arr + (child + 1) * size) < 0) sw = child + 1;
            if (sw == root) break;
            qsort_swap(arr + root * size, arr + sw * size, size);
            root = sw;
        }
    }
    /* Extract elements */
    end = num - 1;
    while (end > 0) {
        size_t root = 0;
        qsort_swap(arr, arr + end * size, size);
        end--;
        while (root * 2 + 1 <= end) {
            size_t child = root * 2 + 1;
            size_t sw = root;
            if (cmp(arr + sw * size, arr + child * size) < 0) sw = child;
            if (child + 1 <= end && cmp(arr + sw * size, arr + (child + 1) * size) < 0) sw = child + 1;
            if (sw == root) break;
            qsort_swap(arr + root * size, arr + sw * size, size);
            root = sw;
        }
    }
}

/* Stack probe helper for x86 /NODEFAULTLIB when a frame >= 4KB */
#if defined(_MSC_VER) && defined(_M_IX86)
__declspec(naked) void __cdecl _chkstk(void) {
    __asm {
        push ecx
        lea ecx, [esp + 4]
        sub ecx, eax
        sbb eax, eax
        not eax
        and ecx, eax
        mov eax, esp
        and eax, 0FFFFF000h
    probe_loop:
        cmp ecx, eax
        jnb probe_done
        sub eax, 1000h
        test dword ptr [eax], eax
        jmp probe_loop
    probe_done:
        mov eax, ecx
        pop ecx
        xchg eax, esp
        mov eax, dword ptr [eax]
        push eax
        ret
    }
}
#endif

/* =========================================================================
 * Custom XP Helper Wrappers
 * ========================================================================= */

void* xp_malloc(size_t sz) { return malloc(sz); }
void* xp_calloc(size_t n, size_t sz) { return calloc(n, sz); }
void* xp_realloc(void* p, size_t sz) { return realloc(p, sz); }
void  xp_free(void* p) { free(p); }

size_t xp_strlen(const char* s) { return s ? strlen(s) : 0; }
int    xp_strcmp(const char* a, const char* b) { return strcmp(a, b); }
int    xp_strncmp(const char* a, const char* b, size_t n) { return strncmp(a, b, n); }

static char ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}

int xp_stricmp(const char* a, const char* b) {
    while (*a && ascii_lower(*a) == ascii_lower(*b)) { a++; b++; }
    return (int)(unsigned char)ascii_lower(*a) - (int)(unsigned char)ascii_lower(*b);
}

int xp_strnicmp(const char* a, const char* b, size_t n) {
    while (n--) {
        unsigned char ca = (unsigned char)ascii_lower(*a++);
        unsigned char cb = (unsigned char)ascii_lower(*b++);
        if (ca != cb) return (int)ca - (int)cb;
        if (ca == 0) return 0;
    }
    return 0;
}

char* xp_strdup_n(const char* s, size_t n) {
    char* p = (char*)xp_malloc(n + 1);
    if (!p) return NULL;
    if (n > 0) memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

size_t xp_wcslen(const WCHAR* s) {
    const WCHAR* p = s;
    if (!s) return 0;
    while (*p) p++;
    return (size_t)(p - s);
}

WCHAR xp_towlower(WCHAR c) {
    if (c >= L'A' && c <= L'Z') return (WCHAR)(c + (L'a' - L'A'));
    return c;
}

int xp_wcscmp(const WCHAR* a, const WCHAR* b) {
    while (*a && (*a == *b)) { a++; b++; }
    return (int)*a - (int)*b;
}

int xp_wcsicmp(const WCHAR* a, const WCHAR* b) {
    while (*a && xp_towlower(*a) == xp_towlower(*b)) { a++; b++; }
    return (int)xp_towlower(*a) - (int)xp_towlower(*b);
}

int xp_wcsnicmp(const WCHAR* a, const WCHAR* b, size_t n) {
    while (n--) {
        WCHAR ca = xp_towlower(*a++);
        WCHAR cb = xp_towlower(*b++);
        if (ca != cb) return (int)ca - (int)cb;
        if (ca == 0) return 0;
    }
    return 0;
}

void xp_wcscpy_s(WCHAR* dst, size_t dst_cap, const WCHAR* src) {
    size_t i = 0;
    if (!dst || dst_cap == 0) return;
    if (src) {
        while (i + 1 < dst_cap && src[i]) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = 0;
}

void xp_wcscat_s(WCHAR* dst, size_t dst_cap, const WCHAR* src) {
    size_t len;
    if (!dst || !src || dst_cap == 0) return;
    len = xp_wcslen(dst);
    if (len >= dst_cap) return;
    xp_wcscpy_s(dst + len, dst_cap - len, src);
}

WCHAR* xp_wcsdup_n(const WCHAR* s, size_t n) {
    WCHAR* p = (WCHAR*)xp_malloc((n + 1) * sizeof(WCHAR));
    if (!p) return NULL;
    if (n > 0) memcpy(p, s, n * sizeof(WCHAR));
    p[n] = 0;
    return p;
}

int xp_int_to_wstr(int val, WCHAR* out, size_t cap) {
    WCHAR tmp[32];
    int neg = 0, pos = 0, i = 0;
    unsigned int u;
    if (!out || cap == 0) return 0;
    if (val < 0) {
        neg = 1;
        u = (unsigned int)(-(val + 1)) + 1u;
    } else {
        u = (unsigned int)val;
    }
    if (u == 0) {
        tmp[pos++] = L'0';
    } else {
        while (u > 0) {
            tmp[pos++] = (WCHAR)(L'0' + (u % 10u));
            u /= 10u;
        }
    }
    if (neg && (size_t)(i + 1) < cap) out[i++] = L'-';
    while (pos > 0 && (size_t)(i + 1) < cap) {
        out[i++] = tmp[--pos];
    }
    out[i] = 0;
    return i;
}

int xp_int_to_str(int val, char* out, size_t cap) {
    char tmp[32];
    int neg = 0, pos = 0, i = 0;
    unsigned int u;
    if (!out || cap == 0) return 0;
    if (val < 0) {
        neg = 1;
        u = (unsigned int)(-(val + 1)) + 1u;
    } else {
        u = (unsigned int)val;
    }
    if (u == 0) {
        tmp[pos++] = '0';
    } else {
        while (u > 0) {
            tmp[pos++] = (char)('0' + (u % 10u));
            u /= 10u;
        }
    }
    if (neg && (size_t)(i + 1) < cap) out[i++] = '-';
    while (pos > 0 && (size_t)(i + 1) < cap) {
        out[i++] = tmp[--pos];
    }
    out[i] = '\0';
    return i;
}

int xp_uint_to_str(unsigned int val, char* out, size_t cap) {
    char tmp[32];
    int pos = 0, i = 0;
    if (!out || cap == 0) return 0;
    if (val == 0) {
        tmp[pos++] = '0';
    } else {
        while (val > 0) {
            tmp[pos++] = (char)('0' + (val % 10u));
            val /= 10u;
        }
    }
    while (pos > 0 && (size_t)(i + 1) < cap) {
        out[i++] = tmp[--pos];
    }
    out[i] = '\0';
    return i;
}

/* =========================================================================
 * Pure Integer / Fixed-Point Math (Zero-CRT, IA-32 safe, no float/64-bit div)
 * ========================================================================= */

int xp_isqrt(int v) {
    unsigned int n, x, b;
    if (v <= 0) return 0;
    n = (unsigned int)v;
    x = 0;
    b = 1u << 30;
    while (b > n) b >>= 2;
    while (b != 0) {
        if (n >= x + b) {
            n -= x + b;
            x = (x >> 1) + b;
        } else {
            x >>= 1;
        }
        b >>= 2;
    }
    return (int)x;
}

/* Quarter-wave sine LUT (0..90 deg in 5-deg steps, Q12: 4096 = 1.0) */
static const uint16_t SIN_Q12_LUT[19] = {
       0,  357,  711, 1060, 1401, 1731, 2048, 2349, 2633, 2896,
    3138, 3355, 3547, 3712, 3849, 3956, 4034, 4080, 4096
};

int xp_sin_q12(int deg10) {
    int sign = 1;
    int idx, rem, a, b;
    deg10 %= 3600;
    if (deg10 < 0) deg10 += 3600;
    if (deg10 >= 1800) {
        deg10 -= 1800;
        sign = -1;
    }
    if (deg10 > 900) {
        deg10 = 1800 - deg10;
    }
    idx = deg10 / 50;
    rem = deg10 - idx * 50;
    if (idx >= 18) return sign * 4096;
    a = (int)SIN_Q12_LUT[idx];
    b = (int)SIN_Q12_LUT[idx + 1];
    return sign * (a + ((b - a) * rem + 25) / 50);
}

int xp_cos_q12(int deg10) {
    return xp_sin_q12(deg10 + 900);
}

int xp_atan2_deg10(int dy, int dx) {
    int ax = dx < 0 ? -dx : dx;
    int ay = dy < 0 ? -dy : dy;
    int ang;
    if (ax == 0 && ay == 0) return 0;
    if (ax >= ay) {
        int t = MulDiv(ay, 1024, ax);
        ang = MulDiv(t, 450 + MulDiv(156, 1024 - t, 1024), 1024);
    } else {
        int t = MulDiv(ax, 1024, ay);
        ang = 900 - MulDiv(t, 450 + MulDiv(156, 1024 - t, 1024), 1024);
    }
    if (dx < 0) ang = 1800 - ang;
    if (dy < 0) ang = -ang;
    return ang;
}

int xp_parse_fixed100(const char* s, size_t len, int* out_val, size_t* out_consumed) {
    size_t i = 0;
    int neg = 0, any = 0;
    int whole = 0, frac = 0, fdigits = 0;
    if (!s || len == 0) return 0;
    while (i < len && (s[i] == ' ' || s[i] == '\t')) i++;
    if (i < len && (s[i] == '-' || s[i] == '+')) {
        if (s[i] == '-') neg = 1;
        i++;
    }
    while (i < len && s[i] >= '0' && s[i] <= '9') {
        if (whole < 20000000) whole = whole * 10 + (s[i] - '0');
        any = 1;
        i++;
    }
    if (i < len && s[i] == '.') {
        i++;
        while (i < len && s[i] >= '0' && s[i] <= '9') {
            if (fdigits == 0) { frac += (s[i] - '0') * 10; fdigits = 1; }
            else if (fdigits == 1) { frac += (s[i] - '0'); fdigits = 2; }
            else if (fdigits == 2) { if (s[i] >= '5') frac++; fdigits = 3; }
            any = 1;
            i++;
        }
    }
    if (!any) return 0;
    /* Optional scientific notation e/E for SVG paths */
    if (i < len && (s[i] == 'e' || s[i] == 'E')) {
        size_t sv = i;
        int eneg = 0, ev = 0, eany = 0;
        i++;
        if (i < len && (s[i] == '-' || s[i] == '+')) { if (s[i] == '-') eneg = 1; i++; }
        while (i < len && s[i] >= '0' && s[i] <= '9') { ev = ev * 10 + (s[i] - '0'); eany = 1; i++; }
        if (!eany) {
            i = sv;
        } else {
            int val = whole * 100 + frac;
            int k;
            if (eneg) {
                for (k = 0; k < ev && val != 0; k++) val /= 10;
            } else {
                for (k = 0; k < ev && val < 200000000; k++) val *= 10;
            }
            if (out_val) *out_val = neg ? -val : val;
            if (out_consumed) *out_consumed = i;
            return 1;
        }
    }
    {
        int val = whole * 100 + frac;
        if (out_val) *out_val = neg ? -val : val;
        if (out_consumed) *out_consumed = i;
    }
    return 1;
}

/* Dynamic Byte Buffer */
void xp_buf_init(XpBuf* b) { b->data = NULL; b->len = 0; b->cap = 0; }
void xp_buf_free(XpBuf* b) { xp_free(b->data); b->data = NULL; b->len = 0; b->cap = 0; }

int xp_buf_reserve(XpBuf* b, size_t extra) {
    size_t need = b->len + extra + 1;
    if (need <= b->cap) return 1;
    {
        size_t ncap = b->cap ? b->cap * 2 : 256;
        char* nd;
        while (ncap < need) ncap *= 2;
        nd = (char*)xp_realloc(b->data, ncap);
        if (!nd) return 0;
        b->data = nd;
        b->cap = ncap;
    }
    return 1;
}

int xp_buf_append(XpBuf* b, const char* data, size_t len) {
    if (len == 0) return 1;
    if (!xp_buf_reserve(b, len)) return 0;
    memcpy(b->data + b->len, data, len);
    b->len += len;
    b->data[b->len] = '\0';
    return 1;
}

int xp_buf_append_str(XpBuf* b, const char* s) {
    return xp_buf_append(b, s, xp_strlen(s));
}

int xp_buf_append_ch(XpBuf* b, char c) {
    return xp_buf_append(b, &c, 1);
}

int xp_buf_append_int(XpBuf* b, int val) {
    char tmp[24];
    int n = xp_int_to_str(val, tmp, sizeof(tmp));
    return xp_buf_append(b, tmp, (size_t)n);
}

/* Dynamic Wide Buffer */
void xp_wbuf_init(XpWBuf* b) { b->data = NULL; b->len = 0; b->cap = 0; }
void xp_wbuf_free(XpWBuf* b) { xp_free(b->data); b->data = NULL; b->len = 0; b->cap = 0; }

int xp_wbuf_reserve(XpWBuf* b, size_t extra) {
    size_t need = b->len + extra + 1;
    if (need <= b->cap) return 1;
    {
        size_t ncap = b->cap ? b->cap * 2 : 256;
        WCHAR* nd;
        while (ncap < need) ncap *= 2;
        nd = (WCHAR*)xp_realloc(b->data, ncap * sizeof(WCHAR));
        if (!nd) return 0;
        b->data = nd;
        b->cap = ncap;
    }
    return 1;
}

int xp_wbuf_append(XpWBuf* b, const WCHAR* data, size_t len) {
    if (len == 0) return 1;
    if (!xp_wbuf_reserve(b, len)) return 0;
    memcpy(b->data + b->len, data, len * sizeof(WCHAR));
    b->len += len;
    b->data[b->len] = 0;
    return 1;
}

int xp_wbuf_append_str(XpWBuf* b, const WCHAR* s) {
    return xp_wbuf_append(b, s, xp_wcslen(s));
}

int xp_wbuf_append_ch(XpWBuf* b, WCHAR c) {
    return xp_wbuf_append(b, &c, 1);
}

int xp_wbuf_append_utf8(XpWBuf* b, const char* utf8, size_t len) {
    const unsigned char* s = (const unsigned char*)utf8;
    size_t i = 0;
    WCHAR* dst;
    int wlen;
    if (len == 0) return 1;
    /* Fast single-pass ASCII path: avoids 2x MultiByteToWideChar syscalls for ASCII tokens/prefix */
    if (!xp_wbuf_reserve(b, len)) return 0;
    dst = b->data + b->len;
    while (i < len) {
        unsigned char c = s[i];
        if (c >= 0x80u) break;
        dst[i] = (WCHAR)c;
        i++;
    }
    b->len += i;
    if (i == len) {
        b->data[b->len] = 0;
        return 1;
    }
    wlen = MultiByteToWideChar(CP_UTF8, 0, utf8 + i, (int)(len - i), NULL, 0);
    if (wlen <= 0) {
        b->data[b->len] = 0;
        return 1;
    }
    if (!xp_wbuf_reserve(b, (size_t)wlen)) return 0;
    MultiByteToWideChar(CP_UTF8, 0, utf8 + i, (int)(len - i), b->data + b->len, wlen);
    b->len += (size_t)wlen;
    b->data[b->len] = 0;
    return 1;
}

int xp_wbuf_append_codepoint(XpWBuf* b, unsigned int cp) {
    if (cp == 0 || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
        return xp_wbuf_append_ch(b, 0xFFFD);
    }
    if (cp <= 0xFFFFu) {
        return xp_wbuf_append_ch(b, (WCHAR)cp);
    }
    cp -= 0x10000u;
    if (!xp_wbuf_append_ch(b, (WCHAR)(0xD800u + (cp >> 10)))) return 0;
    return xp_wbuf_append_ch(b, (WCHAR)(0xDC00u + (cp & 0x3FFu)));
}

/* UTF-8 <-> UTF-16 */
WCHAR* xp_utf8_to_wide(const char* s, size_t len, size_t* out_len) {
    int wlen;
    WCHAR* buf;
    if (!s || len == 0) {
        buf = (WCHAR*)xp_calloc(1, sizeof(WCHAR));
        if (out_len) *out_len = 0;
        return buf;
    }
    wlen = MultiByteToWideChar(CP_UTF8, 0, s, (int)len, NULL, 0);
    if (wlen <= 0) {
        buf = (WCHAR*)xp_calloc(1, sizeof(WCHAR));
        if (out_len) *out_len = 0;
        return buf;
    }
    buf = (WCHAR*)xp_malloc(((size_t)wlen + 1) * sizeof(WCHAR));
    if (!buf) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, s, (int)len, buf, wlen);
    buf[wlen] = 0;
    if (out_len) *out_len = (size_t)wlen;
    return buf;
}

char* xp_wide_to_utf8(const WCHAR* s, size_t len, size_t* out_len) {
    int ulen;
    char* buf;
    if (!s || len == 0) {
        buf = (char*)xp_calloc(1, 1);
        if (out_len) *out_len = 0;
        return buf;
    }
    ulen = WideCharToMultiByte(CP_UTF8, 0, s, (int)len, NULL, 0, NULL, NULL);
    if (ulen <= 0) {
        buf = (char*)xp_calloc(1, 1);
        if (out_len) *out_len = 0;
        return buf;
    }
    buf = (char*)xp_malloc((size_t)ulen + 1);
    if (!buf) return NULL;
    WideCharToMultiByte(CP_UTF8, 0, s, (int)len, buf, ulen, NULL, NULL);
    buf[ulen] = '\0';
    if (out_len) *out_len = (size_t)ulen;
    return buf;
}

static int is_valid_utf8(const unsigned char* s, size_t len) {
    size_t i = 0;
    while (i < len) {
        unsigned char c = s[i];
        if (c < 0x80) {
            i++;
        } else if ((c & 0xE0) == 0xC0) {
            if (i + 1 >= len || (s[i + 1] & 0xC0) != 0x80 || c < 0xC2) return 0;
            i += 2;
        } else if ((c & 0xF0) == 0xE0) {
            if (i + 2 >= len || (s[i + 1] & 0xC0) != 0x80 || (s[i + 2] & 0xC0) != 0x80) return 0;
            if (c == 0xE0 && s[i + 1] < 0xA0) return 0;
            if (c == 0xED && s[i + 1] >= 0xA0) return 0;
            i += 3;
        } else if ((c & 0xF8) == 0xF0) {
            if (i + 3 >= len || (s[i + 1] & 0xC0) != 0x80 ||
                (s[i + 2] & 0xC0) != 0x80 || (s[i + 3] & 0xC0) != 0x80) return 0;
            if (c == 0xF0 && s[i + 1] < 0x90) return 0;
            if (c > 0xF4 || (c == 0xF4 && s[i + 1] >= 0x90)) return 0;
            i += 4;
        } else {
            return 0;
        }
    }
    return 1;
}

char* xp_read_file_as_utf8(const WCHAR* path, size_t* out_len, XpEncoding* out_enc) {
    HANDLE hf;
    DWORD sz_lo, sz_hi = 0, nread = 0;
    unsigned char* raw;
    char* utf8 = NULL;
    size_t ulen = 0;
    XpEncoding enc = XP_ENC_UTF8;

    hf = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                     NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return NULL;

    sz_lo = GetFileSize(hf, &sz_hi);
    if (sz_lo == INVALID_FILE_SIZE && GetLastError() != NO_ERROR) {
        CloseHandle(hf);
        return NULL;
    }
    /* Cap at 64 MB for safety on 32-bit XP */
    if (sz_hi > 0 || sz_lo > 64 * 1024 * 1024) {
        CloseHandle(hf);
        return NULL;
    }

    raw = (unsigned char*)xp_malloc((size_t)sz_lo + 4);
    if (!raw) {
        CloseHandle(hf);
        return NULL;
    }
    if (sz_lo > 0) {
        if (!ReadFile(hf, raw, sz_lo, &nread, NULL)) {
            xp_free(raw);
            CloseHandle(hf);
            return NULL;
        }
    }
    CloseHandle(hf);
    raw[nread] = 0;
    raw[nread + 1] = 0;

    if (nread >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) {
        enc = XP_ENC_UTF8_BOM;
        ulen = (size_t)(nread - 3);
        utf8 = xp_strdup_n((const char*)(raw + 3), ulen);
        xp_free(raw);
    } else if (nread >= 2 && raw[0] == 0xFF && raw[1] == 0xFE) {
        enc = XP_ENC_UTF16_LE;
        utf8 = xp_wide_to_utf8((const WCHAR*)(raw + 2), (size_t)(nread - 2) / 2, &ulen);
        xp_free(raw);
    } else if (nread >= 2 && raw[0] == 0xFE && raw[1] == 0xFF) {
        size_t wcnt = (size_t)(nread - 2) / 2;
        size_t i;
        WCHAR* wb = (WCHAR*)xp_malloc((wcnt + 1) * sizeof(WCHAR));
        enc = XP_ENC_UTF16_BE;
        if (wb) {
            for (i = 0; i < wcnt; i++) {
                wb[i] = (WCHAR)(((unsigned int)raw[2 + i * 2] << 8) | raw[2 + i * 2 + 1]);
            }
            wb[wcnt] = 0;
            utf8 = xp_wide_to_utf8(wb, wcnt, &ulen);
            xp_free(wb);
        }
        xp_free(raw);
    } else if (is_valid_utf8(raw, nread)) {
        enc = XP_ENC_UTF8;
        ulen = (size_t)nread;
        utf8 = (char*)raw; /* reuse buffer directly! */
    } else {
        /* Fallback to system ANSI codepage (e.g. GBK 936 on Chinese XP!) */
        int wlen = MultiByteToWideChar(CP_ACP, 0, (const char*)raw, (int)nread, NULL, 0);
        enc = XP_ENC_ANSI;
        if (wlen > 0) {
            WCHAR* wb = (WCHAR*)xp_malloc(((size_t)wlen + 1) * sizeof(WCHAR));
            if (wb) {
                MultiByteToWideChar(CP_ACP, 0, (const char*)raw, (int)nread, wb, wlen);
                wb[wlen] = 0;
                utf8 = xp_wide_to_utf8(wb, (size_t)wlen, &ulen);
                xp_free(wb);
            }
        } else {
            utf8 = xp_strdup_n("", 0);
            ulen = 0;
        }
        xp_free(raw);
    }

    if (out_len) *out_len = ulen;
    if (out_enc) *out_enc = enc;
    return utf8;
}

int xp_detect_crlf(const char* utf8, size_t len) {
    size_t i, crlf = 0, lf = 0;
    if (!utf8 || len == 0) return 0;
    for (i = 0; i < len && (crlf + lf) < 64; i++) {
        if (utf8[i] == '\n') {
            if (i > 0 && utf8[i - 1] == '\r') crlf++;
            else lf++;
        }
    }
    return (crlf > lf) ? 1 : 0;
}

int xp_write_file_bytes(const WCHAR* path, const void* data, size_t len) {
    HANDLE hf;
    DWORD written = 0;
    hf = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return 0;
    if (len > 0) {
        if (!WriteFile(hf, data, (DWORD)len, &written, NULL) || written != (DWORD)len) {
            CloseHandle(hf);
            return 0;
        }
    }
    FlushFileBuffers(hf);
    CloseHandle(hf);
    return 1;
}

int xp_write_file_atomic(const WCHAR* path, const void* data, size_t len) {
    WCHAR tmp[MAX_PATH + 32];
    size_t plen;
    HANDLE hf;
    DWORD written = 0;
    if (!path || !path[0]) return 0;
    plen = xp_wcslen(path);
    if (plen + 16 >= MAX_PATH + 32) {
        return xp_write_file_bytes(path, data, len);
    }
    xp_wcscpy_s(tmp, MAX_PATH + 32, path);
    xp_wcscat_s(tmp, MAX_PATH + 32, L".shinkou_tmp");

    hf = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) {
        return xp_write_file_bytes(path, data, len);
    }
    if (len > 0) {
        if (!WriteFile(hf, data, (DWORD)len, &written, NULL) || written != (DWORD)len) {
            CloseHandle(hf);
            DeleteFileW(tmp);
            return 0;
        }
    }
    if (!FlushFileBuffers(hf)) {
        /* Some virtual/network FS ignore FlushFileBuffers; still proceed if write succeeded */
    }
    CloseHandle(hf);

    if (MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        return 1;
    }
    if (MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING)) {
        return 1;
    }
    /* Cleanup temporary file; try direct write only if target does not exist or move failed */
    DeleteFileW(tmp);
    return xp_write_file_bytes(path, data, len);
}

int xp_write_file_encoded(const WCHAR* path, const char* utf8, size_t len, XpEncoding enc, int use_crlf) {
    XpBuf norm;
    const char* src = utf8 ? utf8 : "";
    size_t slen = utf8 ? len : 0;
    int ok = 0;

    xp_buf_init(&norm);
    if (use_crlf) {
        size_t i;
        xp_buf_reserve(&norm, slen + slen / 16 + 16);
        for (i = 0; i < slen; i++) {
            if (src[i] == '\n' && (i == 0 || src[i - 1] != '\r')) {
                if (!xp_buf_append_ch(&norm, '\r')) { xp_buf_free(&norm); return 0; }
            }
            if (!xp_buf_append_ch(&norm, src[i])) { xp_buf_free(&norm); return 0; }
        }
        src  = norm.data ? norm.data : "";
        slen = norm.len;
    }

    if (enc == XP_ENC_UTF8) {
        ok = xp_write_file_atomic(path, src, slen);
    } else if (enc == XP_ENC_UTF8_BOM) {
        XpBuf out;
        xp_buf_init(&out);
        if (xp_buf_reserve(&out, slen + 3)) {
            static const char bom[3] = { (char)0xEF, (char)0xBB, (char)0xBF };
            xp_buf_append(&out, bom, 3);
            xp_buf_append(&out, src, slen);
            ok = xp_write_file_atomic(path, out.data, out.len);
        }
        xp_buf_free(&out);
    } else if (enc == XP_ENC_UTF16_LE || enc == XP_ENC_UTF16_BE) {
        size_t wlen = 0;
        WCHAR* wb = xp_utf8_to_wide(src, slen, &wlen);
        if (wb) {
            unsigned char* raw = (unsigned char*)xp_malloc(2 + wlen * 2);
            if (raw) {
                size_t i;
                if (enc == XP_ENC_UTF16_LE) {
                    raw[0] = 0xFF; raw[1] = 0xFE;
                    if (wlen > 0) memcpy(raw + 2, wb, wlen * 2);
                } else {
                    raw[0] = 0xFE; raw[1] = 0xFF;
                    for (i = 0; i < wlen; i++) {
                        raw[2 + i * 2]     = (unsigned char)(wb[i] >> 8);
                        raw[2 + i * 2 + 1] = (unsigned char)(wb[i] & 0xFF);
                    }
                }
                ok = xp_write_file_atomic(path, raw, 2 + wlen * 2);
                xp_free(raw);
            }
            xp_free(wb);
        }
    } else if (enc == XP_ENC_ANSI) {
        size_t wlen = 0;
        WCHAR* wb = xp_utf8_to_wide(src, slen, &wlen);
        if (wb) {
            int alen = (wlen > 0) ? WideCharToMultiByte(CP_ACP, 0, wb, (int)wlen, NULL, 0, NULL, NULL) : 0;
            if (alen <= 0) {
                ok = xp_write_file_atomic(path, "", 0);
            } else {
                char* ab = (char*)xp_malloc((size_t)alen);
                if (ab) {
                    WideCharToMultiByte(CP_ACP, 0, wb, (int)wlen, ab, alen, NULL, NULL);
                    ok = xp_write_file_atomic(path, ab, (size_t)alen);
                    xp_free(ab);
                }
            }
            xp_free(wb);
        }
    } else {
        ok = xp_write_file_atomic(path, src, slen);
    }

    xp_buf_free(&norm);
    return ok;
}

const WCHAR* xp_encoding_name(XpEncoding enc) {
    switch (enc) {
        case XP_ENC_UTF8:     return L"UTF-8";
        case XP_ENC_UTF8_BOM: return L"UTF-8 BOM";
        case XP_ENC_UTF16_LE: return L"UTF-16 LE";
        case XP_ENC_UTF16_BE: return L"UTF-16 BE";
        case XP_ENC_ANSI:     return L"ANSI/GBK";
    }
    return L"UTF-8";
}

/* Timers */
DWORD xp_tick_ms(void) {
    return GetTickCount();
}

static LARGE_INTEGER g_perf_freq = { 0 };

void xp_perf_start(LARGE_INTEGER* t) {
    if (g_perf_freq.QuadPart == 0) {
        QueryPerformanceFrequency(&g_perf_freq);
    }
    QueryPerformanceCounter(t);
}

int xp_perf_elapsed_us(const LARGE_INTEGER* start) {
    LARGE_INTEGER now;
    ULONGLONG freq, diff;
    if (g_perf_freq.QuadPart <= 0) return 0;
    QueryPerformanceCounter(&now);
    if (now.QuadPart <= start->QuadPart) return 0;
    freq = (ULONGLONG)g_perf_freq.QuadPart;
    diff = (ULONGLONG)(now.QuadPart - start->QuadPart);
    while (freq > 0x3FFFFFFFu || diff > 0x3FFFFFFFu) {
        freq >>= 1;
        diff >>= 1;
    }
    if (freq == 0) return 0;
    return MulDiv((int)diff, 1000000, (int)freq);
}

/* =========================================================================
 * Dynamic Modern Windows API Loaders (100% XP Safe Import Table!)
 * ========================================================================= */

typedef BOOL (WINAPI *PFN_SetProcessDpiAwarenessContext)(HANDLE);
typedef HRESULT (WINAPI *PFN_SetProcessDpiAwareness)(int);
typedef BOOL (WINAPI *PFN_SetProcessDPIAware)(void);
typedef UINT (WINAPI *PFN_GetDpiForWindow)(HWND);
typedef HRESULT (WINAPI *PFN_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
typedef BOOL (WINAPI *PFN_AlphaBlend)(HDC, int, int, int, int, HDC, int, int, int, int, BLENDFUNCTION);

static PFN_GetDpiForWindow g_pfnGetDpiForWindow = NULL;
static PFN_AlphaBlend      g_pfnAlphaBlend = NULL;
static HMODULE             g_hMsimg32 = NULL;
static HDC                 g_alpha_dc = NULL;
static HBITMAP             g_alpha_bmp = NULL;
static HGDIOBJ             g_alpha_old = NULL;
static unsigned char*      g_alpha_bits = NULL;

void xp_init_dpi_awareness(void) {
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    if (hUser32) {
        PFN_SetProcessDpiAwarenessContext pfnCtx =
            (PFN_SetProcessDpiAwarenessContext)GetProcAddress(hUser32, "SetProcessDpiAwarenessContext");
        g_pfnGetDpiForWindow =
            (PFN_GetDpiForWindow)GetProcAddress(hUser32, "GetDpiForWindow");
        if (pfnCtx) {
            /* DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = (HANDLE)-4 */
            if (pfnCtx((HANDLE)(INT_PTR)-4)) return;
            /* DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE = (HANDLE)-3 */
            if (pfnCtx((HANDLE)(INT_PTR)-3)) return;
        }
    }
    {
        HMODULE hShcore = LoadLibraryW(L"shcore.dll");
        if (hShcore) {
            PFN_SetProcessDpiAwareness pfnSh =
                (PFN_SetProcessDpiAwareness)GetProcAddress(hShcore, "SetProcessDpiAwareness");
            int ok = 0;
            if (pfnSh && SUCCEEDED(pfnSh(2))) ok = 1; /* PROCESS_PER_MONITOR_DPI_AWARE */
            FreeLibrary(hShcore);
            if (ok) return;
        }
    }
    if (hUser32) {
        PFN_SetProcessDPIAware pfnVista =
            (PFN_SetProcessDPIAware)GetProcAddress(hUser32, "SetProcessDPIAware");
        if (pfnVista) pfnVista();
    }
}

int xp_get_window_dpi(HWND hwnd) {
    if (g_pfnGetDpiForWindow && hwnd) {
        UINT dpi = g_pfnGetDpiForWindow(hwnd);
        if (dpi >= 72 && dpi <= 480) return (int)dpi;
    }
    {
        HDC hdc = GetDC(hwnd);
        int dpi = 96;
        if (hdc) {
            dpi = GetDeviceCaps(hdc, LOGPIXELSY);
            ReleaseDC(hwnd, hdc);
        }
        return (dpi >= 72 && dpi <= 480) ? dpi : 96;
    }
}

void xp_set_dark_titlebar(HWND hwnd, BOOL dark) {
    HMODULE hDwm = LoadLibraryW(L"dwmapi.dll");
    if (hDwm) {
        PFN_DwmSetWindowAttribute pfn =
            (PFN_DwmSetWindowAttribute)GetProcAddress(hDwm, "DwmSetWindowAttribute");
        if (pfn) {
            BOOL val = dark ? TRUE : FALSE;
            /* Attribute 20 = Win10 2004+/Win11, Attribute 19 = Win10 1903-1909 */
            if (FAILED(pfn(hwnd, 20, &val, sizeof(val)))) {
                pfn(hwnd, 19, &val, sizeof(val));
            }
        }
        FreeLibrary(hDwm);
    }
}

typedef HRESULT (WINAPI *PFN_DwmFlush)(void);
typedef HRESULT (WINAPI *PFN_DwmIsCompositionEnabled)(BOOL*);

static HMODULE                   g_hDwmFlush = NULL;
static int                       g_dwm_inited = 0;
static PFN_DwmFlush              g_pfn_dwm_flush = NULL;
static PFN_DwmIsCompositionEnabled g_pfn_dwm_enabled = NULL;

int xp_dwm_flush(void) {
    if (!g_dwm_inited) {
        g_hDwmFlush = LoadLibraryW(L"dwmapi.dll");
        g_dwm_inited = 1;
        if (g_hDwmFlush) {
            g_pfn_dwm_flush   = (PFN_DwmFlush)GetProcAddress(g_hDwmFlush, "DwmFlush");
            g_pfn_dwm_enabled = (PFN_DwmIsCompositionEnabled)GetProcAddress(g_hDwmFlush, "DwmIsCompositionEnabled");
        }
    }
    if (g_pfn_dwm_flush) {
        BOOL enabled = TRUE;
        if (g_pfn_dwm_enabled && FAILED(g_pfn_dwm_enabled(&enabled))) enabled = FALSE;
        if (enabled && SUCCEEDED(g_pfn_dwm_flush())) return 1;
    }
    return 0;
}

typedef HRESULT (WINAPI *PFN_SetWindowTheme)(HWND, LPCWSTR, LPCWSTR);

void xp_set_control_dark_theme(HWND hwnd, BOOL dark) {
    HMODULE hUx;
    if (!hwnd) return;
    hUx = LoadLibraryW(L"uxtheme.dll");
    if (hUx) {
        PFN_SetWindowTheme pfn = (PFN_SetWindowTheme)GetProcAddress(hUx, "SetWindowTheme");
        if (pfn) {
            pfn(hwnd, dark ? L"DarkMode_Explorer" : L"Explorer", NULL);
        }
        FreeLibrary(hUx);
    }
}

BOOL xp_alpha_fill_rect(HDC hdc, const RECT* rc, COLORREF color, BYTE alpha) {
    int w = rc->right - rc->left;
    int h = rc->bottom - rc->top;
    if (w <= 0 || h <= 0) return TRUE;
    if (!g_hMsimg32) {
        g_hMsimg32 = LoadLibraryW(L"msimg32.dll");
        if (g_hMsimg32) {
            g_pfnAlphaBlend = (PFN_AlphaBlend)GetProcAddress(g_hMsimg32, "AlphaBlend");
        }
    }
    if (g_pfnAlphaBlend) {
        if (!g_alpha_dc) {
            HDC mem = CreateCompatibleDC(hdc);
            if (mem) {
                BITMAPINFO bmi;
                void* bits = NULL;
                HBITMAP bmp;
                memset(&bmi, 0, sizeof(bmi));
                bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
                bmi.bmiHeader.biWidth       = 1;
                bmi.bmiHeader.biHeight      = 1;
                bmi.bmiHeader.biPlanes      = 1;
                bmi.bmiHeader.biBitCount    = 32;
                bmi.bmiHeader.biCompression = BI_RGB;
                bmp = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
                if (bmp && bits) {
                    g_alpha_dc   = mem;
                    g_alpha_bmp  = bmp;
                    g_alpha_old  = SelectObject(mem, bmp);
                    g_alpha_bits = (unsigned char*)bits;
                } else {
                    if (bmp) DeleteObject(bmp);
                    DeleteDC(mem);
                }
            }
        }
        if (g_alpha_dc && g_alpha_bits) {
            BLENDFUNCTION bf;
            g_alpha_bits[0] = GetBValue(color);
            g_alpha_bits[1] = GetGValue(color);
            g_alpha_bits[2] = GetRValue(color);
            g_alpha_bits[3] = 255;
            bf.BlendOp = AC_SRC_OVER;
            bf.BlendFlags = 0;
            bf.SourceConstantAlpha = alpha;
            bf.AlphaFormat = 0;
            g_pfnAlphaBlend(hdc, rc->left, rc->top, w, h, g_alpha_dc, 0, 0, 1, 1, bf);
            return TRUE;
        }
    }
    /* Pure GDI fallback if msimg32 unavailable */
    SetBkColor(hdc, color);
    ExtTextOutW(hdc, 0, 0, ETO_OPAQUE, rc, NULL, 0, NULL);
    return TRUE;
}

BOOL xp_alpha_blit_premul(HDC dst, int dx, int dy, int w, int h, HDC src, int sx, int sy) {
    if (w <= 0 || h <= 0) return TRUE;
    if (!g_hMsimg32) {
        g_hMsimg32 = LoadLibraryW(L"msimg32.dll");
        if (g_hMsimg32) {
            g_pfnAlphaBlend = (PFN_AlphaBlend)GetProcAddress(g_hMsimg32, "AlphaBlend");
        }
    }
    if (g_pfnAlphaBlend) {
        BLENDFUNCTION bf;
        bf.BlendOp = AC_SRC_OVER;
        bf.BlendFlags = 0;
        bf.SourceConstantAlpha = 255;
        bf.AlphaFormat = AC_SRC_ALPHA;
        return g_pfnAlphaBlend(dst, dx, dy, w, h, src, sx, sy, w, h, bf);
    }
    return FALSE;
}

/* =========================================================================
 * Dynamic GDI+ Image Loader (PNG/JPEG/GIF/BMP/TIFF on XP through Win11)
 * ========================================================================= */

typedef struct XpGdiplusStartupInput {
    UINT32 GdiplusVersion;
    void*  DebugEventCallback;
    BOOL   SuppressBackgroundThread;
    BOOL   SuppressExternalCodecs;
} XpGdiplusStartupInput;

typedef int (WINAPI *PFN_GdiplusStartup)(ULONG_PTR*, const XpGdiplusStartupInput*, void*);
typedef void (WINAPI *PFN_GdiplusShutdown)(ULONG_PTR);
typedef struct XpGuid {
    uint32_t d1;
    uint16_t d2;
    uint16_t d3;
    uint8_t  d4[8];
} XpGuid;

typedef int (WINAPI *PFN_GdipCreateBitmapFromFile)(const WCHAR*, void**);
typedef int (WINAPI *PFN_GdipCreateHBITMAPFromBitmap)(void*, HBITMAP*, DWORD);
typedef int (WINAPI *PFN_GdipCreateBitmapFromHBITMAP)(HBITMAP, HPALETTE, void**);
typedef int (WINAPI *PFN_GdipSaveImageToFile)(void*, const WCHAR*, const XpGuid*, const void*);
typedef int (WINAPI *PFN_GdipGetImageWidth)(void*, UINT*);
typedef int (WINAPI *PFN_GdipGetImageHeight)(void*, UINT*);
typedef int (WINAPI *PFN_GdipDisposeImage)(void*);

static HMODULE                         g_hGdip = NULL;
static ULONG_PTR                       g_gdipToken = 0;
static PFN_GdiplusShutdown             g_pfnGdipShutdown = NULL;
static PFN_GdipCreateBitmapFromFile    g_pfnGdipFromFile = NULL;
static PFN_GdipCreateHBITMAPFromBitmap g_pfnGdipToHBitmap = NULL;
static PFN_GdipCreateBitmapFromHBITMAP g_pfnGdipFromHBitmap = NULL;
static PFN_GdipSaveImageToFile         g_pfnGdipSaveFile = NULL;
static PFN_GdipGetImageWidth           g_pfnGdipWidth = NULL;
static PFN_GdipGetImageHeight          g_pfnGdipHeight = NULL;
static PFN_GdipDisposeImage            g_pfnGdipDispose = NULL;

void xp_img_init(void) {
    PFN_GdiplusStartup pfnStart;
    XpGdiplusStartupInput in;
    if (g_hGdip) return;
    g_hGdip = LoadLibraryW(L"gdiplus.dll");
    if (!g_hGdip) {
        /* Windows XP stores gdiplus.dll in %SystemRoot%\WinSxS\x86_Microsoft.Windows.GdiPlus_* */
        WCHAR win_dir[MAX_PATH];
        UINT n = GetWindowsDirectoryW(win_dir, MAX_PATH);
        if (n > 0 && n < MAX_PATH - 64) {
            WCHAR pat[MAX_PATH];
            WIN32_FIND_DATAW fd;
            HANDLE hf;
            xp_wcscpy_s(pat, MAX_PATH, win_dir);
            xp_wcscat_s(pat, MAX_PATH, L"\\WinSxS\\x86_Microsoft.Windows.GdiPlus_*");
            hf = FindFirstFileW(pat, &fd);
            if (hf != INVALID_HANDLE_VALUE) {
                do {
                    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                        WCHAR full[MAX_PATH];
                        xp_wcscpy_s(full, MAX_PATH, win_dir);
                        xp_wcscat_s(full, MAX_PATH, L"\\WinSxS\\");
                        xp_wcscat_s(full, MAX_PATH, fd.cFileName);
                        xp_wcscat_s(full, MAX_PATH, L"\\gdiplus.dll");
                        g_hGdip = LoadLibraryW(full);
                        if (g_hGdip) break;
                    }
                } while (FindNextFileW(hf, &fd));
                FindClose(hf);
            }
        }
    }
    if (!g_hGdip) return;
    pfnStart          = (PFN_GdiplusStartup)GetProcAddress(g_hGdip, "GdiplusStartup");
    g_pfnGdipShutdown = (PFN_GdiplusShutdown)GetProcAddress(g_hGdip, "GdiplusShutdown");
    g_pfnGdipFromFile    = (PFN_GdipCreateBitmapFromFile)GetProcAddress(g_hGdip, "GdipCreateBitmapFromFile");
    g_pfnGdipToHBitmap   = (PFN_GdipCreateHBITMAPFromBitmap)GetProcAddress(g_hGdip, "GdipCreateHBITMAPFromBitmap");
    g_pfnGdipFromHBitmap = (PFN_GdipCreateBitmapFromHBITMAP)GetProcAddress(g_hGdip, "GdipCreateBitmapFromHBITMAP");
    g_pfnGdipSaveFile    = (PFN_GdipSaveImageToFile)GetProcAddress(g_hGdip, "GdipSaveImageToFile");
    g_pfnGdipWidth       = (PFN_GdipGetImageWidth)GetProcAddress(g_hGdip, "GdipGetImageWidth");
    g_pfnGdipHeight      = (PFN_GdipGetImageHeight)GetProcAddress(g_hGdip, "GdipGetImageHeight");
    g_pfnGdipDispose     = (PFN_GdipDisposeImage)GetProcAddress(g_hGdip, "GdipDisposeImage");
    if (!pfnStart || !g_pfnGdipFromFile || !g_pfnGdipToHBitmap ||
        !g_pfnGdipWidth || !g_pfnGdipHeight || !g_pfnGdipDispose) {
        FreeLibrary(g_hGdip);
        g_hGdip = NULL;
        return;
    }
    memset(&in, 0, sizeof(in));
    in.GdiplusVersion = 1;
    if (pfnStart(&g_gdipToken, &in, NULL) != 0) {
        FreeLibrary(g_hGdip);
        g_hGdip = NULL;
        g_gdipToken = 0;
    }
}

void xp_img_shutdown(void) {
    if (g_hGdip) {
        if (g_gdipToken && g_pfnGdipShutdown) {
            g_pfnGdipShutdown(g_gdipToken);
        }
        FreeLibrary(g_hGdip);
        g_hGdip = NULL;
        g_gdipToken = 0;
    }
    if (g_alpha_dc) {
        if (g_alpha_old) SelectObject(g_alpha_dc, g_alpha_old);
        if (g_alpha_bmp) DeleteObject(g_alpha_bmp);
        DeleteDC(g_alpha_dc);
        g_alpha_dc = NULL;
        g_alpha_bmp = NULL;
        g_alpha_old = NULL;
        g_alpha_bits = NULL;
    }
    if (g_hMsimg32) {
        FreeLibrary(g_hMsimg32);
        g_hMsimg32 = NULL;
        g_pfnAlphaBlend = NULL;
    }
    if (g_hDwmFlush) {
        FreeLibrary(g_hDwmFlush);
        g_hDwmFlush = NULL;
        g_pfn_dwm_flush = NULL;
        g_pfn_dwm_enabled = NULL;
        g_dwm_inited = 0;
    }
}

/* Fast header-only image dimension probe (zero pixel decode, zero HBITMAP!) */
int xp_img_probe_size(const WCHAR* path, int* out_w, int* out_h) {
    HANDLE hf;
    unsigned char hdr[64];
    DWORD got = 0;
    size_t plen;
    int w = 0, h = 0;

    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!path || !path[0]) return 0;

    plen = xp_wcslen(path);
    if (plen >= 4 && xp_wcsicmp(path + plen - 4, L".svg") == 0) {
        return svg_probe_file_size(path, out_w, out_h);
    }

    hf = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                     NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf != INVALID_HANDLE_VALUE) {
        if (ReadFile(hf, hdr, sizeof(hdr), &got, NULL) && got >= 10) {
            /* PNG: 89 50 4E 47 0D 0A 1A 0A, IHDR width@16, height@20 (big-endian) */
            if (got >= 24 && hdr[0] == 0x89 && hdr[1] == 0x50 && hdr[2] == 0x4E && hdr[3] == 0x47 &&
                hdr[4] == 0x0D && hdr[5] == 0x0A && hdr[6] == 0x1A && hdr[7] == 0x0A) {
                w = ((int)hdr[16] << 24) | ((int)hdr[17] << 16) | ((int)hdr[18] << 8) | (int)hdr[19];
                h = ((int)hdr[20] << 24) | ((int)hdr[21] << 16) | ((int)hdr[22] << 8) | (int)hdr[23];
            }
            /* GIF: GIF87a / GIF89a, width@6, height@8 (little-endian) */
            else if (got >= 10 && hdr[0] == 'G' && hdr[1] == 'I' && hdr[2] == 'F' && hdr[3] == '8') {
                w = (int)hdr[6] | ((int)hdr[7] << 8);
                h = (int)hdr[8] | ((int)hdr[9] << 8);
            }
            /* BMP: 'B','M', BITMAPINFOHEADER width@18, height@22 (LE) */
            else if (got >= 26 && hdr[0] == 'B' && hdr[1] == 'M') {
                int dib_sz = (int)hdr[14] | ((int)hdr[15] << 8) | ((int)hdr[16] << 16) | ((int)hdr[17] << 24);
                if (dib_sz >= 40) {
                    w = (int)hdr[18] | ((int)hdr[19] << 8) | ((int)hdr[20] << 16) | ((int)hdr[21] << 24);
                    h = (int)hdr[22] | ((int)hdr[23] << 8) | ((int)hdr[24] << 16) | ((int)hdr[25] << 24);
                    if (h < 0) h = -h;
                } else if (dib_sz == 12 && got >= 22) {
                    w = (int)hdr[18] | ((int)hdr[19] << 8);
                    h = (int)hdr[20] | ((int)hdr[21] << 8);
                }
            }
            /* JPEG: FF D8 -> scan markers cleanly using file seeks */
            else if (hdr[0] == 0xFF && hdr[1] == 0xD8) {
                DWORD fpos = 2;
                int guard = 0;
                while (guard++ < 128) {
                    unsigned char mk[9];
                    DWORD rg = 0;
                    int seg_len;
                    unsigned char m;
                    if (SetFilePointer(hf, (LONG)fpos, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER) break;
                    if (!ReadFile(hf, mk, 4, &rg, NULL) || rg < 4) break;
                    /* Skip fill 0xFF bytes */
                    if (mk[0] != 0xFF) break;
                    if (mk[1] == 0xFF) { fpos++; continue; }
                    m = mk[1];
                    if (m == 0xD9 || m == 0xDA) break; /* EOI or SOS */
                    if (m == 0x01 || (m >= 0xD0 && m <= 0xD7)) { fpos += 2; continue; }
                    seg_len = ((int)mk[2] << 8) | (int)mk[3];
                    if (seg_len < 2) break;
                    /* SOF0..SOF3, SOF5..SOF7, SOF9..SOF11, SOF13..SOF15 */
                    if ((m >= 0xC0 && m <= 0xC3) || (m >= 0xC5 && m <= 0xC7) ||
                        (m >= 0xC9 && m <= 0xCB) || (m >= 0xCD && m <= 0xCF)) {
                        if (ReadFile(hf, mk + 4, 5, &rg, NULL) && rg == 5) {
                            h = ((int)mk[5] << 8) | (int)mk[6];
                            w = ((int)mk[7] << 8) | (int)mk[8];
                        }
                        break;
                    }
                    fpos += (DWORD)(2 + seg_len);
                }
            }
        }
        CloseHandle(hf);
    }

    if (w > 0 && h > 0 && w <= 8192 && h <= 8192) {
        if (out_w) *out_w = w;
        if (out_h) *out_h = h;
        return 1;
    }

    /* Fallback: GDI+ metadata-only probe (still no GdipCreateHBITMAPFromBitmap!) */
    if (g_hGdip && g_pfnGdipFromFile && g_pfnGdipWidth && g_pfnGdipHeight && g_pfnGdipDispose) {
        void* gpBmp = NULL;
        if (g_pfnGdipFromFile(path, &gpBmp) == 0 && gpBmp) {
            UINT gw = 0, gh = 0;
            g_pfnGdipWidth(gpBmp, &gw);
            g_pfnGdipHeight(gpBmp, &gh);
            g_pfnGdipDispose(gpBmp);
            if (gw > 0 && gh > 0 && gw <= 8192 && gh <= 8192) {
                if (out_w) *out_w = (int)gw;
                if (out_h) *out_h = (int)gh;
                return 1;
            }
        }
    }
    return 0;
}

HBITMAP xp_img_load_file(const WCHAR* path, int* out_w, int* out_h) {
    HBITMAP hbmp = NULL;
    size_t plen;
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!path || !path[0]) return NULL;

    /* Native Pure-C SVG 1.1 vector image loader (XP 5.01 ~ Win11!) */
    plen = xp_wcslen(path);
    if (plen >= 4 && xp_wcsicmp(path + plen - 4, L".svg") == 0) {
        return svg_load_file_to_bitmap(path, out_w, out_h);
    }

    if (g_hGdip && g_pfnGdipFromFile) {
        void* gpBmp = NULL;
        if (g_pfnGdipFromFile(path, &gpBmp) == 0 && gpBmp) {
            UINT w = 0, h = 0;
            g_pfnGdipWidth(gpBmp, &w);
            g_pfnGdipHeight(gpBmp, &h);
            if (w > 0 && h > 0 && w <= 8192 && h <= 8192) {
                /* ARGB white background fallback for transparent PNGs */
                if (g_pfnGdipToHBitmap(gpBmp, &hbmp, 0xFFFFFFFFu) == 0 && hbmp) {
                    if (out_w) *out_w = (int)w;
                    if (out_h) *out_h = (int)h;
                }
            }
            g_pfnGdipDispose(gpBmp);
            if (hbmp) return hbmp;
        }
    }
    /* Pure Win32 GDI fallback for BMP files */
    hbmp = (HBITMAP)LoadImageW(NULL, path, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
    if (hbmp) {
        BITMAP bm;
        if (GetObjectW(hbmp, sizeof(bm), &bm)) {
            if (out_w) *out_w = bm.bmWidth;
            if (out_h) *out_h = bm.bmHeight;
        }
    }
    return hbmp;
}

HMODULE xp_img_gdip_module(void) {
    return (g_hGdip && g_gdipToken) ? g_hGdip : NULL;
}

int xp_img_save_bmp(HDC hdc, HBITMAP hbmp, int w, int h, const WCHAR* path) {
    BITMAPINFO bi;
    int stride;
    DWORD img_sz;
    unsigned char* buf;
    BITMAPFILEHEADER fh;
    XpBuf out;
    int ok = 0;

    if (!hbmp || w <= 0 || h <= 0 || !path || !path[0]) return 0;
    stride = ((w * 3 + 3) & ~3);
    img_sz = (DWORD)stride * (DWORD)h;
    buf = (unsigned char*)xp_malloc(img_sz);
    if (!buf) return 0;

    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth       = w;
    bi.bmiHeader.biHeight      = h;
    bi.bmiHeader.biPlanes      = 1;
    bi.bmiHeader.biBitCount    = 24;
    bi.bmiHeader.biCompression = BI_RGB;

    if (GetDIBits(hdc, hbmp, 0, (UINT)h, buf, &bi, DIB_RGB_COLORS) > 0) {
        memset(&fh, 0, sizeof(fh));
        fh.bfType    = 0x4D42;
        fh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
        fh.bfSize    = fh.bfOffBits + img_sz;

        xp_buf_init(&out);
        if (xp_buf_reserve(&out, fh.bfSize)) {
            xp_buf_append(&out, (const char*)&fh, sizeof(fh));
            xp_buf_append(&out, (const char*)&bi.bmiHeader, sizeof(BITMAPINFOHEADER));
            xp_buf_append(&out, (const char*)buf, img_sz);
            ok = xp_write_file_atomic(path, out.data, out.len);
        }
        xp_buf_free(&out);
    }
    xp_free(buf);
    return ok;
}

int xp_img_save_png(HDC hdc, HBITMAP hbmp, int w, int h, const WCHAR* path) {
    /* Standard GDI+ PNG encoder CLSID: {557CF406-1A04-11D3-9A73-0000F81EF32E} */
    static const XpGuid CLSID_PNG = {
        0x557CF406u, 0x1A04u, 0x11D3u, { 0x9Au, 0x73u, 0x00u, 0x00u, 0xF8u, 0x1Eu, 0xF3u, 0x2Eu }
    };
    /* Standard GDI+ JPEG encoder CLSID: {557CF401-1A04-11D3-9A73-0000F81EF32E} */
    static const XpGuid CLSID_JPG = {
        0x557CF401u, 0x1A04u, 0x11D3u, { 0x9Au, 0x73u, 0x00u, 0x00u, 0xF8u, 0x1Eu, 0xF3u, 0x2Eu }
    };
    if (!hbmp || w <= 0 || h <= 0 || !path || !path[0]) return 0;
    if (g_hGdip && g_gdipToken && g_pfnGdipFromHBitmap && g_pfnGdipSaveFile && g_pfnGdipDispose) {
        void* gpBmp = NULL;
        if (g_pfnGdipFromHBitmap(hbmp, NULL, &gpBmp) == 0 && gpBmp) {
            size_t plen = xp_wcslen(path);
            const XpGuid* enc = &CLSID_PNG;
            int status;
            if ((plen >= 4 && xp_wcsicmp(path + plen - 4, L".jpg") == 0) ||
                (plen >= 5 && xp_wcsicmp(path + plen - 5, L".jpeg") == 0)) {
                enc = &CLSID_JPG;
            }
            status = g_pfnGdipSaveFile(gpBmp, path, enc, NULL);
            g_pfnGdipDispose(gpBmp);
            if (status == 0) return 1;
        }
    }
    return xp_img_save_bmp(hdc, hbmp, w, h, path);
}

int xp_img_copy_clipboard(HWND hwnd, HDC hdc, HBITMAP hbmp, int w, int h) {
    BITMAPINFO bi;
    int stride;
    DWORD img_sz, total_sz;
    HGLOBAL hMem;
    unsigned char* dst;

    if (!hbmp || w <= 0 || h <= 0) return 0;
    stride = ((w * 3 + 3) & ~3);
    img_sz = (DWORD)stride * (DWORD)h;
    total_sz = (DWORD)sizeof(BITMAPINFOHEADER) + img_sz;

    hMem = GlobalAlloc(GMEM_MOVEABLE, total_sz);
    if (!hMem) return 0;
    dst = (unsigned char*)GlobalLock(hMem);
    if (!dst) {
        GlobalFree(hMem);
        return 0;
    }

    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth       = w;
    bi.bmiHeader.biHeight      = h;
    bi.bmiHeader.biPlanes      = 1;
    bi.bmiHeader.biBitCount    = 24;
    bi.bmiHeader.biCompression = BI_RGB;
    bi.bmiHeader.biSizeImage   = img_sz;

    memcpy(dst, &bi.bmiHeader, sizeof(BITMAPINFOHEADER));
    if (GetDIBits(hdc, hbmp, 0, (UINT)h, dst + sizeof(BITMAPINFOHEADER), &bi, DIB_RGB_COLORS) <= 0) {
        GlobalUnlock(hMem);
        GlobalFree(hMem);
        return 0;
    }
    GlobalUnlock(hMem);

    if (!OpenClipboard(hwnd)) {
        GlobalFree(hMem);
        return 0;
    }
    EmptyClipboard();
    if (!SetClipboardData(CF_DIB, hMem)) {
        GlobalFree(hMem);
        CloseClipboard();
        return 0;
    }
    CloseClipboard();
    return 1;
}

/* =========================================================================
 * Path Utilities
 * ========================================================================= */

void xp_path_dirname(const WCHAR* filepath, WCHAR* dir_out, size_t cap) {
    size_t len, i;
    if (!dir_out || cap == 0) return;
    dir_out[0] = 0;
    if (!filepath) return;
    len = xp_wcslen(filepath);
    i = len;
    while (i > 0 && filepath[i - 1] != L'\\' && filepath[i - 1] != L'/') i--;
    if (i >= cap) i = cap - 1;
    if (i > 0) memcpy(dir_out, filepath, i * sizeof(WCHAR));
    dir_out[i] = 0;
}

void xp_path_resolve_relative(const WCHAR* base_dir, const WCHAR* rel_utf16, WCHAR* out, size_t cap) {
    WCHAR combined[1024];
    size_t i, pos = 0;
    if (!out || cap == 0) return;
    out[0] = 0;
    if (!rel_utf16 || !rel_utf16[0]) return;

    /* Absolute Windows path (e.g. C:\...) or UNC (\\...) */
    if ((rel_utf16[0] && rel_utf16[1] == L':') ||
        (rel_utf16[0] == L'\\' && rel_utf16[1] == L'\\')) {
        xp_wcscpy_s(combined, 1024, rel_utf16);
    } else {
        xp_wcscpy_s(combined, 1024, base_dir ? base_dir : L"");
        pos = xp_wcslen(combined);
        if (pos > 0 && combined[pos - 1] != L'\\' && combined[pos - 1] != L'/') {
            xp_wcscat_s(combined, 1024, L"\\");
        }
        xp_wcscat_s(combined, 1024, rel_utf16);
    }
    /* Normalize forward slashes & strip #fragment or ?query */
    for (i = 0; combined[i]; i++) {
        if (combined[i] == L'/') combined[i] = L'\\';
        else if (combined[i] == L'#' || combined[i] == L'?') {
            combined[i] = 0;
            break;
        }
    }
    if (GetFullPathNameW(combined, (DWORD)cap, out, NULL) == 0) {
        xp_wcscpy_s(out, cap, combined);
    }
}
