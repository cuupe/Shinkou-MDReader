#include "syntax.h"

static int match_wstr_ci(const WCHAR* s, size_t len, const char* lit) {
    size_t i = 0;
    while (i < len && lit[i]) {
        WCHAR a = xp_towlower(s[i]);
        WCHAR b = (WCHAR)(unsigned char)lit[i];
        if (b >= L'A' && b <= L'Z') b = (WCHAR)(b + (L'a' - L'A'));
        if (a != b) return 0;
        i++;
    }
    return (i == len && lit[i] == '\0');
}

static int word_in_list(const WCHAR* s, size_t len, const char* const* list, int ci) {
    int idx;
    WCHAR c0;
    if (len == 0) return 0;
    c0 = ci ? xp_towlower(s[0]) : s[0];
    for (idx = 0; list[idx] != NULL; idx++) {
        const char* kw = list[idx];
        WCHAR k0 = (WCHAR)(unsigned char)kw[0];
        size_t i;
        if (ci && k0 >= L'A' && k0 <= L'Z') k0 = (WCHAR)(k0 + (L'a' - L'A'));
        if (c0 != k0) continue; /* O(1) first-char reject skips ~94% of table! */
        i = 1;
        while (i < len && kw[i]) {
            WCHAR a = ci ? xp_towlower(s[i]) : s[i];
            WCHAR b = (WCHAR)(unsigned char)kw[i];
            if (ci && b >= L'A' && b <= L'Z') b = (WCHAR)(b + (L'a' - L'A'));
            if (a != b) break;
            i++;
        }
        if (i == len && kw[i] == '\0') return 1;
    }
    return 0;
}

