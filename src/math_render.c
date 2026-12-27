#include "math_render.h"
#include "diagram/diagram.h"

/* =========================================================================
 * Lightweight 2D TeX Box-Model Math Parser, Layout & GDI Renderer
 * Pure C, Zero-CRT, 100% Windows XP (5.01) through Windows 11 compatible!
 * Supports: \frac, \dfrac, \tfrac, \binom, \sqrt[n]{x}, ^{sup}, _{sub},
 * \sum/\prod/\int/\lim limits, \left...\right auto-sizing delimiters,
 * \hat/\bar/\vec/\overline/\underline/\tilde/\dot, \text/\mathrm/\mathbf/\mathbb,
 * \begin{matrix/pmatrix/bmatrix/vmatrix/Bmatrix/cases/aligned}, Greek & 120+ symbols.
 * ========================================================================= */

typedef enum MathNodeType {
    MN_EMPTY = 0,
    MN_ROW,       /* horizontal list of children */
    MN_ATOM,      /* text glyph(s) with font style & spacing class */
    MN_SPACE,     /* explicit horizontal kerning (in 1/18 em units) */
    MN_FRAC,      /* child[0] = num, child[1] = den, flags: 1 = no bar (binom) */
    MN_SQRT,      /* child[0] = radicand, child[1] = optional nth index */
    MN_SCRIPTS,   /* child[0] = base, child[1] = sub, child[2] = sup */
    MN_DELIM,     /* child[0] = inner, delim_l, delim_r */
    MN_ACCENT,    /* child[0] = base, accent_kind */
    MN_MATRIX     /* rows x cols grid, delim_l, delim_r */
} MathNodeType;

/* Atom spacing class (TeX rules) */
enum {
    ATOM_ORD = 0,
    ATOM_OP,      /* big op: sum, prod, int, lim */
    ATOM_BIN,     /* +, -, \pm, \times, \cdot */
    ATOM_REL,     /* =, <, >, \le, \ge, \ne, \to, \in */
    ATOM_OPEN,    /* (, [, { */
    ATOM_CLOSE,   /* ), ], } */
    ATOM_PUNCT    /* , ; : */
};

/* Atom font flags */
#define MF_ITALIC  0x01u
#define MF_BOLD    0x02u
#define MF_BIGOP   0x04u  /* stacked above/below limits in display mode */
#define MF_INTOP   0x08u  /* tall integral glyph with side limits */
#define MF_SANS    0x10u  /* use UI sans font for \text{...} (supports CJK!) */

typedef enum AccentKind {
    ACC_BAR = 1,
    ACC_OVERLINE,
    ACC_UNDERLINE,
    ACC_HAT,
    ACC_TILDE,
    ACC_VEC,
    ACC_DOT,
    ACC_DDOT,
    ACC_BOXED,
    ACC_CANCEL,
    ACC_OVERBRACE,
    ACC_UNDERBRACE,
    ACC_PHANTOM,
    ACC_COLOR
} AccentKind;

typedef struct MathNode {
    MathNodeType type;
    uint8_t      atom_class;
    uint8_t      flags;
    uint8_t      accent;
    WCHAR        delim_l;
    WCHAR        delim_r;
    WCHAR        text[16];
    uint8_t      text_len;
    const WCHAR* ext_text;    /* for long \text{...} runs */
    uint16_t     ext_len;
    int          space_mu;    /* in 1/18 em */
    int          mat_rows;
    int          mat_cols;

    int*         children;
    int          inline_children[4]; /* small-buffer opt: avoids HeapAlloc for ~85% of AST nodes */
    int          child_count;
    int          child_cap;

    /* Computed layout metrics */
    int          w;
    int          ascent;
    int          descent;
    int          font_px;     /* logical px at which this node is rendered */
    int          pos_x;       /* child X offset assigned by parent MN_ROW */
    int          aux_x;       /* node-private auxiliary layout fields */
    int          aux_y;
    int          aux_w;
    int          aux_h;
} MathNode;

#define MATH_MAX_NODES 1536
#define MATH_MAX_DEPTH 20

typedef struct MathParser {
    const WCHAR* s;
    size_t       len;
    size_t       pos;
    int          depth;
    MathNode*    nodes;
    int          node_count;
    int          node_cap;
    int          style_override; /* 0=auto, 1=rm, 2=bf, 3=bb, 4=it */
} MathParser;

static int mp_alloc(MathParser* p, MathNodeType type) {
    int idx;
    if (p->node_count >= MATH_MAX_NODES) return -1;
    if (p->node_count >= p->node_cap) {
        int ncap = p->node_cap ? p->node_cap * 2 : 64;
        MathNode* nn;
        int k;
        if (ncap > MATH_MAX_NODES) ncap = MATH_MAX_NODES;
        nn = (MathNode*)xp_realloc(p->nodes, (size_t)ncap * sizeof(MathNode));
        if (!nn) return -1;
        p->nodes = nn;
        p->node_cap = ncap;
        /* Rebind inline_children pointers cleanly after nodes array moves */
        for (k = 0; k < p->node_count; k++) {
            if (nn[k].child_cap <= 4) nn[k].children = nn[k].inline_children;
        }
    }
    idx = p->node_count++;
    memset(&p->nodes[idx], 0, sizeof(MathNode));
    p->nodes[idx].type      = type;
    p->nodes[idx].children  = p->nodes[idx].inline_children;
    p->nodes[idx].child_cap = 4;
    return idx;
}

static void mp_add_child(MathParser* p, int parent_idx, int child_idx) {
    MathNode* par;
    if (parent_idx < 0 || child_idx < 0) return;
    par = &p->nodes[parent_idx];
    if (par->child_count >= par->child_cap) {
        int ncap = par->child_cap * 2;
        int* nc;
        if (par->child_cap <= 4) {
            nc = (int*)xp_malloc((size_t)ncap * sizeof(int));
            if (!nc) return;
            memcpy(nc, par->inline_children, (size_t)par->child_count * sizeof(int));
        } else {
            nc = (int*)xp_realloc(par->children, (size_t)ncap * sizeof(int));
            if (!nc) return;
        }
        par->children = nc;
        par->child_cap = ncap;
    }
    par->children[par->child_count++] = child_idx;
}

static void mp_free(MathParser* p) {
    int i;
    for (i = 0; i < p->node_count; i++) {
        if (p->nodes[i].child_cap > 4) {
            xp_free(p->nodes[i].children);
        }
    }
    xp_free(p->nodes);
    p->nodes = NULL;
    p->node_count = 0;
    p->node_cap = 0;
}

static int mp_make_atom(MathParser* p, const WCHAR* txt, size_t len, uint8_t cls, uint8_t flags) {
    int idx = mp_alloc(p, MN_ATOM);
    MathNode* n;
    if (idx < 0) return -1;
    n = &p->nodes[idx];
    n->atom_class = cls;
    n->flags = flags;
    if (len < 16) {
        if (len > 0) memcpy(n->text, txt, len * sizeof(WCHAR));
        n->text[len] = 0;
        n->text_len = (uint8_t)len;
    } else {
        n->ext_text = txt;
        n->ext_len = (uint16_t)(len > 256 ? 256 : len);
    }
    return idx;
}

static int mp_make_char(MathParser* p, WCHAR c, uint8_t cls, uint8_t flags) {
    return mp_make_atom(p, &c, 1, cls, flags);
}

static void mp_skip_ws(MathParser* p) {
    while (p->pos < p->len &&
           (p->s[p->pos] == L' ' || p->s[p->pos] == L'\t' ||
            p->s[p->pos] == L'\r' || p->s[p->pos] == L'\n')) {
        p->pos++;
    }
}

static int is_ascii_alpha(WCHAR c) {
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z');
}

static int match_cmd(const WCHAR* s, size_t len, const char* lit) {
    size_t i = 0;
    while (i < len && lit[i]) {
        if (s[i] != (WCHAR)(unsigned char)lit[i]) return 0;
        i++;
    }
    return (i == len && lit[i] == '\0');
}

/* Symbol lookup table */
typedef struct MathSym {
    const char* name;
    WCHAR       ch;
    uint8_t     cls;
    uint8_t     flags;
} MathSym;

