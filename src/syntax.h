#ifndef SYNTAX_H
#define SYNTAX_H

#include "xp_crt.h"

typedef enum SynLang {
    SYN_LANG_NONE = 0,
    SYN_LANG_C,
    SYN_LANG_JS,
    SYN_LANG_PY,
    SYN_LANG_SH,
    SYN_LANG_SQL,
    SYN_LANG_JSON,
    SYN_LANG_HTML,
    SYN_LANG_CSS,
    SYN_LANG_DIFF,
    SYN_LANG_YAML
} SynLang;

typedef enum SynTokType {
    SYN_NORMAL = 0,
    SYN_KEYWORD,
    SYN_TYPE,
    SYN_STRING,
    SYN_NUMBER,
    SYN_COMMENT,
    SYN_PREPROC,
    SYN_FUNC,
    SYN_OPERATOR,
    SYN_DIFF_ADD,
    SYN_DIFF_DEL,
    SYN_DIFF_HUNK
} SynTokType;

typedef struct SynSpan {
    uint16_t start;
    uint16_t len;
    uint8_t  type;
} SynSpan;

SynLang syn_detect_lang(const WCHAR* lang, size_t len);

/* Tokenizes a single line into spans. Updates *block_state (0=normal, 1=in C/CSS/HTML comment). */
int syn_tokenize_line(SynLang lang, const WCHAR* line, size_t len,
                      uint8_t* block_state, SynSpan* out_spans, int max_spans);

#endif /* SYNTAX_H */