SynLang syn_detect_lang(const WCHAR* lang, size_t len) {
    if (!lang || len == 0) return SYN_LANG_NONE;
    /* Trim leading/trailing spaces */
    while (len > 0 && (*lang == L' ' || *lang == L'\t')) { lang++; len--; }
    while (len > 0 && (lang[len - 1] == L' ' || lang[len - 1] == L'\t')) len--;
    if (len == 0) return SYN_LANG_NONE;

    if (match_wstr_ci(lang, len, "c") || match_wstr_ci(lang, len, "h") ||
        match_wstr_ci(lang, len, "cpp") || match_wstr_ci(lang, len, "c++") ||
        match_wstr_ci(lang, len, "cc") || match_wstr_ci(lang, len, "cxx") ||
        match_wstr_ci(lang, len, "hpp") || match_wstr_ci(lang, len, "cs") ||
        match_wstr_ci(lang, len, "csharp") || match_wstr_ci(lang, len, "java") ||
        match_wstr_ci(lang, len, "go") || match_wstr_ci(lang, len, "golang") ||
        match_wstr_ci(lang, len, "rust") || match_wstr_ci(lang, len, "rs") ||
        match_wstr_ci(lang, len, "zig") || match_wstr_ci(lang, len, "swift") ||
        match_wstr_ci(lang, len, "kotlin") || match_wstr_ci(lang, len, "kt") ||
        match_wstr_ci(lang, len, "objc") || match_wstr_ci(lang, len, "php") ||
        match_wstr_ci(lang, len, "glsl") || match_wstr_ci(lang, len, "hlsl") ||
        match_wstr_ci(lang, len, "wgsl") || match_wstr_ci(lang, len, "asm") ||
        match_wstr_ci(lang, len, "nasm") || match_wstr_ci(lang, len, "assembly")) {
        return SYN_LANG_C;
    }
    if (match_wstr_ci(lang, len, "js") || match_wstr_ci(lang, len, "javascript") ||
        match_wstr_ci(lang, len, "ts") || match_wstr_ci(lang, len, "typescript") ||
        match_wstr_ci(lang, len, "jsx") || match_wstr_ci(lang, len, "tsx") ||
        match_wstr_ci(lang, len, "vue") || match_wstr_ci(lang, len, "mjs")) {
        return SYN_LANG_JS;
    }
    if (match_wstr_ci(lang, len, "py") || match_wstr_ci(lang, len, "python") ||
        match_wstr_ci(lang, len, "py3") || match_wstr_ci(lang, len, "ruby") ||
        match_wstr_ci(lang, len, "rb") || match_wstr_ci(lang, len, "lua") ||
        match_wstr_ci(lang, len, "r") || match_wstr_ci(lang, len, "matlab") ||
        match_wstr_ci(lang, len, "julia") || match_wstr_ci(lang, len, "jl")) {
        return SYN_LANG_PY;
    }
    if (match_wstr_ci(lang, len, "sh") || match_wstr_ci(lang, len, "bash") ||
        match_wstr_ci(lang, len, "zsh") || match_wstr_ci(lang, len, "shell") ||
        match_wstr_ci(lang, len, "ps1") || match_wstr_ci(lang, len, "powershell") ||
        match_wstr_ci(lang, len, "bat") || match_wstr_ci(lang, len, "batch") ||
        match_wstr_ci(lang, len, "cmd") || match_wstr_ci(lang, len, "cmake") ||
        match_wstr_ci(lang, len, "make") || match_wstr_ci(lang, len, "makefile") ||
        match_wstr_ci(lang, len, "dockerfile") || match_wstr_ci(lang, len, "docker")) {
        return SYN_LANG_SH;
    }
    if (match_wstr_ci(lang, len, "sql") || match_wstr_ci(lang, len, "mysql") ||
        match_wstr_ci(lang, len, "postgres") || match_wstr_ci(lang, len, "postgresql") ||
        match_wstr_ci(lang, len, "plsql") || match_wstr_ci(lang, len, "tsql") ||
        match_wstr_ci(lang, len, "sqlite")) {
        return SYN_LANG_SQL;
    }
    if (match_wstr_ci(lang, len, "json") || match_wstr_ci(lang, len, "jsonc")) {
        return SYN_LANG_JSON;
    }
    if (match_wstr_ci(lang, len, "html") || match_wstr_ci(lang, len, "htm") ||
        match_wstr_ci(lang, len, "xml") || match_wstr_ci(lang, len, "svg") ||
        match_wstr_ci(lang, len, "xaml")) {
        return SYN_LANG_HTML;
    }
    if (match_wstr_ci(lang, len, "css") || match_wstr_ci(lang, len, "scss") ||
        match_wstr_ci(lang, len, "less")) {
        return SYN_LANG_CSS;
    }
    if (match_wstr_ci(lang, len, "diff") || match_wstr_ci(lang, len, "patch")) {
        return SYN_LANG_DIFF;
    }
    if (match_wstr_ci(lang, len, "yaml") || match_wstr_ci(lang, len, "yml") ||
        match_wstr_ci(lang, len, "toml") || match_wstr_ci(lang, len, "ini") ||
        match_wstr_ci(lang, len, "cfg") || match_wstr_ci(lang, len, "conf")) {
        return SYN_LANG_YAML;
    }
    return SYN_LANG_NONE;
}

static const char* const KW_C[] = {
    "auto","break","case","const","continue","default","do","else","enum","extern",
    "for","goto","if","inline","register","restrict","return","sizeof","static",
    "struct","switch","typedef","union","volatile","while","class","namespace",
    "template","typename","public","private","protected","virtual","override",
    "new","delete","try","catch","throw","using","constexpr","noexcept","nullptr",
    "true","false","fn","let","mut","pub","impl","trait","match","mod","use",
    "crate","where","async","await","func","package","import","defer","chan","go",
    "interface","map","range","select","type","var","final","abstract","extends",
    "implements","throws","this","super","self","Self","NULL","TRUE","FALSE",NULL
};

static const char* const TY_C[] = {
    "void","char","short","int","long","float","double","signed","unsigned","bool",
    "size_t","ssize_t","ptrdiff_t","int8_t","int16_t","int32_t","int64_t",
    "uint8_t","uint16_t","uint32_t","uint64_t","uintptr_t","intptr_t",
    "WCHAR","DWORD","WORD","BYTE","BOOL","HANDLE","HWND","HDC","HBITMAP",
    "HFONT","HBRUSH","COLORREF","RECT","POINT","LRESULT","WPARAM","LPARAM",
    "LPCWSTR","LPWSTR","LPCSTR","LPSTR","UINT","ULONG","LONG","STRING","string",
    "i8","i16","i32","i64","u8","u16","u32","u64","usize","isize","f32","f64",
    "Vec","Option","Result","String","str","error","byte","rune","any",NULL
};