static const MathSym MATH_SYMS[] = {
    /* Lowercase Greek (italic in math) */
    {"alpha", 0x03B1, ATOM_ORD, MF_ITALIC}, {"beta", 0x03B2, ATOM_ORD, MF_ITALIC},
    {"gamma", 0x03B3, ATOM_ORD, MF_ITALIC}, {"delta", 0x03B4, ATOM_ORD, MF_ITALIC},
    {"epsilon", 0x03F5, ATOM_ORD, MF_ITALIC}, {"varepsilon", 0x03B5, ATOM_ORD, MF_ITALIC},
    {"zeta", 0x03B6, ATOM_ORD, MF_ITALIC}, {"eta", 0x03B7, ATOM_ORD, MF_ITALIC},
    {"theta", 0x03B8, ATOM_ORD, MF_ITALIC}, {"vartheta", 0x03D1, ATOM_ORD, MF_ITALIC},
    {"iota", 0x03B9, ATOM_ORD, MF_ITALIC}, {"kappa", 0x03BA, ATOM_ORD, MF_ITALIC},
    {"lambda", 0x03BB, ATOM_ORD, MF_ITALIC}, {"mu", 0x03BC, ATOM_ORD, MF_ITALIC},
    {"nu", 0x03BD, ATOM_ORD, MF_ITALIC}, {"xi", 0x03BE, ATOM_ORD, MF_ITALIC},
    {"pi", 0x03C0, ATOM_ORD, MF_ITALIC}, {"varpi", 0x03D6, ATOM_ORD, MF_ITALIC},
    {"rho", 0x03C1, ATOM_ORD, MF_ITALIC}, {"varrho", 0x03F1, ATOM_ORD, MF_ITALIC},
    {"sigma", 0x03C3, ATOM_ORD, MF_ITALIC}, {"varsigma", 0x03C2, ATOM_ORD, MF_ITALIC},
    {"tau", 0x03C4, ATOM_ORD, MF_ITALIC}, {"upsilon", 0x03C5, ATOM_ORD, MF_ITALIC},
    {"phi", 0x03C6, ATOM_ORD, MF_ITALIC}, {"varphi", 0x03D5, ATOM_ORD, MF_ITALIC},
    {"chi", 0x03C7, ATOM_ORD, MF_ITALIC}, {"psi", 0x03C8, ATOM_ORD, MF_ITALIC},
    {"omega", 0x03C9, ATOM_ORD, MF_ITALIC},
    /* Uppercase Greek (upright) */
    {"Gamma", 0x0393, ATOM_ORD, 0}, {"Delta", 0x0394, ATOM_ORD, 0},
    {"Theta", 0x0398, ATOM_ORD, 0}, {"Lambda", 0x039B, ATOM_ORD, 0},
    {"Xi", 0x039E, ATOM_ORD, 0}, {"Pi", 0x03A0, ATOM_ORD, 0},
    {"Sigma", 0x03A3, ATOM_ORD, 0}, {"Upsilon", 0x03A5, ATOM_ORD, 0},
    {"Phi", 0x03A6, ATOM_ORD, 0}, {"Psi", 0x03A8, ATOM_ORD, 0},
    {"Omega", 0x03A9, ATOM_ORD, 0},
    /* Big operators */
    {"sum", 0x2211, ATOM_OP, MF_BIGOP}, {"prod", 0x220F, ATOM_OP, MF_BIGOP},
    {"coprod", 0x2210, ATOM_OP, MF_BIGOP}, {"bigcup", 0x22C3, ATOM_OP, MF_BIGOP},
    {"bigcap", 0x22C2, ATOM_OP, MF_BIGOP}, {"bigoplus", 0x2A01, ATOM_OP, MF_BIGOP},
    {"bigotimes", 0x2A02, ATOM_OP, MF_BIGOP}, {"bigvee", 0x22C1, ATOM_OP, MF_BIGOP},
    {"bigwedge", 0x22C0, ATOM_OP, MF_BIGOP},
    {"int", 0x222B, ATOM_OP, MF_INTOP}, {"iint", 0x222C, ATOM_OP, MF_INTOP},
    {"iiint", 0x222D, ATOM_OP, MF_INTOP}, {"oint", 0x222E, ATOM_OP, MF_INTOP},
    /* Binary operators */
    {"pm", 0x00B1, ATOM_BIN, 0}, {"mp", 0x2213, ATOM_BIN, 0},
    {"times", 0x00D7, ATOM_BIN, 0}, {"div", 0x00F7, ATOM_BIN, 0},
    {"cdot", 0x22C5, ATOM_BIN, 0}, {"ast", 0x2217, ATOM_BIN, 0},
    {"star", 0x22C6, ATOM_BIN, 0}, {"circ", 0x2218, ATOM_BIN, 0},
    {"bullet", 0x2022, ATOM_BIN, 0}, {"oplus", 0x2295, ATOM_BIN, 0},
    {"otimes", 0x2297, ATOM_BIN, 0}, {"ominus", 0x2296, ATOM_BIN, 0},
    {"cup", 0x222A, ATOM_BIN, 0}, {"cap", 0x2229, ATOM_BIN, 0},
    {"setminus", 0x2216, ATOM_BIN, 0}, {"wedge", 0x2227, ATOM_BIN, 0},
    {"vee", 0x2228, ATOM_BIN, 0}, {"land", 0x2227, ATOM_BIN, 0},
    {"lor", 0x2228, ATOM_BIN, 0}, {"dagger", 0x2020, ATOM_BIN, 0},
    /* Relations */
    {"le", 0x2264, ATOM_REL, 0}, {"leq", 0x2264, ATOM_REL, 0},
    {"ge", 0x2265, ATOM_REL, 0}, {"geq", 0x2265, ATOM_REL, 0},
    {"ne", 0x2260, ATOM_REL, 0}, {"neq", 0x2260, ATOM_REL, 0},
    {"approx", 0x2248, ATOM_REL, 0}, {"equiv", 0x2261, ATOM_REL, 0},
    {"cong", 0x2245, ATOM_REL, 0}, {"sim", 0x223C, ATOM_REL, 0},
    {"simeq", 0x2243, ATOM_REL, 0}, {"propto", 0x221D, ATOM_REL, 0},
    {"ll", 0x226A, ATOM_REL, 0}, {"gg", 0x226B, ATOM_REL, 0},
    {"in", 0x2208, ATOM_REL, 0}, {"notin", 0x2209, ATOM_REL, 0},
    {"ni", 0x220B, ATOM_REL, 0}, {"subset", 0x2282, ATOM_REL, 0},
    {"subseteq", 0x2286, ATOM_REL, 0}, {"supset", 0x2283, ATOM_REL, 0},
    {"supseteq", 0x2287, ATOM_REL, 0}, {"perp", 0x22A5, ATOM_REL, 0},
    {"parallel", 0x2225, ATOM_REL, 0}, {"mid", 0x2223, ATOM_REL, 0},
    {"to", 0x2192, ATOM_REL, 0}, {"rightarrow", 0x2192, ATOM_REL, 0},
    {"leftarrow", 0x2190, ATOM_REL, 0}, {"leftrightarrow", 0x2194, ATOM_REL, 0},
    {"Rightarrow", 0x21D2, ATOM_REL, 0}, {"implies", 0x21D2, ATOM_REL, 0},
    {"Leftarrow", 0x21D0, ATOM_REL, 0}, {"Leftrightarrow", 0x21D4, ATOM_REL, 0},
    {"iff", 0x21D4, ATOM_REL, 0}, {"mapsto", 0x21A6, ATOM_REL, 0},
    {"longrightarrow", 0x27F6, ATOM_REL, 0}, {"Longrightarrow", 0x27F9, ATOM_REL, 0},
    {"uparrow", 0x2191, ATOM_REL, 0}, {"downarrow", 0x2193, ATOM_REL, 0},
    /* Misc symbols */
    {"infty", 0x221E, ATOM_ORD, 0}, {"partial", 0x2202, ATOM_ORD, 0},
    {"nabla", 0x2207, ATOM_ORD, 0}, {"forall", 0x2200, ATOM_ORD, 0},
    {"exists", 0x2203, ATOM_ORD, 0}, {"nexists", 0x2204, ATOM_ORD, 0},
    {"emptyset", 0x2205, ATOM_ORD, 0}, {"varnothing", 0x2205, ATOM_ORD, 0},
    {"neg", 0x00AC, ATOM_ORD, 0}, {"lnot", 0x00AC, ATOM_ORD, 0},
    {"cdots", 0x22EF, ATOM_ORD, 0}, {"ldots", 0x2026, ATOM_ORD, 0},
    {"dots", 0x2026, ATOM_ORD, 0}, {"vdots", 0x22EE, ATOM_ORD, 0},
    {"ddots", 0x22F1, ATOM_ORD, 0}, {"angle", 0x2220, ATOM_ORD, 0},
    {"triangle", 0x25B3, ATOM_ORD, 0}, {"therefore", 0x2234, ATOM_ORD, 0},
    {"because", 0x2235, ATOM_ORD, 0}, {"hbar", 0x210F, ATOM_ORD, 0},
    {"ell", 0x2113, ATOM_ORD, 0}, {"Re", 0x211C, ATOM_ORD, 0},
    {"Im", 0x2111, ATOM_ORD, 0}, {"aleph", 0x2135, ATOM_ORD, 0},
    {"prime", 0x2032, ATOM_ORD, 0}, {"degree", 0x00B0, ATOM_ORD, 0},
    {"langle", 0x27E8, ATOM_OPEN, 0}, {"rangle", 0x27E9, ATOM_CLOSE, 0},
    {"lfloor", 0x230A, ATOM_OPEN, 0}, {"rfloor", 0x230B, ATOM_CLOSE, 0},
    {"lceil", 0x2308, ATOM_OPEN, 0}, {"rceil", 0x2309, ATOM_CLOSE, 0},
    {"lbrace", L'{', ATOM_OPEN, 0}, {"rbrace", L'}', ATOM_CLOSE, 0},
    {"Vert", 0x2016, ATOM_ORD, 0}, {"vert", L'|', ATOM_ORD, 0},
    {NULL, 0, 0, 0}
};

/* Standard upright math function names */
static const char* const MATH_FUNCS[] = {
    "sin","cos","tan","cot","sec","csc","arcsin","arccos","arctan",
    "sinh","cosh","tanh","coth","log","ln","lg","exp","det","dim",
    "gcd","hom","ker","arg","deg","Pr","mod","bmod","sgn","tr","rank",
    NULL
};

/* Upright operators that take stacked limits in display mode */
static const char* const MATH_LIMIT_OPS[] = {
    "lim","limsup","liminf","max","min","sup","inf","argmax","argmin",NULL
};

static WCHAR map_blackboard(WCHAR c) {
    switch (c) {
        case L'C': return 0x2102;
        case L'H': return 0x210D;
        case L'N': return 0x2115;
        case L'P': return 0x2119;
        case L'Q': return 0x211A;
        case L'R': return 0x211D;
        case L'Z': return 0x2124;
        default:   return c;
    }
}

static int parse_row(MathParser* p, const char* stop_env, int stop_right, int stop_amp_nl);
static int parse_atom(MathParser* p);

static WCHAR parse_delim_token(MathParser* p) {
    mp_skip_ws(p);
    if (p->pos >= p->len) return 0;
    if (p->s[p->pos] == L'.') { p->pos++; return 0; }
    if (p->s[p->pos] == L'\\') {
        size_t cs, ce;
        p->pos++;
        if (p->pos >= p->len) return 0;
        if (!is_ascii_alpha(p->s[p->pos])) {
            WCHAR c = p->s[p->pos++];
            return (c == L'{' || c == L'}' || c == L'|') ? c : c;
        }
        cs = p->pos;
        while (p->pos < p->len && is_ascii_alpha(p->s[p->pos])) p->pos++;
        ce = p->pos;
        if (match_cmd(p->s + cs, ce - cs, "lbrace")) return L'{';
        if (match_cmd(p->s + cs, ce - cs, "rbrace")) return L'}';
        if (match_cmd(p->s + cs, ce - cs, "langle")) return 0x27E8;
        if (match_cmd(p->s + cs, ce - cs, "rangle")) return 0x27E9;
        if (match_cmd(p->s + cs, ce - cs, "lfloor")) return 0x230A;
        if (match_cmd(p->s + cs, ce - cs, "rfloor")) return 0x230B;
        if (match_cmd(p->s + cs, ce - cs, "lceil"))  return 0x2308;
        if (match_cmd(p->s + cs, ce - cs, "rceil"))  return 0x2309;
        if (match_cmd(p->s + cs, ce - cs, "vert"))   return L'|';
        if (match_cmd(p->s + cs, ce - cs, "Vert"))   return 0x2016;
        return 0;
    }
    return p->s[p->pos++];
}

/* Read raw {...} text (for \begin{env}, \end{env}, \text{...}) */
static void read_brace_raw(MathParser* p, const WCHAR** out_ptr, size_t* out_len) {
    mp_skip_ws(p);
    *out_ptr = NULL;
    *out_len = 0;
    if (p->pos >= p->len || p->s[p->pos] != L'{') return;
    p->pos++;
    {
        size_t start = p->pos;
        int depth = 1;
        while (p->pos < p->len && depth > 0) {
            if (p->s[p->pos] == L'\\' && p->pos + 1 < p->len) { p->pos += 2; continue; }
            if (p->s[p->pos] == L'{') depth++;
            else if (p->s[p->pos] == L'}') {
                depth--;
                if (depth == 0) break;
            }
            p->pos++;
        }
        *out_ptr = p->s + start;
        *out_len = p->pos - start;
        if (p->pos < p->len && p->s[p->pos] == L'}') p->pos++;
    }
}

static int parse_group_or_atom(MathParser* p) {
    mp_skip_ws(p);
    if (p->pos >= p->len) return mp_alloc(p, MN_EMPTY);
    if (p->s[p->pos] == L'{') {
        int r;
        p->pos++;
        p->depth++;
        r = parse_row(p, NULL, 0, 0);
        p->depth--;
        if (p->pos < p->len && p->s[p->pos] == L'}') p->pos++;
        return r;
    }
    return parse_atom(p);
}

static int parse_matrix_env(MathParser* p, const char* env_name, WCHAR dl, WCHAR dr) {
    int m = mp_alloc(p, MN_MATRIX);
    int rows = 0, max_cols = 0, cur_cols = 0;
    if (m < 0) return -1;
    p->nodes[m].delim_l = dl;
    p->nodes[m].delim_r = dr;

    /* Collect cells in temporary row-major lists; pad uneven rows later */
    p->depth++;
    while (p->pos < p->len) {
        int cell = parse_row(p, env_name, 0, 1);
        mp_add_child(p, m, cell);
        cur_cols++;

        mp_skip_ws(p);
        if (p->pos < p->len && p->s[p->pos] == L'&') {
            p->pos++;
            continue;
        }
        if (p->pos + 1 < p->len && p->s[p->pos] == L'\\' && p->s[p->pos + 1] == L'\\') {
            p->pos += 2;
            /* Skip optional [spacing] after \\ */
            mp_skip_ws(p);
            if (p->pos < p->len && p->s[p->pos] == L'[') {
                while (p->pos < p->len && p->s[p->pos] != L']') p->pos++;
                if (p->pos < p->len) p->pos++;
            }
            if (cur_cols > max_cols) max_cols = cur_cols;
            rows++;
            cur_cols = 0;
            continue;
        }
        /* Reached \end{env} or EOF */
        if (cur_cols > max_cols) max_cols = cur_cols;
        rows++;
        break;
    }
    p->depth--;

    /* Consume \end{env} if present */
    mp_skip_ws(p);
    if (p->pos + 4 <= p->len && p->s[p->pos] == L'\\' &&
        p->s[p->pos + 1] == L'e' && p->s[p->pos + 2] == L'n' && p->s[p->pos + 3] == L'd') {
        const WCHAR* ep; size_t el;
        p->pos += 4;
        read_brace_raw(p, &ep, &el);
    }

    p->nodes[m].mat_rows = rows > 0 ? rows : 1;
    p->nodes[m].mat_cols = max_cols > 0 ? max_cols : 1;
    return m;
}

static int parse_command(MathParser* p) {
    size_t cs, ce, clen;
    p->pos++; /* skip '\' */
    if (p->pos >= p->len) return mp_alloc(p, MN_EMPTY);

    /* Single-character escaped symbol / spacing command */
    if (!is_ascii_alpha(p->s[p->pos])) {
        WCHAR c = p->s[p->pos++];
        if (c == L',') { int n = mp_alloc(p, MN_SPACE); if (n >= 0) p->nodes[n].space_mu = 3; return n; }
        if (c == L':') { int n = mp_alloc(p, MN_SPACE); if (n >= 0) p->nodes[n].space_mu = 4; return n; }
        if (c == L';') { int n = mp_alloc(p, MN_SPACE); if (n >= 0) p->nodes[n].space_mu = 5; return n; }
        if (c == L' ') { int n = mp_alloc(p, MN_SPACE); if (n >= 0) p->nodes[n].space_mu = 6; return n; }
        if (c == L'!') { int n = mp_alloc(p, MN_SPACE); if (n >= 0) p->nodes[n].space_mu = -2; return n; }
        if (c == L'{') return mp_make_char(p, L'{', ATOM_OPEN, 0);
        if (c == L'}') return mp_make_char(p, L'}', ATOM_CLOSE, 0);
        if (c == L'|') return mp_make_char(p, 0x2016, ATOM_ORD, 0);
        if (c == L'\\') { int n = mp_alloc(p, MN_SPACE); if (n >= 0) p->nodes[n].space_mu = 18; return n; }
        return mp_make_char(p, c, ATOM_ORD, 0);
    }

    cs = p->pos;
    while (p->pos < p->len && is_ascii_alpha(p->s[p->pos])) p->pos++;
    ce = p->pos;
    clen = ce - cs;

    /* Spacing commands */
    if (match_cmd(p->s + cs, clen, "quad"))  { int n = mp_alloc(p, MN_SPACE); if (n >= 0) p->nodes[n].space_mu = 18; return n; }
    if (match_cmd(p->s + cs, clen, "qquad")) { int n = mp_alloc(p, MN_SPACE); if (n >= 0) p->nodes[n].space_mu = 36; return n; }
    if (match_cmd(p->s + cs, clen, "enspace")) { int n = mp_alloc(p, MN_SPACE); if (n >= 0) p->nodes[n].space_mu = 9; return n; }
    if (match_cmd(p->s + cs, clen, "limits") || match_cmd(p->s + cs, clen, "nolimits") ||
        match_cmd(p->s + cs, clen, "displaystyle") || match_cmd(p->s + cs, clen, "textstyle") ||
        match_cmd(p->s + cs, clen, "big") || match_cmd(p->s + cs, clen, "Big") ||
        match_cmd(p->s + cs, clen, "bigg") || match_cmd(p->s + cs, clen, "Bigg") ||
        match_cmd(p->s + cs, clen, "bigl") || match_cmd(p->s + cs, clen, "bigr") ||
        match_cmd(p->s + cs, clen, "Bigl") || match_cmd(p->s + cs, clen, "Bigr")) {
        return mp_alloc(p, MN_EMPTY);
    }

    /* Fractions & Binomial */
    if (match_cmd(p->s + cs, clen, "frac") || match_cmd(p->s + cs, clen, "dfrac") ||
        match_cmd(p->s + cs, clen, "tfrac") || match_cmd(p->s + cs, clen, "cfrac") ||
        match_cmd(p->s + cs, clen, "binom") || match_cmd(p->s + cs, clen, "dbinom")) {
        int is_binom = (p->s[cs] == L'b' || (clen >= 2 && p->s[cs + 1] == L'b'));
        int num = parse_group_or_atom(p);
        int den = parse_group_or_atom(p);
        int fn = mp_alloc(p, MN_FRAC);
        if (fn >= 0) {
            p->nodes[fn].flags = is_binom ? 1 : 0;
            mp_add_child(p, fn, num);
            mp_add_child(p, fn, den);
        }
        if (is_binom) {
            int dn = mp_alloc(p, MN_DELIM);
            if (dn >= 0) {
                p->nodes[dn].delim_l = L'(';
                p->nodes[dn].delim_r = L')';
                mp_add_child(p, dn, fn);
                return dn;
            }
        }
        return fn;
    }

    /* Square root: \sqrt[n]{x} or \sqrt{x} */
    if (match_cmd(p->s + cs, clen, "sqrt")) {
        int opt = -1, rad, sn;
        mp_skip_ws(p);
        if (p->pos < p->len && p->s[p->pos] == L'[') {
            size_t saved_end = p->len;
            size_t k = p->pos + 1;
            int br = 1;
            while (k < p->len && br > 0) {
                if (p->s[k] == L'[') br++;
                else if (p->s[k] == L']') br--;
                k++;
            }
            p->pos++;
            p->len = (br == 0) ? (k - 1) : k;
            p->depth++;
            opt = parse_row(p, NULL, 0, 0);
            p->depth--;
            p->len = saved_end;
            p->pos = k;
        }
        rad = parse_group_or_atom(p);
        sn = mp_alloc(p, MN_SQRT);
        if (sn >= 0) {
            mp_add_child(p, sn, rad);
            if (opt >= 0) mp_add_child(p, sn, opt);
        }
        return sn;
    }

    /* Auto-sizing delimiters: \left ... \right */
    if (match_cmd(p->s + cs, clen, "left")) {
        WCHAR dl = parse_delim_token(p);
        int inner, dn;
        WCHAR dr = 0;
        p->depth++;
        inner = parse_row(p, NULL, 1, 0);
        p->depth--;
        /* Consume \right<delim> */
        mp_skip_ws(p);
        if (p->pos + 6 <= p->len && p->s[p->pos] == L'\\' &&
            match_cmd(p->s + p->pos + 1, 5, "right")) {
            p->pos += 6;
            dr = parse_delim_token(p);
        }
        dn = mp_alloc(p, MN_DELIM);
        if (dn >= 0) {
            p->nodes[dn].delim_l = dl;
            p->nodes[dn].delim_r = dr;
            mp_add_child(p, dn, inner);
        }
        return dn;
    }

    /* Accents, Overlines, Boxed, Cancel, Braces & Phantom */
    {
        uint8_t acc = 0;
        if (match_cmd(p->s + cs, clen, "bar")) acc = ACC_BAR;
        else if (match_cmd(p->s + cs, clen, "overline")) acc = ACC_OVERLINE;
        else if (match_cmd(p->s + cs, clen, "underline")) acc = ACC_UNDERLINE;
        else if (match_cmd(p->s + cs, clen, "hat") || match_cmd(p->s + cs, clen, "widehat")) acc = ACC_HAT;
        else if (match_cmd(p->s + cs, clen, "tilde") || match_cmd(p->s + cs, clen, "widetilde")) acc = ACC_TILDE;
        else if (match_cmd(p->s + cs, clen, "vec") || match_cmd(p->s + cs, clen, "overrightarrow")) acc = ACC_VEC;
        else if (match_cmd(p->s + cs, clen, "dot")) acc = ACC_DOT;
        else if (match_cmd(p->s + cs, clen, "ddot")) acc = ACC_DDOT;
        else if (match_cmd(p->s + cs, clen, "boxed")) acc = ACC_BOXED;
        else if (match_cmd(p->s + cs, clen, "cancel") || match_cmd(p->s + cs, clen, "bcancel")) acc = ACC_CANCEL;
        else if (match_cmd(p->s + cs, clen, "overbrace")) acc = ACC_OVERBRACE;
        else if (match_cmd(p->s + cs, clen, "underbrace")) acc = ACC_UNDERBRACE;
        else if (match_cmd(p->s + cs, clen, "phantom")) acc = ACC_PHANTOM;
        if (acc) {
            int inner = parse_group_or_atom(p);
            int an = mp_alloc(p, MN_ACCENT);
            if (an >= 0) {
                p->nodes[an].accent = acc;
                mp_add_child(p, an, inner);
            }
            return an;
        }
    }

    /* \overset{top}{base} and \underset{bot}{base} */
    if (match_cmd(p->s + cs, clen, "overset") || match_cmd(p->s + cs, clen, "underset")) {
        int is_over = match_cmd(p->s + cs, clen, "overset");
        int scr  = parse_group_or_atom(p);
        int base = parse_group_or_atom(p);
        int sn   = mp_alloc(p, MN_SCRIPTS);
        if (sn >= 0) {
            p->nodes[sn].flags = 2; /* force stacked limits */
            mp_add_child(p, sn, base);
            mp_add_child(p, sn, is_over ? mp_alloc(p, MN_EMPTY) : scr);
            mp_add_child(p, sn, is_over ? scr : mp_alloc(p, MN_EMPTY));
        }
        return sn;
    }

    /* \textcolor{color}{expr} */
    if (match_cmd(p->s + cs, clen, "textcolor")) {
        const WCHAR* cp; size_t cl;
        COLORREF col = RGB(201, 42, 42);
        int inner, an;
        read_brace_raw(p, &cp, &cl);
        if (cp && cl > 0) diag_parse_color(cp, cl, &col);
        inner = parse_group_or_atom(p);
        an = mp_alloc(p, MN_ACCENT);
        if (an >= 0) {
            p->nodes[an].accent   = ACC_COLOR;
            p->nodes[an].space_mu = (int)col;
            mp_add_child(p, an, inner);
        }
        return an;
    }

    /* \tag{N} -> spaced (N) equation tag */
    if (match_cmd(p->s + cs, clen, "tag")) {
        const WCHAR* tp; size_t tl;
        WCHAR buf[32];
        int rn;
        read_brace_raw(p, &tp, &tl);
        xp_wcscpy_s(buf, 32, L"(");
        if (tp && tl > 0) {
            size_t c = tl < 28 ? tl : 28;
            memcpy(buf + 1, tp, c * sizeof(WCHAR));
            buf[1 + c] = 0;
        }
        xp_wcscat_s(buf, 32, L")");
        rn = mp_alloc(p, MN_ROW);
        if (rn >= 0) {
            int sp = mp_alloc(p, MN_SPACE);
            if (sp >= 0) { p->nodes[sp].space_mu = 36; mp_add_child(p, rn, sp); }
            mp_add_child(p, rn, mp_make_atom(p, buf, xp_wcslen(buf), ATOM_ORD, MF_SANS));
        }
        return rn;
    }

    /* Layout hint directives consumed cleanly */
    if (match_cmd(p->s + cs, clen, "displaystyle") || match_cmd(p->s + cs, clen, "textstyle") ||
        match_cmd(p->s + cs, clen, "scriptstyle") || match_cmd(p->s + cs, clen, "limits") ||
        match_cmd(p->s + cs, clen, "nolimits")) {
        return mp_alloc(p, MN_EMPTY);
    }

    /* Text & Style commands */
    if (match_cmd(p->s + cs, clen, "text") || match_cmd(p->s + cs, clen, "textrm") ||
        match_cmd(p->s + cs, clen, "operatorname") || match_cmd(p->s + cs, clen, "mbox")) {
        const WCHAR* tp; size_t tl;
        read_brace_raw(p, &tp, &tl);
        if (tp && tl > 0) {
            return mp_make_atom(p, tp, tl, ATOM_ORD, MF_SANS);
        }
        return mp_alloc(p, MN_EMPTY);
    }

    if (match_cmd(p->s + cs, clen, "mathrm") || match_cmd(p->s + cs, clen, "mathbf") ||
        match_cmd(p->s + cs, clen, "boldsymbol") || match_cmd(p->s + cs, clen, "mathbb") ||
        match_cmd(p->s + cs, clen, "mathit") || match_cmd(p->s + cs, clen, "mathcal") ||
        match_cmd(p->s + cs, clen, "mathsf") || match_cmd(p->s + cs, clen, "mathtt")) {
        int prev = p->style_override;
        int res;
        if (match_cmd(p->s + cs, clen, "mathbf") || match_cmd(p->s + cs, clen, "boldsymbol")) p->style_override = 2;
        else if (match_cmd(p->s + cs, clen, "mathbb")) p->style_override = 3;
        else if (match_cmd(p->s + cs, clen, "mathit")) p->style_override = 4;
        else p->style_override = 1;
        res = parse_group_or_atom(p);
        p->style_override = prev;
        return res;
    }

    /* \begin{...} environments (matrices, cases, aligned) */
    if (match_cmd(p->s + cs, clen, "begin")) {
        const WCHAR* ep; size_t el;
        read_brace_raw(p, &ep, &el);
        if (ep && el > 0) {
            if (match_cmd(ep, el, "pmatrix")) return parse_matrix_env(p, "pmatrix", L'(', L')');
            if (match_cmd(ep, el, "bmatrix")) return parse_matrix_env(p, "bmatrix", L'[', L']');
            if (match_cmd(ep, el, "Bmatrix")) return parse_matrix_env(p, "Bmatrix", L'{', L'}');
            if (match_cmd(ep, el, "vmatrix")) return parse_matrix_env(p, "vmatrix", L'|', L'|');
            if (match_cmd(ep, el, "Vmatrix")) return parse_matrix_env(p, "Vmatrix", 0x2016, 0x2016);
            if (match_cmd(ep, el, "cases"))   return parse_matrix_env(p, "cases",   L'{', 0);
            if (match_cmd(ep, el, "matrix"))  return parse_matrix_env(p, "matrix",  0, 0);
            if (match_cmd(ep, el, "aligned") || match_cmd(ep, el, "align") ||
                match_cmd(ep, el, "align*") || match_cmd(ep, el, "gathered") ||
                match_cmd(ep, el, "gather") || match_cmd(ep, el, "split") ||
                match_cmd(ep, el, "array")) {
                /* Skip optional {ccc} alignment spec for array */
                if (match_cmd(ep, el, "array")) {
                    const WCHAR* ap; size_t al;
                    read_brace_raw(p, &ap, &al);
                }
                return parse_matrix_env(p, "aligned", 0, 0);
            }
        }
        return mp_alloc(p, MN_EMPTY);
    }

    /* Limit operators (lim, max, min, sup, inf) */
    {
        int i;
        for (i = 0; MATH_LIMIT_OPS[i] != NULL; i++) {
            if (match_cmd(p->s + cs, clen, MATH_LIMIT_OPS[i])) {
                return mp_make_atom(p, p->s + cs, clen, ATOM_OP, MF_BIGOP);
            }
        }
        for (i = 0; MATH_FUNCS[i] != NULL; i++) {
            if (match_cmd(p->s + cs, clen, MATH_FUNCS[i])) {
                return mp_make_atom(p, p->s + cs, clen, ATOM_OP, 0);
            }
        }
    }

    /* Named symbols */
    {
        int i;
        for (i = 0; MATH_SYMS[i].name != NULL; i++) {
            if (match_cmd(p->s + cs, clen, MATH_SYMS[i].name)) {
                return mp_make_char(p, MATH_SYMS[i].ch, MATH_SYMS[i].cls, MATH_SYMS[i].flags);
            }
        }
    }

    /* Fallback: render unknown command name upright */
    return mp_make_atom(p, p->s + cs, clen, ATOM_ORD, 0);
}