static const char* const KW_JS[] = {
    "async","await","break","case","catch","class","const","continue","debugger",
    "default","delete","do","else","enum","export","extends","false","finally",
    "for","from","function","if","implements","import","in","instanceof",
    "interface","let","new","null","of","package","private","protected","public",
    "return","static","super","switch","this","throw","true","try","type",
    "typeof","undefined","var","void","while","with","yield","as","readonly",NULL
};

static const char* const TY_JS[] = {
    "Array","Boolean","Date","Error","Function","Map","Math","Number","Object",
    "Promise","RegExp","Set","String","Symbol","WeakMap","WeakSet","console",
    "window","document","number","string","boolean","any","unknown","never",NULL
};

static const char* const KW_PY[] = {
    "False","None","True","and","as","assert","async","await","break","class",
    "continue","def","del","elif","else","except","finally","for","from","global",
    "if","import","in","is","lambda","nonlocal","not","or","pass","raise",
    "return","try","while","with","yield","self","cls","end","then","local",
    "function","do","nil","elseif","until","repeat","require","module",NULL
};

static const char* const TY_PY[] = {
    "int","float","str","bool","list","dict","set","tuple","bytes","object",
    "type","len","range","print","open","enumerate","zip","map","filter",
    "isinstance","super","Exception","ValueError","TypeError","KeyError",NULL
};

static const char* const KW_SH[] = {
    "if","then","else","elif","fi","for","in","do","done","while","until","case",
    "esac","function","return","exit","export","local","readonly","unset","shift",
    "echo","printf","cd","pwd","ls","cp","mv","rm","mkdir","cat","grep","sed",
    "awk","find","xargs","chmod","chown","sudo","git","curl","wget","set","call",
    "rem","goto","foreach","param","begin","process","try","catch","Write-Host",NULL
};

static const char* const KW_SQL[] = {
    "SELECT","FROM","WHERE","INSERT","INTO","VALUES","UPDATE","SET","DELETE",
    "CREATE","DROP","ALTER","TABLE","INDEX","VIEW","JOIN","INNER","LEFT","RIGHT",
    "OUTER","FULL","ON","AS","AND","OR","NOT","IN","IS","NULL","LIKE","BETWEEN",
    "ORDER","BY","GROUP","HAVING","LIMIT","OFFSET","DISTINCT","UNION","ALL",
    "CASE","WHEN","THEN","ELSE","END","PRIMARY","KEY","FOREIGN","REFERENCES",
    "DEFAULT","UNIQUE","CHECK","CONSTRAINT","BEGIN","COMMIT","ROLLBACK","EXISTS",NULL
};

static const char* const TY_SQL[] = {
    "INT","INTEGER","BIGINT","SMALLINT","TINYINT","VARCHAR","CHAR","TEXT","BLOB",
    "BOOLEAN","BOOL","DATE","DATETIME","TIMESTAMP","FLOAT","DOUBLE","DECIMAL",
    "NUMERIC","REAL","JSON","UUID","COUNT","SUM","AVG","MIN","MAX","COALESCE",NULL
};

static int is_ident_start(WCHAR c) {
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || c == L'_' || c == L'$';
}

static int is_ident_char(WCHAR c) {
    return is_ident_start(c) || (c >= L'0' && c <= L'9');
}

static int is_digit(WCHAR c) { return (c >= L'0' && c <= L'9'); }
static int is_hex(WCHAR c) {
    return is_digit(c) || (c >= L'a' && c <= L'f') || (c >= L'A' && c <= L'F');
}

static void emit_span(SynSpan* out, int max_spans, int* cnt, size_t start, size_t len, SynTokType type) {
    if (len == 0 || *cnt >= max_spans) return;
    if (*cnt > 0 && out[*cnt - 1].type == (uint8_t)type &&
        (size_t)out[*cnt - 1].start + (size_t)out[*cnt - 1].len == start) {
        out[*cnt - 1].len = (uint16_t)(out[*cnt - 1].len + len);
        return;
    }
    out[*cnt].start = (uint16_t)start;
    out[*cnt].len   = (uint16_t)len;
    out[*cnt].type  = (uint8_t)type;
    (*cnt)++;
}