static int parse_atom(MathParser* p) {
    WCHAR c;
    mp_skip_ws(p);
    if (p->pos >= p->len || p->depth >= MATH_MAX_DEPTH) return mp_alloc(p, MN_EMPTY);

    c = p->s[p->pos];
    if (c == L'\\') return parse_command(p);
    if (c == L'{')  return parse_group_or_atom(p);

    p->pos++;
    if (c == L'-') return mp_make_char(p, 0x2212, ATOM_BIN, 0); /* mathematical minus U+2212 */
    if (c == L'+') return mp_make_char(p, L'+', ATOM_BIN, 0);
    if (c == L'*') return mp_make_char(p, 0x2217, ATOM_BIN, 0);
    if (c == L'=' || c == L'<' || c == L'>') return mp_make_char(p, c, ATOM_REL, 0);
    if (c == L'(' || c == L'[') return mp_make_char(p, c, ATOM_OPEN, 0);
    if (c == L')' || c == L']') return mp_make_char(p, c, ATOM_CLOSE, 0);
    if (c == L',' || c == L';') return mp_make_char(p, c, ATOM_PUNCT, 0);
    if (c == L'\'') return mp_make_char(p, 0x2032, ATOM_ORD, 0);

    if (is_ascii_alpha(c)) {
        if (p->style_override == 3) return mp_make_char(p, map_blackboard(c), ATOM_ORD, 0);
        if (p->style_override == 2) return mp_make_char(p, c, ATOM_ORD, MF_BOLD);
        if (p->style_override == 1) return mp_make_char(p, c, ATOM_ORD, 0);
        return mp_make_char(p, c, ATOM_ORD, MF_ITALIC);
    }
    if (c >= L'0' && c <= L'9') {
        uint8_t fl = (p->style_override == 2) ? MF_BOLD : 0;
        return mp_make_char(p, c, ATOM_ORD, fl);
    }
    if (c >= 0x2E80) {
        return mp_make_char(p, c, ATOM_ORD, MF_SANS);
    }
    return mp_make_char(p, c, ATOM_ORD, 0);
}

static int parse_scripted_atom(MathParser* p) {
    int base = parse_atom(p);
    int sub = -1, sup = -1;

    for (;;) {
        mp_skip_ws(p);
        if (p->pos >= p->len) break;
        if (p->s[p->pos] == L'_' && sub < 0) {
            p->pos++;
            sub = parse_group_or_atom(p);
        } else if (p->s[p->pos] == L'^' && sup < 0) {
            p->pos++;
            sup = parse_group_or_atom(p);
        } else {
            break;
        }
    }
    if (sub >= 0 || sup >= 0) {
        int sn = mp_alloc(p, MN_SCRIPTS);
        if (sn >= 0) {
            mp_add_child(p, sn, base);
            mp_add_child(p, sn, sub >= 0 ? sub : mp_alloc(p, MN_EMPTY));
            mp_add_child(p, sn, sup >= 0 ? sup : mp_alloc(p, MN_EMPTY));
            return sn;
        }
    }
    return base;
}

static int parse_row(MathParser* p, const char* stop_env, int stop_right, int stop_amp_nl) {
    int row = mp_alloc(p, MN_ROW);
    if (row < 0) return -1;

    while (p->pos < p->len) {
        mp_skip_ws(p);
        if (p->pos >= p->len) break;

        if (p->s[p->pos] == L'}') break;
        if (stop_amp_nl && p->s[p->pos] == L'&') break;
        if (stop_amp_nl && p->pos + 1 < p->len && p->s[p->pos] == L'\\' && p->s[p->pos + 1] == L'\\') break;

        if (stop_right && p->pos + 6 <= p->len && p->s[p->pos] == L'\\' &&
            match_cmd(p->s + p->pos + 1, 5, "right") &&
            (p->pos + 6 == p->len || !is_ascii_alpha(p->s[p->pos + 6]))) {
            break;
        }
        if (stop_env && p->pos + 4 <= p->len && p->s[p->pos] == L'\\' &&
            match_cmd(p->s + p->pos + 1, 3, "end") &&
            (p->pos + 4 == p->len || !is_ascii_alpha(p->s[p->pos + 4]))) {
            break;
        }

        /* Handle stray leading ^ or _ gracefully by attaching to empty base */
        if (p->s[p->pos] == L'^' || p->s[p->pos] == L'_') {
            int sn = mp_alloc(p, MN_SCRIPTS);
            int sub = -1, sup = -1;
            if (p->s[p->pos] == L'_') { p->pos++; sub = parse_group_or_atom(p); }
            else { p->pos++; sup = parse_group_or_atom(p); }
            if (sn >= 0) {
                mp_add_child(p, sn, mp_alloc(p, MN_EMPTY));
                mp_add_child(p, sn, sub >= 0 ? sub : mp_alloc(p, MN_EMPTY));
                mp_add_child(p, sn, sup >= 0 ? sup : mp_alloc(p, MN_EMPTY));
                mp_add_child(p, row, sn);
            }
            continue;
        }

        {
            int item = parse_scripted_atom(p);
            if (item >= 0) mp_add_child(p, row, item);
        }
    }
    return row;
}

/* =========================================================================
 * 2D TeX Box Layout Engine
 * ========================================================================= */
static const CachedFont* math_get_font(FontCache* fc, HDC hdc, int logical_px, uint8_t flags) {
    int fam = (flags & MF_SANS) ? 0 : 2;
    int bold = (flags & MF_BOLD) ? 1 : 0;
    int ital = (flags & MF_ITALIC) ? 1 : 0;
    if (logical_px < 9) logical_px = 9;
    return font_cache_get(fc, hdc, fam, logical_px, bold, ital, 0, 0);
}

static int node_atom_class(const MathParser* p, int idx) {
    const MathNode* n;
    if (idx < 0) return ATOM_ORD;
    n = &p->nodes[idx];
    if (n->type == MN_ATOM) return n->atom_class;
    if (n->type == MN_SCRIPTS && n->child_count > 0) return node_atom_class(p, n->children[0]);
    if (n->type == MN_DELIM) return ATOM_ORD;
    return ATOM_ORD;
}

/* TeX inter-atom spacing in device pixels */
static int pair_space_px(FontCache* fc, int base_px, int prev_cls, int cur_cls) {
    int mu = 0;
    if (prev_cls < 0) return 0;
    if (cur_cls == ATOM_REL || prev_cls == ATOM_REL) {
        if (prev_cls != ATOM_OPEN && cur_cls != ATOM_CLOSE && cur_cls != ATOM_PUNCT) mu = 5;
    } else if (cur_cls == ATOM_BIN || prev_cls == ATOM_BIN) {
        if (prev_cls != ATOM_OPEN && prev_cls != ATOM_BIN && prev_cls != ATOM_REL &&
            prev_cls != ATOM_PUNCT && cur_cls != ATOM_CLOSE) {
            mu = 4;
        }
    } else if (prev_cls == ATOM_PUNCT) {
        mu = 4;
    } else if (prev_cls == ATOM_OP && (cur_cls == ATOM_ORD || cur_cls == ATOM_OP)) {
        mu = 3;
    }
    return mu > 0 ? MulDiv(font_scale_px(fc, base_px), mu, 18) : 0;
}

static int is_unary_minus(int prev_cls) {
    return (prev_cls < 0 || prev_cls == ATOM_BIN || prev_cls == ATOM_REL ||
            prev_cls == ATOM_OPEN || prev_cls == ATOM_PUNCT || prev_cls == ATOM_OP);
}