int syn_tokenize_line(SynLang lang, const WCHAR* line, size_t len,
                      uint8_t* block_state, SynSpan* out_spans, int max_spans) {
    int cnt = 0;
    size_t i = 0;
    if (!line || len == 0 || max_spans <= 0) return 0;
    if (len > 4096) len = 4096; /* guard against pathological giant single lines */

    if (lang == SYN_LANG_NONE) {
        emit_span(out_spans, max_spans, &cnt, 0, len, SYN_NORMAL);
        return cnt;
    }

    if (lang == SYN_LANG_DIFF) {
        SynTokType t = SYN_NORMAL;
        if (line[0] == L'+') t = SYN_DIFF_ADD;
        else if (line[0] == L'-') t = SYN_DIFF_DEL;
        else if (line[0] == L'@') t = SYN_DIFF_HUNK;
        emit_span(out_spans, max_spans, &cnt, 0, len, t);
        return cnt;
    }

    if (lang == SYN_LANG_YAML) {
        size_t p = 0;
        while (p < len && (line[p] == L' ' || line[p] == L'\t')) p++;
        if (p < len && line[p] == L'#') {
            emit_span(out_spans, max_spans, &cnt, 0, len, SYN_COMMENT);
            return cnt;
        }
        if (p < len && line[p] == L'[') {
            emit_span(out_spans, max_spans, &cnt, 0, len, SYN_PREPROC);
            return cnt;
        }
        /* Find key: value */
        {
            size_t colon = p;
            while (colon < len && line[colon] != L':' && line[colon] != L'=') colon++;
            if (colon < len && colon > p) {
                emit_span(out_spans, max_spans, &cnt, 0, p, SYN_NORMAL);
                emit_span(out_spans, max_spans, &cnt, p, colon - p, SYN_KEYWORD);
                emit_span(out_spans, max_spans, &cnt, colon, 1, SYN_OPERATOR);
                i = colon + 1;
                while (i < len) {
                    if (line[i] == L'#') {
                        emit_span(out_spans, max_spans, &cnt, i, len - i, SYN_COMMENT);
                        break;
                    }
                    if (line[i] == L'"' || line[i] == L'\'') {
                        WCHAR q = line[i];
                        size_t s = i++;
                        while (i < len && line[i] != q) { if (line[i] == L'\\' && i + 1 < len) i++; i++; }
                        if (i < len) i++;
                        emit_span(out_spans, max_spans, &cnt, s, i - s, SYN_STRING);
                    } else if (is_digit(line[i])) {
                        size_t s = i++;
                        while (i < len && (is_digit(line[i]) || line[i] == L'.')) i++;
                        emit_span(out_spans, max_spans, &cnt, s, i - s, SYN_NUMBER);
                    } else {
                        size_t s = i++;
                        while (i < len && line[i] != L'#' && line[i] != L'"' && line[i] != L'\'' && !is_digit(line[i])) i++;
                        emit_span(out_spans, max_spans, &cnt, s, i - s, SYN_NORMAL);
                    }
                }
                return cnt;
            }
        }
        emit_span(out_spans, max_spans, &cnt, 0, len, SYN_NORMAL);
        return cnt;
    }

    /* Continue multi-line block comment if active */
    if (*block_state == 1) {
        size_t s = 0;
        if (lang == SYN_LANG_HTML) {
            while (i + 2 < len) {
                if (line[i] == L'-' && line[i + 1] == L'-' && line[i + 2] == L'>') {
                    i += 3;
                    *block_state = 0;
                    break;
                }
                i++;
            }
            if (*block_state == 1) i = len;
        } else {
            while (i + 1 < len) {
                if (line[i] == L'*' && line[i + 1] == L'/') {
                    i += 2;
                    *block_state = 0;
                    break;
                }
                i++;
            }
            if (*block_state == 1) i = len;
        }
        emit_span(out_spans, max_spans, &cnt, s, i - s, SYN_COMMENT);
        if (i >= len) return cnt;
    }

    /* HTML / XML mode */
    if (lang == SYN_LANG_HTML) {
        while (i < len) {
            if (i + 3 < len && line[i] == L'<' && line[i+1] == L'!' && line[i+2] == L'-' && line[i+3] == L'-') {
                size_t s = i;
                i += 4;
                *block_state = 1;
                while (i + 2 < len) {
                    if (line[i] == L'-' && line[i+1] == L'-' && line[i+2] == L'>') {
                        i += 3; *block_state = 0; break;
                    }
                    i++;
                }
                if (*block_state == 1) i = len;
                emit_span(out_spans, max_spans, &cnt, s, i - s, SYN_COMMENT);
            } else if (line[i] == L'<') {
                size_t s = i++;
                if (i < len && (line[i] == L'/' || line[i] == L'!' || line[i] == L'?')) i++;
                while (i < len && (is_ident_char(line[i]) || line[i] == L'-' || line[i] == L':')) i++;
                emit_span(out_spans, max_spans, &cnt, s, i - s, SYN_KEYWORD);
                /* attributes inside tag */
                while (i < len && line[i] != L'>') {
                    if (line[i] == L'"' || line[i] == L'\'') {
                        WCHAR q = line[i];
                        size_t qs = i++;
                        while (i < len && line[i] != q) i++;
                        if (i < len) i++;
                        emit_span(out_spans, max_spans, &cnt, qs, i - qs, SYN_STRING);
                    } else if (is_ident_start(line[i])) {
                        size_t as = i++;
                        while (i < len && (is_ident_char(line[i]) || line[i] == L'-' || line[i] == L':')) i++;
                        emit_span(out_spans, max_spans, &cnt, as, i - as, SYN_TYPE);
                    } else {
                        emit_span(out_spans, max_spans, &cnt, i, 1, SYN_OPERATOR);
                        i++;
                    }
                }
                if (i < len && line[i] == L'>') {
                    emit_span(out_spans, max_spans, &cnt, i, 1, SYN_KEYWORD);
                    i++;
                }
            } else {
                size_t s = i++;
                while (i < len && line[i] != L'<') i++;
                emit_span(out_spans, max_spans, &cnt, s, i - s, SYN_NORMAL);
            }
        }
        return cnt;
    }

    /* Preprocessor directive at start of line for C/C++ */
    if (lang == SYN_LANG_C) {
        size_t p = i;
        while (p < len && (line[p] == L' ' || line[p] == L'\t')) p++;
        if (p < len && line[p] == L'#') {
            emit_span(out_spans, max_spans, &cnt, i, p - i, SYN_NORMAL);
            i = p;
            /* Color #directive, then continue for string/comment on rest of line */
            {
                size_t s = i++;
                while (i < len && (line[i] == L' ' || line[i] == L'\t')) i++;
                while (i < len && is_ident_char(line[i])) i++;
                emit_span(out_spans, max_spans, &cnt, s, i - s, SYN_PREPROC);
            }
        }
    }

    while (i < len) {
        WCHAR c = line[i];

        /* Line comments */
        if ((lang == SYN_LANG_C || lang == SYN_LANG_JS || lang == SYN_LANG_JSON || lang == SYN_LANG_CSS) &&
            c == L'/' && i + 1 < len && line[i + 1] == L'/') {
            emit_span(out_spans, max_spans, &cnt, i, len - i, SYN_COMMENT);
            break;
        }
        if ((lang == SYN_LANG_PY || lang == SYN_LANG_SH) && c == L'#') {
            emit_span(out_spans, max_spans, &cnt, i, len - i, SYN_COMMENT);
            break;
        }
        if (lang == SYN_LANG_SQL && c == L'-' && i + 1 < len && line[i + 1] == L'-') {
            emit_span(out_spans, max_spans, &cnt, i, len - i, SYN_COMMENT);
            break;
        }

        /* Block comments */
        if ((lang == SYN_LANG_C || lang == SYN_LANG_JS || lang == SYN_LANG_CSS ||
             lang == SYN_LANG_SQL || lang == SYN_LANG_JSON) &&
            c == L'/' && i + 1 < len && line[i + 1] == L'*') {
            size_t s = i;
            i += 2;
            *block_state = 1;
            while (i + 1 < len) {
                if (line[i] == L'*' && line[i + 1] == L'/') {
                    i += 2;
                    *block_state = 0;
                    break;
                }
                i++;
            }
            if (*block_state == 1) i = len;
            emit_span(out_spans, max_spans, &cnt, s, i - s, SYN_COMMENT);
            continue;
        }

        /* Strings */
        if (c == L'"' || c == L'\'' || (lang == SYN_LANG_JS && c == L'`')) {
            WCHAR q = c;
            size_t s = i++;
            int is_json_key = 0;
            while (i < len) {
                if (line[i] == L'\\' && i + 1 < len) { i += 2; continue; }
                if (line[i] == q) { i++; break; }
                i++;
            }
            if (lang == SYN_LANG_JSON) {
                size_t k = i;
                while (k < len && (line[k] == L' ' || line[k] == L'\t')) k++;
                if (k < len && line[k] == L':') is_json_key = 1;
            }
            emit_span(out_spans, max_spans, &cnt, s, i - s, is_json_key ? SYN_KEYWORD : SYN_STRING);
            continue;
        }

        /* Numbers */
        if (is_digit(c) || (c == L'.' && i + 1 < len && is_digit(line[i + 1]))) {
            size_t s = i++;
            if (c == L'0' && i < len && (line[i] == L'x' || line[i] == L'X')) {
                i++;
                while (i < len && (is_hex(line[i]) || line[i] == L'_')) i++;
            } else {
                while (i < len && (is_digit(line[i]) || line[i] == L'.' || line[i] == L'_' ||
                                   line[i] == L'e' || line[i] == L'E')) i++;
            }
            while (i < len && (line[i] == L'u' || line[i] == L'U' || line[i] == L'l' ||
                               line[i] == L'L' || line[i] == L'f' || line[i] == L'F')) i++;
            emit_span(out_spans, max_spans, &cnt, s, i - s, SYN_NUMBER);
            continue;
        }

        /* Identifiers / Keywords / Types / Function calls */
        if (is_ident_start(c)) {
            size_t s = i++;
            size_t wlen;
            SynTokType t = SYN_NORMAL;
            while (i < len && is_ident_char(line[i])) i++;
            wlen = i - s;

            if (lang == SYN_LANG_C) {
                if (word_in_list(line + s, wlen, KW_C, 0)) t = SYN_KEYWORD;
                else if (word_in_list(line + s, wlen, TY_C, 0)) t = SYN_TYPE;
            } else if (lang == SYN_LANG_JS) {
                if (word_in_list(line + s, wlen, KW_JS, 0)) t = SYN_KEYWORD;
                else if (word_in_list(line + s, wlen, TY_JS, 0)) t = SYN_TYPE;
            } else if (lang == SYN_LANG_PY) {
                if (word_in_list(line + s, wlen, KW_PY, 0)) t = SYN_KEYWORD;
                else if (word_in_list(line + s, wlen, TY_PY, 0)) t = SYN_TYPE;
            } else if (lang == SYN_LANG_SH) {
                if (word_in_list(line + s, wlen, KW_SH, 0)) t = SYN_KEYWORD;
            } else if (lang == SYN_LANG_SQL) {
                if (word_in_list(line + s, wlen, KW_SQL, 1)) t = SYN_KEYWORD;
                else if (word_in_list(line + s, wlen, TY_SQL, 1)) t = SYN_TYPE;
            } else if (lang == SYN_LANG_JSON) {
                if (match_wstr_ci(line + s, wlen, "true") ||
                    match_wstr_ci(line + s, wlen, "false") ||
                    match_wstr_ci(line + s, wlen, "null")) {
                    t = SYN_KEYWORD;
                }
            } else if (lang == SYN_LANG_CSS) {
                size_t k = i;
                while (k < len && (line[k] == L' ' || line[k] == L'\t')) k++;
                if (k < len && line[k] == L':') t = SYN_TYPE;
            }

            if (t == SYN_NORMAL) {
                size_t k = i;
                while (k < len && line[k] == L' ') k++;
                if (k < len && line[k] == L'(') t = SYN_FUNC;
            }
            emit_span(out_spans, max_spans, &cnt, s, wlen, t);
            continue;
        }

        /* Operators & punctuation */
        if (c == L'+' || c == L'-' || c == L'*' || c == L'/' || c == L'=' ||
            c == L'!' || c == L'<' || c == L'>' || c == L'&' || c == L'|' ||
            c == L'^' || c == L'%' || c == L'~' || c == L'?' || c == L':') {
            emit_span(out_spans, max_spans, &cnt, i, 1, SYN_OPERATOR);
            i++;
            continue;
        }

        emit_span(out_spans, max_spans, &cnt, i, 1, SYN_NORMAL);
        i++;
    }
    return cnt;
}