static void layout_node(MathParser* p, int idx, HDC hdc, FontCache* fc, int logical_px, int is_display) {
    MathNode* n;
    int dev_px, base_a, base_d, axis;

    if (idx < 0) return;
    n = &p->nodes[idx];
    n->font_px = logical_px;
    dev_px = font_scale_px(fc, logical_px);
    if (dev_px < 8) dev_px = 8;
    base_a = dev_px * 76 / 100;
    base_d = dev_px * 24 / 100;
    axis   = dev_px * 30 / 100;

    switch (n->type) {
        case MN_EMPTY:
            n->w = 0; n->ascent = 0; n->descent = 0;
            break;

        case MN_SPACE:
            n->w = MulDiv(dev_px, n->space_mu, 18);
            n->ascent = 0; n->descent = 0;
            break;

        case MN_ATOM: {
            int eff_px = logical_px;
            int eff_dev;
            const CachedFont* cf;
            const WCHAR* txt = n->ext_text ? n->ext_text : n->text;
            int tlen = n->ext_text ? (int)n->ext_len : (int)n->text_len;
            SIZE sz = {0, 0};
            HGDIOBJ of;

            if (is_display && (n->flags & MF_BIGOP) && tlen == 1) eff_px = logical_px * 155 / 100;
            else if (is_display && (n->flags & MF_INTOP)) eff_px = logical_px * 165 / 100;
            else if (!is_display && (n->flags & MF_INTOP)) eff_px = logical_px * 120 / 100;

            n->font_px = eff_px;
            eff_dev = font_scale_px(fc, eff_px);
            if (eff_dev < 8) eff_dev = 8;
            cf = math_get_font(fc, hdc, eff_px, n->flags);
            if (!(n->flags & MF_ITALIC) && tlen > 0) {
                int fw = cached_font_measure_fast(cf, txt, tlen);
                if (fw >= 0) {
                    sz.cx = fw;
                    goto atom_measured;
                }
            }
            of = SelectObject(hdc, cf->hfont);
            /* Resolve missing italic glyphs ONCE during layout instead of every paint frame! */
            if (tlen == 1 && (n->flags & MF_ITALIC)) {
                WORD gi = 0xFFFF;
                if (GetGlyphIndicesW(hdc, txt, 1, &gi, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR || gi == 0xFFFF) {
                    SelectObject(hdc, of);
                    n->flags &= (uint8_t)~MF_ITALIC;
                    cf = math_get_font(fc, hdc, eff_px, n->flags);
                    of = SelectObject(hdc, cf->hfont);
                }
            }
            if (tlen > 0) GetTextExtentPoint32W(hdc, txt, tlen, &sz);
            SelectObject(hdc, of);
atom_measured:

            /* Tight visual ink bounds independent of OpenType internal leading */
            n->w = sz.cx + ((n->flags & MF_ITALIC) ? (eff_dev / 14 + 1) : 0);
            if ((n->flags & (MF_BIGOP | MF_INTOP)) && tlen == 1) {
                /* Center big operator ink vertically on math axis */
                int ink_h = eff_dev * 92 / 100;
                int half  = ink_h / 2;
                int ink_top_off = cf->tm_ascent - (eff_dev * 78 / 100);
                n->ascent  = axis + half;
                n->descent = half - axis;
                if (n->descent < 2) n->descent = 2;
                n->aux_y   = -(axis + half) - ink_top_off;
            } else {
                int cap_a = eff_dev * 76 / 100;
                int cap_d = eff_dev * 24 / 100;
                n->ascent  = cap_a;
                n->descent = cap_d;
            }
            break;
        }

        case MN_ROW: {
            int i, x = 0, max_a = base_a, max_d = base_d;
            int prev_cls = -1;
            for (i = 0; i < n->child_count; i++) {
                int ci = n->children[i];
                MathNode* ch = &p->nodes[ci];
                int cur_cls = node_atom_class(p, ci);
                if (cur_cls == ATOM_BIN && is_unary_minus(prev_cls)) {
                    cur_cls = ATOM_ORD;
                    if (ch->type == MN_ATOM) ch->atom_class = ATOM_ORD;
                }
                if (ch->type != MN_EMPTY && ch->type != MN_SPACE) {
                    x += pair_space_px(fc, logical_px, prev_cls, cur_cls);
                }
                layout_node(p, ci, hdc, fc, logical_px, is_display);
                ch->pos_x = x;
                x += ch->w;
                if (ch->ascent > max_a) max_a = ch->ascent;
                if (ch->descent > max_d) max_d = ch->descent;
                if (ch->type != MN_EMPTY && ch->type != MN_SPACE) prev_cls = cur_cls;
            }
            n->w = x;
            n->ascent = max_a;
            n->descent = max_d;
            break;
        }

        case MN_FRAC: {
            int num_i = (n->child_count > 0) ? n->children[0] : -1;
            int den_i = (n->child_count > 1) ? n->children[1] : -1;
            int sub_px = is_display ? (logical_px * 86 / 100) : (logical_px * 74 / 100);
            int pad_x = font_scale_px(fc, 3);
            int gap = font_scale_px(fc, is_display ? 3 : 2);
            int rule_t = (font_scale_px(fc, 1) > 1) ? font_scale_px(fc, 1) : 1;
            int nw, dw, bw, nh, dh;

            layout_node(p, num_i, hdc, fc, sub_px, 0);
            layout_node(p, den_i, hdc, fc, sub_px, 0);

            nw = (num_i >= 0) ? p->nodes[num_i].w : 0;
            dw = (den_i >= 0) ? p->nodes[den_i].w : 0;
            nh = (num_i >= 0) ? (p->nodes[num_i].ascent + p->nodes[num_i].descent) : 0;
            dh = (den_i >= 0) ? (p->nodes[den_i].ascent + p->nodes[den_i].descent) : 0;

            bw = (nw > dw ? nw : dw) + pad_x * 2;
            n->w       = bw + font_scale_px(fc, 4);
            n->ascent  = axis + rule_t + gap + nh;
            n->descent = (gap + dh) - axis;
            if (n->descent < 2) n->descent = 2;
            n->aux_w   = bw;
            n->aux_y   = axis;
            n->aux_h   = gap;
            break;
        }

        case MN_SQRT: {
            int rad_i = (n->child_count > 0) ? n->children[0] : -1;
            int idx_i = (n->child_count > 1) ? n->children[1] : -1;
            int rad_w, rad_a, rad_d, hook_w, pad_top, idx_w = 0;

            layout_node(p, rad_i, hdc, fc, logical_px, is_display);
            rad_w = (rad_i >= 0) ? p->nodes[rad_i].w : font_scale_px(fc, 8);
            rad_a = (rad_i >= 0) ? p->nodes[rad_i].ascent : base_a;
            rad_d = (rad_i >= 0) ? p->nodes[rad_i].descent : base_d;

            hook_w  = font_scale_px(fc, 10) + (rad_a + rad_d) / 8;
            pad_top = font_scale_px(fc, 3);

            if (idx_i >= 0) {
                layout_node(p, idx_i, hdc, fc, logical_px * 60 / 100, 0);
                idx_w = p->nodes[idx_i].w;
                if (idx_w > hook_w / 2) hook_w += (idx_w - hook_w / 2);
            }

            n->aux_w   = hook_w;
            n->aux_h   = pad_top;
            n->w       = hook_w + rad_w + font_scale_px(fc, 3);
            n->ascent  = rad_a + pad_top;
            n->descent = rad_d + font_scale_px(fc, 1);
            break;
        }

        case MN_SCRIPTS: {
            int base_i = (n->child_count > 0) ? n->children[0] : -1;
            int sub_i  = (n->child_count > 1) ? n->children[1] : -1;
            int sup_i  = (n->child_count > 2) ? n->children[2] : -1;
            int has_sub = (sub_i >= 0 && p->nodes[sub_i].type != MN_EMPTY);
            int has_sup = (sup_i >= 0 && p->nodes[sup_i].type != MN_EMPTY);
            int scr_px = logical_px * 68 / 100;
            MathNode* bn;
            int stacked_limits = 0;

            layout_node(p, base_i, hdc, fc, logical_px, is_display);
            if (has_sub) layout_node(p, sub_i, hdc, fc, scr_px, 0);
            if (has_sup) layout_node(p, sup_i, hdc, fc, scr_px, 0);

            bn = (base_i >= 0) ? &p->nodes[base_i] : NULL;
            if (n->flags == 2 || (is_display && bn && bn->type == MN_ATOM && (bn->flags & MF_BIGOP)) ||
                (bn && bn->type == MN_ACCENT && (bn->accent == ACC_OVERBRACE || bn->accent == ACC_UNDERBRACE))) {
                stacked_limits = 1;
            }
            n->flags = (uint8_t)stacked_limits;

            if (stacked_limits) {
                int bw = bn->w;
                int sw = has_sub ? p->nodes[sub_i].w : 0;
                int pw = has_sup ? p->nodes[sup_i].w : 0;
                int max_w = bw;
                int gap = font_scale_px(fc, 2);
                if (sw > max_w) max_w = sw;
                if (pw > max_w) max_w = pw;
                n->w = max_w + font_scale_px(fc, 4);
                n->ascent  = bn->ascent + (has_sup ? (gap + p->nodes[sup_i].ascent + p->nodes[sup_i].descent) : 0);
                n->descent = bn->descent + (has_sub ? (gap + p->nodes[sub_i].ascent + p->nodes[sub_i].descent) : 0);
                n->aux_h   = gap;
            } else {
                int bw = bn ? bn->w : 0;
                int ba = bn ? bn->ascent : base_a;
                int bd = bn ? bn->descent : base_d;
                int sw = has_sub ? p->nodes[sub_i].w : 0;
                int pw = has_sup ? p->nodes[sup_i].w : 0;
                int is_int = (bn && bn->type == MN_ATOM && (bn->flags & MF_INTOP));
                int sup_shift = is_int ? (ba - (has_sup ? p->nodes[sup_i].ascent * 40 / 100 : 0)) : (ba * 55 / 100);
                int sub_shift = is_int ? (bd + (has_sub ? p->nodes[sub_i].ascent * 55 / 100 : 0)) : (dev_px * 28 / 100);
                int gap_x = font_scale_px(fc, 1);

                if (has_sup && !is_int && sup_shift < base_a * 48 / 100) {
                    sup_shift = base_a * 48 / 100;
                }
                if (has_sub && has_sup) {
                    int sup_bot = -sup_shift + p->nodes[sup_i].descent;
                    int sub_top =  sub_shift - p->nodes[sub_i].ascent;
                    if (sup_bot + 2 > sub_top) {
                        int delta = (sup_bot + 2 - sub_top + 1) / 2;
                        sup_shift += delta;
                        sub_shift += delta;
                    }
                }
                n->aux_x   = sup_shift;
                n->aux_y   = sub_shift;
                n->w       = bw + gap_x + (sw > pw ? sw : pw);
                n->ascent  = ba;
                n->descent = bd;
                if (has_sup && sup_shift + p->nodes[sup_i].ascent > n->ascent)
                    n->ascent = sup_shift + p->nodes[sup_i].ascent;
                if (has_sub && sub_shift + p->nodes[sub_i].descent > n->descent)
                    n->descent = sub_shift + p->nodes[sub_i].descent;
            }
            break;
        }

        case MN_DELIM: {
            int in_i = (n->child_count > 0) ? n->children[0] : -1;
            int dw_l, dw_r, in_w, in_a, in_d;
            layout_node(p, in_i, hdc, fc, logical_px, is_display);
            in_w = (in_i >= 0) ? p->nodes[in_i].w : 0;
            in_a = (in_i >= 0) ? p->nodes[in_i].ascent : base_a;
            in_d = (in_i >= 0) ? p->nodes[in_i].descent : base_d;
            {
                int total_h = in_a + in_d;
                int dw = font_scale_px(fc, 6) + total_h / 12;
                if (dw > font_scale_px(fc, 14)) dw = font_scale_px(fc, 14);
                dw_l = n->delim_l ? dw : 0;
                dw_r = n->delim_r ? dw : 0;
            }
            n->aux_x   = dw_l;
            n->aux_w   = dw_r;
            n->w       = dw_l + in_w + dw_r + font_scale_px(fc, 2);
            n->ascent  = in_a + font_scale_px(fc, 2);
            n->descent = in_d + font_scale_px(fc, 2);
            break;
        }

        case MN_ACCENT: {
            int in_i = (n->child_count > 0) ? n->children[0] : -1;
            int pad = font_scale_px(fc, (n->accent == ACC_HAT || n->accent == ACC_VEC || n->accent == ACC_TILDE ||
                                         n->accent == ACC_OVERBRACE || n->accent == ACC_UNDERBRACE) ? 6 : 4);
            layout_node(p, in_i, hdc, fc, logical_px, is_display);
            if (n->accent == ACC_BOXED) {
                int bx = font_scale_px(fc, 4);
                n->w       = ((in_i >= 0) ? p->nodes[in_i].w : 0) + bx * 2;
                n->ascent  = ((in_i >= 0) ? p->nodes[in_i].ascent : base_a) + bx;
                n->descent = ((in_i >= 0) ? p->nodes[in_i].descent : base_d) + bx;
                n->aux_h   = bx;
            } else if (n->accent == ACC_PHANTOM || n->accent == ACC_COLOR || n->accent == ACC_CANCEL) {
                n->w       = (in_i >= 0) ? p->nodes[in_i].w : 0;
                n->ascent  = (in_i >= 0) ? p->nodes[in_i].ascent : base_a;
                n->descent = (in_i >= 0) ? p->nodes[in_i].descent : base_d;
                n->aux_h   = 0;
            } else {
                int is_under = (n->accent == ACC_UNDERLINE || n->accent == ACC_UNDERBRACE);
                n->w       = (in_i >= 0) ? p->nodes[in_i].w : 0;
                n->ascent  = ((in_i >= 0) ? p->nodes[in_i].ascent : base_a) + (is_under ? 0 : pad);
                n->descent = ((in_i >= 0) ? p->nodes[in_i].descent : 0) + (is_under ? pad : 0);
                n->aux_h   = pad;
            }
            break;
        }

        case MN_MATRIX: {
            int rows = n->mat_rows, cols = n->mat_cols;
            int col_w[16], row_a[32], row_d[32];
            int r, c, total_w = 0, total_h = 0;
            int col_gap = font_scale_px(fc, 14);
            int row_gap = font_scale_px(fc, 6);
            int dw_l, dw_r;
            int sub_px = logical_px * 90 / 100;

            if (cols > 16) cols = 16;
            if (rows > 32) rows = 32;
            for (c = 0; c < cols; c++) col_w[c] = 0;
            for (r = 0; r < rows; r++) { row_a[r] = base_a; row_d[r] = base_d; }

            for (r = 0; r < rows; r++) {
                for (c = 0; c < cols; c++) {
                    int k = r * n->mat_cols + c;
                    if (k < n->child_count) {
                        int ci = n->children[k];
                        layout_node(p, ci, hdc, fc, sub_px, 0);
                        if (p->nodes[ci].w > col_w[c]) col_w[c] = p->nodes[ci].w;
                        if (p->nodes[ci].ascent > row_a[r]) row_a[r] = p->nodes[ci].ascent;
                        if (p->nodes[ci].descent > row_d[r]) row_d[r] = p->nodes[ci].descent;
                    }
                }
            }
            for (c = 0; c < cols; c++) total_w += col_w[c] + (c > 0 ? col_gap : 0);
            for (r = 0; r < rows; r++) total_h += row_a[r] + row_d[r] + (r > 0 ? row_gap : 0);

            {
                int dw = font_scale_px(fc, 8) + total_h / 12;
                if (dw > font_scale_px(fc, 16)) dw = font_scale_px(fc, 16);
                dw_l = n->delim_l ? dw : 0;
                dw_r = n->delim_r ? dw : 0;
            }
            n->aux_x   = dw_l;
            n->aux_w   = dw_r;
            n->aux_h   = total_h;
            n->w       = dw_l + total_w + dw_r + font_scale_px(fc, 6);
            n->ascent  = axis + total_h / 2 + font_scale_px(fc, 2);
            n->descent = total_h / 2 - axis + font_scale_px(fc, 2);
            if (n->descent < 2) n->descent = 2;
            break;
        }
    }
}

/* =========================================================================
 * Vector GDI Drawing Helpers for Stretchy Delimiters, Radicals & Accents
 * ========================================================================= */
static void draw_delim_vec(HDC hdc, WCHAR ch, int x, int y_top, int y_bot, int w, COLORREF col) {
    int h = y_bot - y_top;
    int mid = (y_top + y_bot) / 2;
    int pen_w = (h > 42) ? 2 : 1;
    HPEN pen = NULL;
    HGDIOBJ op;
    if (pen_w == 1) {
        op = SelectObject(hdc, GetStockObject(DC_PEN));
        SetDCPenColor(hdc, col);
    } else {
        pen = CreatePen(PS_SOLID, pen_w, col);
        op = SelectObject(hdc, pen);
    }

    if (ch == L'(') {
        POINT pts[5];
        int rx = x + w - 2;
        int lx = x + 2;
        pts[0].x = rx;           pts[0].y = y_top + 1;
        pts[1].x = lx + w / 4;   pts[1].y = y_top + h / 4;
        pts[2].x = lx;           pts[2].y = mid;
        pts[3].x = lx + w / 4;   pts[3].y = y_bot - h / 4;
        pts[4].x = rx;           pts[4].y = y_bot - 1;
        Polyline(hdc, pts, 5);
    } else if (ch == L')') {
        POINT pts[5];
        int lx = x + 2;
        int rx = x + w - 2;
        pts[0].x = lx;           pts[0].y = y_top + 1;
        pts[1].x = rx - w / 4;   pts[1].y = y_top + h / 4;
        pts[2].x = rx;           pts[2].y = mid;
        pts[3].x = rx - w / 4;   pts[3].y = y_bot - h / 4;
        pts[4].x = lx;           pts[4].y = y_bot - 1;
        Polyline(hdc, pts, 5);
    } else if (ch == L'[') {
        MoveToEx(hdc, x + w - 2, y_top + 1, NULL);
        LineTo(hdc, x + 2, y_top + 1);
        LineTo(hdc, x + 2, y_bot - 1);
        LineTo(hdc, x + w - 1, y_bot - 1);
    } else if (ch == L']') {
        MoveToEx(hdc, x + 2, y_top + 1, NULL);
        LineTo(hdc, x + w - 2, y_top + 1);
        LineTo(hdc, x + w - 2, y_bot - 1);
        LineTo(hdc, x + 1, y_bot - 1);
    } else if (ch == L'{') {
        int cx = x + w / 2;
        POINT pts[7];
        pts[0].x = x + w - 2; pts[0].y = y_top + 1;
        pts[1].x = cx;        pts[1].y = y_top + h / 8 + 1;
        pts[2].x = cx;        pts[2].y = mid - 3;
        pts[3].x = x + 2;     pts[3].y = mid;
        pts[4].x = cx;        pts[4].y = mid + 3;
        pts[5].x = cx;        pts[5].y = y_bot - h / 8 - 1;
        pts[6].x = x + w - 2; pts[6].y = y_bot - 1;
        Polyline(hdc, pts, 7);
    } else if (ch == L'}') {
        int cx = x + w / 2;
        POINT pts[7];
        pts[0].x = x + 2;     pts[0].y = y_top + 1;
        pts[1].x = cx;        pts[1].y = y_top + h / 8 + 1;
        pts[2].x = cx;        pts[2].y = mid - 3;
        pts[3].x = x + w - 2; pts[3].y = mid;
        pts[4].x = cx;        pts[4].y = mid + 3;
        pts[5].x = cx;        pts[5].y = y_bot - h / 8 - 1;
        pts[6].x = x + 2;     pts[6].y = y_bot - 1;
        Polyline(hdc, pts, 7);
    } else if (ch == L'|') {
        int cx = x + w / 2;
        MoveToEx(hdc, cx, y_top + 1, NULL);
        LineTo(hdc, cx, y_bot - 1);
    } else if (ch == 0x2016) {
        int cx = x + w / 2;
        MoveToEx(hdc, cx - 2, y_top + 1, NULL); LineTo(hdc, cx - 2, y_bot - 1);
        MoveToEx(hdc, cx + 2, y_top + 1, NULL); LineTo(hdc, cx + 2, y_bot - 1);
    } else if (ch == 0x27E8) { /* langle */
        POINT pts[3] = { { x + w - 2, y_top + 1 }, { x + 2, mid }, { x + w - 2, y_bot - 1 } };
        Polyline(hdc, pts, 3);
    } else if (ch == 0x27E9) { /* rangle */
        POINT pts[3] = { { x + 2, y_top + 1 }, { x + w - 2, mid }, { x + 2, y_bot - 1 } };
        Polyline(hdc, pts, 3);
    } else if (ch == 0x230A) { /* lfloor */
        MoveToEx(hdc, x + 2, y_top + 1, NULL); LineTo(hdc, x + 2, y_bot - 1); LineTo(hdc, x + w - 1, y_bot - 1);
    } else if (ch == 0x230B) { /* rfloor */
        MoveToEx(hdc, x + w - 2, y_top + 1, NULL); LineTo(hdc, x + w - 2, y_bot - 1); LineTo(hdc, x + 1, y_bot - 1);
    } else if (ch == 0x2308) { /* lceil */
        MoveToEx(hdc, x + w - 1, y_top + 1, NULL); LineTo(hdc, x + 2, y_top + 1); LineTo(hdc, x + 2, y_bot - 1);
    } else if (ch == 0x2309) { /* rceil */
        MoveToEx(hdc, x + 1, y_top + 1, NULL); LineTo(hdc, x + w - 2, y_top + 1); LineTo(hdc, x + w - 2, y_bot - 1);
    }

    SelectObject(hdc, op);
    if (pen) DeleteObject(pen);
}

typedef struct MathDrawCtx {
    HDC        hdc;
    FontCache* fc;
    HFONT      cur_hf;
    HGDIOBJ    saved_hf;
    COLORREF   cur_col;
    int        has_col;
} MathDrawCtx;

static void mdc_use_font(MathDrawCtx* ctx, HFONT hf) {
    if (ctx->cur_hf != hf) {
        HGDIOBJ prev = SelectObject(ctx->hdc, hf);
        if (!ctx->saved_hf) ctx->saved_hf = prev;
        ctx->cur_hf = hf;
    }
}

static void mdc_use_color(MathDrawCtx* ctx, COLORREF col) {
    if (!ctx->has_col || ctx->cur_col != col) {
        SetTextColor(ctx->hdc, col);
        ctx->cur_col = col;
        ctx->has_col = 1;
    }
}

static void draw_node(const MathParser* p, int idx, MathDrawCtx* ctx,
                      int x, int baseline_y, COLORREF col) {
    HDC hdc = ctx->hdc;
    FontCache* fc = ctx->fc;
    const MathNode* n;
    if (idx < 0) return;
    n = &p->nodes[idx];

    switch (n->type) {
        case MN_EMPTY:
        case MN_SPACE:
            break;

        case MN_ATOM: {
            const CachedFont* cf = math_get_font(fc, hdc, n->font_px, n->flags);
            const WCHAR* txt = n->ext_text ? n->ext_text : n->text;
            int tlen = n->ext_text ? (int)n->ext_len : (int)n->text_len;
            int ty = ((n->flags & (MF_BIGOP | MF_INTOP)) && tlen == 1)
                ? (baseline_y + n->aux_y)
                : (baseline_y - cf->tm_ascent);
            mdc_use_font(ctx, cf->hfont);
            mdc_use_color(ctx, col);
            if (tlen > 0) ExtTextOutW(hdc, x, ty, 0, NULL, txt, (UINT)tlen, NULL);
            break;
        }

        case MN_ROW: {
            int i;
            for (i = 0; i < n->child_count; i++) {
                int ci = n->children[i];
                draw_node(p, ci, ctx, x + p->nodes[ci].pos_x, baseline_y, col);
            }
            break;
        }

        case MN_FRAC: {
            int num_i = (n->child_count > 0) ? n->children[0] : -1;
            int den_i = (n->child_count > 1) ? n->children[1] : -1;
            int bar_y = baseline_y - n->aux_y;
            int bar_x = x + font_scale_px(fc, 2);
            int bw    = n->aux_w;
            int gap   = n->aux_h;

            /* Fraction rule (zero-alloc ETO_OPAQUE fill!) */
            if (!(n->flags & 1)) {
                int bh = font_scale_px(fc, 1);
                RECT frc;
                if (bh < 1) bh = 1;
                frc.left = bar_x; frc.top = bar_y - bh / 2;
                frc.right = bar_x + bw; frc.bottom = frc.top + bh;
                SetBkColor(hdc, col);
                ExtTextOutW(hdc, 0, 0, ETO_OPAQUE, &frc, NULL, 0, NULL);
            }
            if (num_i >= 0) {
                const MathNode* num = &p->nodes[num_i];
                int nx = bar_x + (bw - num->w) / 2;
                int ny = bar_y - gap - num->descent;
                draw_node(p, num_i, ctx, nx, ny, col);
            }
            if (den_i >= 0) {
                const MathNode* den = &p->nodes[den_i];
                int dx = bar_x + (bw - den->w) / 2;
                int dy = bar_y + gap + den->ascent + 1;
                draw_node(p, den_i, ctx, dx, dy, col);
            }
            break;
        }

        case MN_SQRT: {
            int rad_i = (n->child_count > 0) ? n->children[0] : -1;
            int idx_i = (n->child_count > 1) ? n->children[1] : -1;
            int hook_w = n->aux_w;
            int top_y  = baseline_y - n->ascent + 1;
            int bot_y  = baseline_y + n->descent - 1;
            int rad_w  = (rad_i >= 0) ? p->nodes[rad_i].w : 8;
            int pen_w  = (font_scale_px(fc, 1) > 1) ? font_scale_px(fc, 1) : 1;
            HPEN pen   = NULL;
            HGDIOBJ op;
            POINT pts[5];

            if (pen_w == 1) {
                op = SelectObject(hdc, GetStockObject(DC_PEN));
                SetDCPenColor(hdc, col);
            } else {
                pen = CreatePen(PS_SOLID, pen_w, col);
                op = SelectObject(hdc, pen);
            }

            /* Crisp vector radical sign + vinculum bar over radicand */
            pts[0].x = x + hook_w - font_scale_px(fc, 10); pts[0].y = top_y + (bot_y - top_y) * 58 / 100;
            pts[1].x = x + hook_w - font_scale_px(fc, 8);  pts[1].y = top_y + (bot_y - top_y) * 52 / 100;
            pts[2].x = x + hook_w - font_scale_px(fc, 4);  pts[2].y = bot_y;
            pts[3].x = x + hook_w - 1;                     pts[3].y = top_y;
            pts[4].x = x + hook_w + rad_w + font_scale_px(fc, 2); pts[4].y = top_y;
            Polyline(hdc, pts, 5);

            SelectObject(hdc, op);
            if (pen) DeleteObject(pen);

            if (idx_i >= 0) {
                const MathNode* ixn = &p->nodes[idx_i];
                int ix = x + hook_w - font_scale_px(fc, 7) - ixn->w;
                int iy = top_y + (bot_y - top_y) * 44 / 100;
                if (ix < x) ix = x;
                draw_node(p, idx_i, ctx, ix, iy, col);
            }
            if (rad_i >= 0) {
                draw_node(p, rad_i, ctx, x + hook_w, baseline_y, col);
            }
            break;
        }

        case MN_SCRIPTS: {
            int base_i = (n->child_count > 0) ? n->children[0] : -1;
            int sub_i  = (n->child_count > 1) ? n->children[1] : -1;
            int sup_i  = (n->child_count > 2) ? n->children[2] : -1;
            int has_sub = (sub_i >= 0 && p->nodes[sub_i].type != MN_EMPTY);
            int has_sup = (sup_i >= 0 && p->nodes[sup_i].type != MN_EMPTY);
            const MathNode* bn = (base_i >= 0) ? &p->nodes[base_i] : NULL;

            if (n->flags) {
                /* Display stacked limits directly above and below big operator */
                int cx = x + n->w / 2;
                int gap = n->aux_h;
                if (bn) draw_node(p, base_i, ctx, cx - bn->w / 2, baseline_y, col);
                if (has_sup) {
                    const MathNode* pn = &p->nodes[sup_i];
                    int py = baseline_y - (bn ? bn->ascent : 0) - gap - pn->descent;
                    draw_node(p, sup_i, ctx, cx - pn->w / 2, py, col);
                }
                if (has_sub) {
                    const MathNode* sn = &p->nodes[sub_i];
                    int sy = baseline_y + (bn ? bn->descent : 0) + gap + sn->ascent;
                    draw_node(p, sub_i, ctx, cx - sn->w / 2, sy, col);
                }
            } else {
                int sx = x + (bn ? bn->w : 0) + font_scale_px(fc, 1);
                if (bn) draw_node(p, base_i, ctx, x, baseline_y, col);
                if (has_sup) draw_node(p, sup_i, ctx, sx, baseline_y - n->aux_x, col);
                if (has_sub) draw_node(p, sub_i, ctx, sx, baseline_y + n->aux_y, col);
            }
            break;
        }

        case MN_DELIM: {
            int in_i = (n->child_count > 0) ? n->children[0] : -1;
            int top_y = baseline_y - n->ascent + 1;
            int bot_y = baseline_y + n->descent - 1;
            int in_w  = (in_i >= 0) ? p->nodes[in_i].w : 0;
            if (n->delim_l) draw_delim_vec(hdc, n->delim_l, x, top_y, bot_y, n->aux_x, col);
            if (in_i >= 0)  draw_node(p, in_i, ctx, x + n->aux_x + font_scale_px(fc, 1), baseline_y, col);
            if (n->delim_r) draw_delim_vec(hdc, n->delim_r, x + n->aux_x + in_w + font_scale_px(fc, 2), top_y, bot_y, n->aux_w, col);
            break;
        }

        case MN_ACCENT: {
            int in_i = (n->child_count > 0) ? n->children[0] : -1;
            int y_bar = baseline_y - n->ascent + font_scale_px(fc, 2);
            int w = n->w;
            HGDIOBJ op;

            if (n->accent == ACC_PHANTOM) break;
            if (n->accent == ACC_COLOR) {
                if (in_i >= 0) draw_node(p, in_i, ctx, x, baseline_y, (COLORREF)n->space_mu);
                break;
            }
            if (n->accent == ACC_BOXED) {
                int bx = n->aux_h;
                int top_y = baseline_y - n->ascent;
                int bot_y = baseline_y + n->descent;
                HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                if (in_i >= 0) draw_node(p, in_i, ctx, x + bx, baseline_y, col);
                op = SelectObject(hdc, GetStockObject(DC_PEN));
                SetDCPenColor(hdc, col);
                Rectangle(hdc, x, top_y, x + w, bot_y);
                SelectObject(hdc, op);
                SelectObject(hdc, ob);
                break;
            }

            if (in_i >= 0) draw_node(p, in_i, ctx, x, baseline_y, col);

            op = SelectObject(hdc, GetStockObject(DC_PEN));
            SetDCPenColor(hdc, col);
            if (n->accent == ACC_BAR || n->accent == ACC_OVERLINE) {
                MoveToEx(hdc, x, y_bar, NULL);
                LineTo(hdc, x + w, y_bar);
            } else if (n->accent == ACC_UNDERLINE) {
                int uy = baseline_y + n->descent - 2;
                MoveToEx(hdc, x, uy, NULL);
                LineTo(hdc, x + w, uy);
            } else if (n->accent == ACC_CANCEL) {
                MoveToEx(hdc, x - 1, baseline_y + n->descent - 1, NULL);
                LineTo(hdc, x + w + 1, baseline_y - n->ascent + 1);
            } else if (n->accent == ACC_OVERBRACE) {
                int cx = x + w / 2;
                POINT pts[5] = {
                    { x, y_bar + 4 }, { x + 3, y_bar + 2 }, { cx, y_bar },
                    { x + w - 3, y_bar + 2 }, { x + w, y_bar + 4 }
                };
                Polyline(hdc, pts, 5);
            } else if (n->accent == ACC_UNDERBRACE) {
                int cx = x + w / 2;
                int uy = baseline_y + n->descent - 1;
                POINT pts[5] = {
                    { x, uy - 4 }, { x + 3, uy - 2 }, { cx, uy },
                    { x + w - 3, uy - 2 }, { x + w, uy - 4 }
                };
                Polyline(hdc, pts, 5);
            } else if (n->accent == ACC_HAT) {
                int cx = x + w / 2;
                int span = (w > 12) ? (w / 2) : 5;
                POINT pts[3] = { { cx - span, y_bar + 3 }, { cx, y_bar }, { cx + span, y_bar + 3 } };
                Polyline(hdc, pts, 3);
            } else if (n->accent == ACC_TILDE) {
                int cx = x + w / 2;
                POINT pts[4] = { { cx - 5, y_bar + 2 }, { cx - 2, y_bar }, { cx + 2, y_bar + 2 }, { cx + 5, y_bar } };
                Polyline(hdc, pts, 4);
            } else if (n->accent == ACC_VEC) {
                int ax = x + w;
                MoveToEx(hdc, x, y_bar + 1, NULL);
                LineTo(hdc, ax, y_bar + 1);
                MoveToEx(hdc, ax - 3, y_bar - 1, NULL);
                LineTo(hdc, ax, y_bar + 1);
                LineTo(hdc, ax - 3, y_bar + 3);
            } else if (n->accent == ACC_DOT || n->accent == ACC_DDOT) {
                int cx = x + w / 2;
                RECT r1;
                SetBkColor(hdc, col);
                if (n->accent == ACC_DOT) {
                    r1.left = cx - 1; r1.top = y_bar; r1.right = cx + 1; r1.bottom = y_bar + 2;
                    ExtTextOutW(hdc, 0, 0, ETO_OPAQUE, &r1, NULL, 0, NULL);
                } else {
                    r1.left = cx - 3; r1.top = y_bar; r1.right = cx - 1; r1.bottom = y_bar + 2;
                    ExtTextOutW(hdc, 0, 0, ETO_OPAQUE, &r1, NULL, 0, NULL);
                    r1.left = cx + 1; r1.top = y_bar; r1.right = cx + 3; r1.bottom = y_bar + 2;
                    ExtTextOutW(hdc, 0, 0, ETO_OPAQUE, &r1, NULL, 0, NULL);
                }
            }
            SelectObject(hdc, op);
            break;
        }

        case MN_MATRIX: {
            int rows = n->mat_rows, cols = n->mat_cols;
            int col_w[16], row_a[32], row_d[32];
            int r, c;
            int col_gap = font_scale_px(fc, 14);
            int row_gap = font_scale_px(fc, 6);
            int top_y = baseline_y - n->ascent + font_scale_px(fc, 2);
            int bot_y = baseline_y + n->descent - font_scale_px(fc, 2);
            int cur_y = top_y;
            int mdev = font_scale_px(fc, n->font_px);
            int def_a = mdev * 76 / 100;
            int def_d = mdev * 24 / 100;

            if (cols > 16) cols = 16;
            if (rows > 32) rows = 32;
            for (c = 0; c < cols; c++) col_w[c] = 0;
            for (r = 0; r < rows; r++) { row_a[r] = def_a; row_d[r] = def_d; }
            for (r = 0; r < rows; r++) {
                for (c = 0; c < cols; c++) {
                    int k = r * n->mat_cols + c;
                    if (k < n->child_count) {
                        const MathNode* cn = &p->nodes[n->children[k]];
                        if (cn->w > col_w[c]) col_w[c] = cn->w;
                        if (cn->ascent > row_a[r]) row_a[r] = cn->ascent;
                        if (cn->descent > row_d[r]) row_d[r] = cn->descent;
                    }
                }
            }

            if (n->delim_l) draw_delim_vec(hdc, n->delim_l, x, top_y, bot_y, n->aux_x, col);

            for (r = 0; r < rows; r++) {
                int cx = x + n->aux_x + font_scale_px(fc, 3);
                int row_bl = cur_y + row_a[r];
                for (c = 0; c < cols; c++) {
                    int k = r * n->mat_cols + c;
                    if (k < n->child_count) {
                        const MathNode* cn = &p->nodes[n->children[k]];
                        /* Left-align in cases, center in matrices */
                        int cell_x = (n->delim_l == L'{' && n->delim_r == 0)
                            ? cx : (cx + (col_w[c] - cn->w) / 2);
                        draw_node(p, n->children[k], ctx, cell_x, row_bl, col);
                    }
                    cx += col_w[c] + col_gap;
                }
                cur_y += row_a[r] + row_d[r] + row_gap;
            }

            if (n->delim_r) {
                draw_delim_vec(hdc, n->delim_r, x + n->w - n->aux_w, top_y, bot_y, n->aux_w, col);
            }
            break;
        }
    }
}

/* =========================================================================
 * 256-Entry (64-Set x 4-Way) Set-Associative Math AST Cache (O(1) 4-Probe!)
 * ========================================================================= */
#define MATH_CACHE_SETS  64
#define MATH_CACHE_WAYS  4
#define MATH_CACHE_SLOTS (MATH_CACHE_SETS * MATH_CACHE_WAYS)

typedef struct MathCacheEntry {
    uint32_t   hash;
    size_t     len;
    WCHAR*     latex_copy;
    int        base_px;
    int        is_display;
    int        dpi;
    int        zoom_pct;
    int        use_builtin;
    uint32_t   lru_tick;
    MathParser mp;
    int        root;
    int        valid;
} MathCacheEntry;

static MathCacheEntry g_math_cache[MATH_CACHE_SLOTS];
static uint32_t       g_math_lru_clock = 0;

static uint32_t math_fnv1a(const WCHAR* s, size_t len) {
    uint32_t h = 2166136261u;
    size_t i;
    for (i = 0; i < len; i++) {
        h ^= (uint32_t)s[i];
        h *= 16777619u;
    }
    /* Murmur3 finalizer avalanche: prevents suffix-correlated set collisions */
    h ^= h >> 16;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    return h;
}

static void math_cache_free_slot(MathCacheEntry* e) {
    if (e->valid) {
        mp_free(&e->mp);
        xp_free(e->latex_copy);
        memset(e, 0, sizeof(*e));
    }
}

void math_cache_clear(void) {
    int i;
    for (i = 0; i < MATH_CACHE_SLOTS; i++) {
        math_cache_free_slot(&g_math_cache[i]);
    }
    g_math_lru_clock = 0;
}

static const MathCacheEntry* math_cache_get_or_build(HDC hdc, FontCache* fc,
                                                     const WCHAR* latex, size_t len,
                                                     int base_logical_px, int is_display) {
    uint32_t h = math_fnv1a(latex, len);
    int base = (int)(((h ^ (uint32_t)base_logical_px ^ ((uint32_t)is_display << 5)) & (MATH_CACHE_SETS - 1)) * MATH_CACHE_WAYS);
    int w, victim = base;
    uint32_t oldest = 0xFFFFFFFFu;
    MathCacheEntry* slot;

    for (w = 0; w < MATH_CACHE_WAYS; w++) {
        int idx = base + w;
        MathCacheEntry* e = &g_math_cache[idx];
        if (e->valid && e->hash == h && e->len == len &&
            e->base_px == base_logical_px && e->is_display == is_display &&
            e->dpi == fc->dpi && e->zoom_pct == fc->zoom_pct &&
            e->use_builtin == fc->use_builtin_math &&
            memcmp(e->latex_copy, latex, len * sizeof(WCHAR)) == 0) {
            e->lru_tick = ++g_math_lru_clock;
            return e;
        }
        if (!e->valid) {
            victim = idx;
            oldest = 0;
        } else if (e->lru_tick < oldest) {
            oldest = e->lru_tick;
            victim = idx;
        }
    }

    slot = &g_math_cache[victim];
    math_cache_free_slot(slot);
    slot->latex_copy = xp_wcsdup_n(latex, len);
    if (!slot->latex_copy) return NULL;

    slot->hash        = h;
    slot->len         = len;
    slot->base_px     = base_logical_px;
    slot->is_display  = is_display;
    slot->dpi         = fc->dpi;
    slot->zoom_pct    = fc->zoom_pct;
    slot->use_builtin = fc->use_builtin_math;
    slot->lru_tick    = ++g_math_lru_clock;
    slot->mp.s        = slot->latex_copy;
    slot->mp.len      = len;
    slot->root        = parse_row(&slot->mp, NULL, 0, 0);
    if (slot->root >= 0) {
        layout_node(&slot->mp, slot->root, hdc, fc, base_logical_px, is_display);
    }
    slot->valid = 1;
    return slot;
}

/* =========================================================================
 * Public API
 * ========================================================================= */
void math_measure(HDC hdc, FontCache* fc, const WCHAR* latex, size_t len,
                  int base_logical_px, int is_display, MathMetrics* out) {
    const MathCacheEntry* e;
    out->width = 0; out->ascent = 0; out->descent = 0;
    if (!latex || len == 0) return;

    e = math_cache_get_or_build(hdc, fc, latex, len, base_logical_px, is_display);
    if (e && e->root >= 0) {
        out->width   = e->mp.nodes[e->root].w;
        out->ascent  = e->mp.nodes[e->root].ascent;
        out->descent = e->mp.nodes[e->root].descent;
    }
}

void math_draw(HDC hdc, FontCache* fc, const WCHAR* latex, size_t len,
               int x, int baseline_y, int base_logical_px, int is_display,
               COLORREF color) {
    const MathCacheEntry* e;
    if (!latex || len == 0) return;

    e = math_cache_get_or_build(hdc, fc, latex, len, base_logical_px, is_display);
    if (e && e->root >= 0) {
        MathDrawCtx ctx;
        ctx.hdc      = hdc;
        ctx.fc       = fc;
        ctx.cur_hf   = NULL;
        ctx.saved_hf = NULL;
        ctx.cur_col  = 0;
        ctx.has_col  = 0;
        draw_node(&e->mp, e->root, &ctx, x, baseline_y, color);
        if (ctx.saved_hf) SelectObject(hdc, ctx.saved_hf);
    }
}
