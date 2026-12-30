#include "svg_render.h"
#include "diagram/diagram.h"

/* =========================================================================
 * Lightweight Pure-C Zero-CRT SVG 1.1 Subset Parser & Vector Rasterizer
 * Emits into Shinkou's unified DiagScene Draw Command List -> anti-aliased
 * GDI+ / Pure GDI HBITMAP (Windows XP 5.01 ~ Windows 11, zero external libs!)
 * ========================================================================= */

/* 2D Affine Transform Matrix in Q12 fixed-point (4096 = 1.0) for linear part,
 * and 1/100th px (fixed100) for translation (tx100, ty100). */
typedef struct SvgMat {
    int a, b, c, d;   /* Q12: x' = (a*x + c*y)/4096 + tx */
    int tx100, ty100; /* 1/100th px */
} SvgMat;

typedef struct SvgStyle {
    int           has_fill;
    COLORREF      fill;
    int           has_stroke;
    COLORREF      stroke;
    int           stroke_w100;
    DiagDashStyle dash;
    int           font_px;
    int           bold;
    int           italic;
    DiagAlignH    align_h;
    SvgMat        mat;
} SvgStyle;

#define SVG_STACK_MAX 24

typedef struct SvgParser {
    const char* s;
    size_t      len;
    size_t      pos;
    int         vb_x100, vb_y100, vb_w100, vb_h100;
    int         has_vb;
    int         doc_w, doc_h;
    int         in_defs;
    SvgStyle    stack[SVG_STACK_MAX];
    int         sp;
    DiagScene*  sc;
} SvgParser;

static SvgMat mat_identity(void) {
    SvgMat m = { 4096, 0, 0, 4096, 0, 0 };
    return m;
}

static SvgMat mat_mul(SvgMat p, SvgMat l) {
    SvgMat r;
    r.a     = MulDiv(p.a, l.a, 4096) + MulDiv(p.c, l.b, 4096);
    r.b     = MulDiv(p.b, l.a, 4096) + MulDiv(p.d, l.b, 4096);
    r.c     = MulDiv(p.a, l.c, 4096) + MulDiv(p.c, l.d, 4096);
    r.d     = MulDiv(p.b, l.c, 4096) + MulDiv(p.d, l.d, 4096);
    r.tx100 = MulDiv(p.a, l.tx100, 4096) + MulDiv(p.c, l.ty100, 4096) + p.tx100;
    r.ty100 = MulDiv(p.b, l.tx100, 4096) + MulDiv(p.d, l.ty100, 4096) + p.ty100;
    return r;
}

static void mat_apply(const SvgMat* m, int x100, int y100, int* ox, int* oy) {
    int nx100 = MulDiv(m->a, x100, 4096) + MulDiv(m->c, y100, 4096) + m->tx100;
    int ny100 = MulDiv(m->b, x100, 4096) + MulDiv(m->d, y100, 4096) + m->ty100;
    *ox = (nx100 >= 0) ? ((nx100 + 50) / 100) : ((nx100 - 50) / 100);
    *oy = (ny100 >= 0) ? ((ny100 + 50) / 100) : ((ny100 - 50) / 100);
}

static int mat_scale_val(const SvgMat* m, int v100) {
    int sx = xp_isqrt(MulDiv(m->a, m->a, 4096) + MulDiv(m->b, m->b, 4096));
    /* sx is ~sqrt(4096) = 64 for unit scale -> convert cleanly */
    int r = MulDiv(v100, sx, 6400);
    return r;
}

static int parse_svg_color_ascii(const char* s, size_t len, COLORREF* out, int* is_none) {
    WCHAR wbuf[48];
    size_t i, n;
    *is_none = 0;
    while (len > 0 && (*s == ' ' || *s == '\t')) { s++; len--; }
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == ';')) len--;
    if (len == 0) return 0;
    if ((len == 4 && xp_strnicmp(s, "none", 4) == 0) ||
        (len == 11 && xp_strnicmp(s, "transparent", 11) == 0)) {
        *is_none = 1;
        return 1;
    }
    n = len < 47 ? len : 47;
    for (i = 0; i < n; i++) wbuf[i] = (WCHAR)(unsigned char)s[i];
    wbuf[n] = 0;
    return diag_parse_color(wbuf, n, out);
}

static void skip_num_sep(const char* s, size_t len, size_t* p) {
    while (*p < len && (s[*p] == ' ' || s[*p] == '\t' || s[*p] == '\r' || s[*p] == '\n' || s[*p] == ',')) (*p)++;
}

static int next_fixed100(const char* s, size_t len, size_t* p, int* out_v) {
    size_t consumed = 0;
    skip_num_sep(s, len, p);
    if (*p >= len) return 0;
    if (!xp_parse_fixed100(s + *p, len - *p, out_v, &consumed)) return 0;
    *p += consumed;
    return 1;
}

static void parse_transform_attr(const char* s, size_t len, SvgMat* m) {
    size_t p = 0;
    while (p < len) {
        size_t ks, ke, pe;
        while (p < len && (s[p] == ' ' || s[p] == '\t' || s[p] == ',')) p++;
        ks = p;
        while (p < len && s[p] != '(' && s[p] != ' ') p++;
        ke = p;
        while (p < len && s[p] != '(') p++;
        if (p >= len) break;
        p++; /* skip '(' */
        pe = p;
        while (pe < len && s[pe] != ')') pe++;
        {
            size_t kl = ke - ks;
            size_t ap = p;
            int vals[6] = { 0, 0, 0, 0, 0, 0 };
            int n = 0;
            while (n < 6 && next_fixed100(s, pe, &ap, &vals[n])) n++;

            if (kl == 9 && xp_strnicmp(s + ks, "translate", 9) == 0 && n >= 1) {
                SvgMat t = mat_identity();
                t.tx100 = vals[0];
                t.ty100 = (n >= 2) ? vals[1] : 0;
                *m = mat_mul(*m, t);
            } else if (kl == 5 && xp_strnicmp(s + ks, "scale", 5) == 0 && n >= 1) {
                SvgMat t = mat_identity();
                t.a = MulDiv(vals[0], 4096, 100);
                t.d = MulDiv(n >= 2 ? vals[1] : vals[0], 4096, 100);
                *m = mat_mul(*m, t);
            } else if (kl == 6 && xp_strnicmp(s + ks, "rotate", 6) == 0 && n >= 1) {
                int deg10 = vals[0] / 10;
                int cs = xp_cos_q12(deg10);
                int sn = xp_sin_q12(deg10);
                SvgMat r = { cs, sn, -sn, cs, 0, 0 };
                if (n >= 3) {
                    SvgMat t1 = mat_identity(), t2 = mat_identity();
                    t1.tx100 = vals[1]; t1.ty100 = vals[2];
                    t2.tx100 = -vals[1]; t2.ty100 = -vals[2];
                    *m = mat_mul(*m, mat_mul(t1, mat_mul(r, t2)));
                } else {
                    *m = mat_mul(*m, r);
                }
            } else if (kl == 6 && xp_strnicmp(s + ks, "matrix", 6) == 0 && n == 6) {
                SvgMat t;
                t.a = MulDiv(vals[0], 4096, 100);
                t.b = MulDiv(vals[1], 4096, 100);
                t.c = MulDiv(vals[2], 4096, 100);
                t.d = MulDiv(vals[3], 4096, 100);
                t.tx100 = vals[4];
                t.ty100 = vals[5];
                *m = mat_mul(*m, t);
            }
        }
        p = (pe < len) ? (pe + 1) : len;
    }
}

static void apply_style_kv(SvgStyle* st, const char* k, size_t kl, const char* v, size_t vl) {
    COLORREF col = 0;
    int is_none = 0;
    if (kl == 4 && xp_strnicmp(k, "fill", 4) == 0) {
        if (parse_svg_color_ascii(v, vl, &col, &is_none)) {
            st->has_fill = is_none ? 0 : 1;
            if (!is_none) st->fill = col;
        }
    } else if (kl == 6 && xp_strnicmp(k, "stroke", 6) == 0) {
        if (parse_svg_color_ascii(v, vl, &col, &is_none)) {
            st->has_stroke = is_none ? 0 : 1;
            if (!is_none) st->stroke = col;
        }
    } else if (kl == 12 && xp_strnicmp(k, "stroke-width", 12) == 0) {
        int val = 100;
        if (xp_parse_fixed100(v, vl, &val, NULL) && val > 0) st->stroke_w100 = val;
    } else if (kl == 16 && xp_strnicmp(k, "stroke-dasharray", 16) == 0) {
        if (vl == 4 && xp_strnicmp(v, "none", 4) == 0) st->dash = DDASH_SOLID;
        else st->dash = DDASH_DASHED;
    } else if (kl == 9 && xp_strnicmp(k, "font-size", 9) == 0) {
        int val = 1300;
        if (xp_parse_fixed100(v, vl, &val, NULL) && val >= 500) st->font_px = val / 100;
    } else if (kl == 11 && xp_strnicmp(k, "font-weight", 11) == 0) {
        int val = 400;
        if ((vl == 4 && xp_strnicmp(v, "bold", 4) == 0) ||
            (xp_parse_fixed100(v, vl, &val, NULL) && val >= 60000)) {
            st->bold = 1;
        }
    } else if (kl == 10 && xp_strnicmp(k, "font-style", 10) == 0) {
        if (vl == 6 && xp_strnicmp(v, "italic", 6) == 0) st->italic = 1;
    } else if (kl == 11 && xp_strnicmp(k, "text-anchor", 11) == 0) {
        if (vl == 6 && xp_strnicmp(v, "middle", 6) == 0) st->align_h = DALIGN_CENTER;
        else if (vl == 3 && xp_strnicmp(v, "end", 3) == 0) st->align_h = DALIGN_RIGHT;
        else st->align_h = DALIGN_LEFT;
    } else if (kl == 9 && xp_strnicmp(k, "transform", 9) == 0) {
        parse_transform_attr(v, vl, &st->mat);
    } else if (kl == 5 && xp_strnicmp(k, "style", 5) == 0) {
        size_t pos = 0;
        while (pos < vl) {
            size_t semi = pos, col_p = pos;
            int fc = 0;
            while (semi < vl && v[semi] != ';') {
                if (!fc && v[semi] == ':') { col_p = semi; fc = 1; }
                semi++;
            }
            if (fc) {
                const char* sk = v + pos; size_t skl = col_p - pos;
                const char* sv = v + col_p + 1; size_t svl = semi - (col_p + 1);
                while (skl > 0 && (*sk == ' ' || *sk == '\t')) { sk++; skl--; }
                while (skl > 0 && (sk[skl - 1] == ' ' || sk[skl - 1] == '\t')) skl--;
                while (svl > 0 && (*sv == ' ' || *sv == '\t')) { sv++; svl--; }
                while (svl > 0 && (sv[svl - 1] == ' ' || sv[svl - 1] == '\t')) svl--;
                apply_style_kv(st, sk, skl, sv, svl);
            }
            pos = (semi < vl) ? (semi + 1) : vl;
        }
    }
}

/* Subdivide cubic Bezier into polyline points using pure integer evaluation */
static void add_cubic_pts(DiagPoint* pts, int* cnt, int max_pts, const SvgMat* m,
                          int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3) {
    int steps = 10, k;
    for (k = 1; k <= steps && *cnt < max_pts; k++) {
        int t = MulDiv(k, 256, steps);
        int u = 256 - t;
        int u2 = (u * u) >> 8, t2 = (t * t) >> 8;
        int c0 = (u2 * u) >> 8;
        int c1 = (3 * u2 * t) >> 8;
        int c2 = (3 * u * t2) >> 8;
        int c3 = (t2 * t) >> 8;
        int px100 = (c0 * x0 + c1 * x1 + c2 * x2 + c3 * x3) >> 8;
        int py100 = (c0 * y0 + c1 * y1 + c2 * y2 + c3 * y3) >> 8;
        mat_apply(m, px100, py100, &pts[*cnt].x, &pts[*cnt].y);
        (*cnt)++;
    }
}

/* Parse & emit SVG <path d="M L H V C S Q T A Z"> */
static void svg_emit_path(DiagScene* sc, const SvgStyle* st, const char* d, size_t dlen) {
    DiagPoint pts[256];
    int pcnt = 0;
    size_t p = 0;
    char cmd = 0;
    int cx = 0, cy = 0, sx = 0, sy = 0;
    int last_cx = 0, last_cy = 0;
    int sw = mat_scale_val(&st->mat, st->stroke_w100);
    if (sw < 1) sw = 1;

    while (p < dlen) {
        skip_num_sep(d, dlen, &p);
        if (p >= dlen) break;
        if ((d[p] >= 'A' && d[p] <= 'Z') || (d[p] >= 'a' && d[p] <= 'z')) {
            cmd = d[p++];
        }
        if (cmd == 'Z' || cmd == 'z') {
            if (pcnt >= 3) {
                diag_cmd_polygon(sc, pts, (uint32_t)pcnt, st->has_fill, st->fill,
                                 st->has_stroke, st->stroke, sw, st->dash);
            } else if (pcnt >= 2 && st->has_stroke) {
                diag_cmd_polyline(sc, pts, (uint32_t)pcnt, st->stroke, sw, st->dash);
            }
            pcnt = 0;
            cx = sx; cy = sy;
            cmd = 0;
            continue;
        }

        if (cmd == 'M' || cmd == 'm') {
            int x, y;
            if (!next_fixed100(d, dlen, &p, &x) || !next_fixed100(d, dlen, &p, &y)) break;
            if (pcnt >= 2) {
                if (st->has_fill && pcnt >= 3) {
                    diag_cmd_polygon(sc, pts, (uint32_t)pcnt, 1, st->fill, st->has_stroke, st->stroke, sw, st->dash);
                } else if (st->has_stroke) {
                    diag_cmd_polyline(sc, pts, (uint32_t)pcnt, st->stroke, sw, st->dash);
                }
                pcnt = 0;
            }
            if (cmd == 'm') { cx += x; cy += y; } else { cx = x; cy = y; }
            sx = cx; sy = cy;
            last_cx = cx; last_cy = cy;
            mat_apply(&st->mat, cx, cy, &pts[pcnt].x, &pts[pcnt].y);
            pcnt = 1;
            cmd = (cmd == 'm') ? 'l' : 'L';
        } else if (cmd == 'L' || cmd == 'l') {
            int x, y;
            if (!next_fixed100(d, dlen, &p, &x) || !next_fixed100(d, dlen, &p, &y)) break;
            if (cmd == 'l') { cx += x; cy += y; } else { cx = x; cy = y; }
            last_cx = cx; last_cy = cy;
            if (pcnt < 256) { mat_apply(&st->mat, cx, cy, &pts[pcnt].x, &pts[pcnt].y); pcnt++; }
        } else if (cmd == 'H' || cmd == 'h') {
            int x;
            if (!next_fixed100(d, dlen, &p, &x)) break;
            if (cmd == 'h') cx += x; else cx = x;
            last_cx = cx; last_cy = cy;
            if (pcnt < 256) { mat_apply(&st->mat, cx, cy, &pts[pcnt].x, &pts[pcnt].y); pcnt++; }
        } else if (cmd == 'V' || cmd == 'v') {
            int y;
            if (!next_fixed100(d, dlen, &p, &y)) break;
            if (cmd == 'v') cy += y; else cy = y;
            last_cx = cx; last_cy = cy;
            if (pcnt < 256) { mat_apply(&st->mat, cx, cy, &pts[pcnt].x, &pts[pcnt].y); pcnt++; }
        } else if (cmd == 'C' || cmd == 'c') {
            int x1, y1, x2, y2, x3, y3;
            if (!next_fixed100(d, dlen, &p, &x1) || !next_fixed100(d, dlen, &p, &y1) ||
                !next_fixed100(d, dlen, &p, &x2) || !next_fixed100(d, dlen, &p, &y2) ||
                !next_fixed100(d, dlen, &p, &x3) || !next_fixed100(d, dlen, &p, &y3)) break;
            if (cmd == 'c') { x1 += cx; y1 += cy; x2 += cx; y2 += cy; x3 += cx; y3 += cy; }
            add_cubic_pts(pts, &pcnt, 256, &st->mat, cx, cy, x1, y1, x2, y2, x3, y3);
            last_cx = x2; last_cy = y2; cx = x3; cy = y3;
        } else if (cmd == 'S' || cmd == 's') {
            int x1 = 2 * cx - last_cx, y1 = 2 * cy - last_cy;
            int x2, y2, x3, y3;
            if (!next_fixed100(d, dlen, &p, &x2) || !next_fixed100(d, dlen, &p, &y2) ||
                !next_fixed100(d, dlen, &p, &x3) || !next_fixed100(d, dlen, &p, &y3)) break;
            if (cmd == 's') { x2 += cx; y2 += cy; x3 += cx; y3 += cy; }
            add_cubic_pts(pts, &pcnt, 256, &st->mat, cx, cy, x1, y1, x2, y2, x3, y3);
            last_cx = x2; last_cy = y2; cx = x3; cy = y3;
        } else if (cmd == 'Q' || cmd == 'q' || cmd == 'T' || cmd == 't') {
            int qx, qy, ex, ey;
            if (cmd == 'Q' || cmd == 'q') {
                if (!next_fixed100(d, dlen, &p, &qx) || !next_fixed100(d, dlen, &p, &qy) ||
                    !next_fixed100(d, dlen, &p, &ex) || !next_fixed100(d, dlen, &p, &ey)) break;
                if (cmd == 'q') { qx += cx; qy += cy; ex += cx; ey += cy; }
            } else {
                qx = 2 * cx - last_cx; qy = 2 * cy - last_cy;
                if (!next_fixed100(d, dlen, &p, &ex) || !next_fixed100(d, dlen, &p, &ey)) break;
                if (cmd == 't') { ex += cx; ey += cy; }
            }
            add_cubic_pts(pts, &pcnt, 256, &st->mat, cx, cy,
                          cx + (qx - cx) * 2 / 3, cy + (qy - cy) * 2 / 3,
                          ex + (qx - ex) * 2 / 3, ey + (qy - ey) * 2 / 3, ex, ey);
            last_cx = qx; last_cy = qy; cx = ex; cy = ey;
        } else if (cmd == 'A' || cmd == 'a') {
            int rx, ry, rot, large, sweep, ex, ey;
            if (!next_fixed100(d, dlen, &p, &rx) || !next_fixed100(d, dlen, &p, &ry) ||
                !next_fixed100(d, dlen, &p, &rot) || !next_fixed100(d, dlen, &p, &large) ||
                !next_fixed100(d, dlen, &p, &sweep) || !next_fixed100(d, dlen, &p, &ex) ||
                !next_fixed100(d, dlen, &p, &ey)) break;
            if (cmd == 'a') { ex += cx; ey += cy; }
            /* Smooth arc approximation via curved midpoint bulge */
            {
                int mx = (cx + ex) / 2, my = (cy + ey) / 2;
                int dx = ex - cx, dy = ey - cy;
                int dist = xp_isqrt((dx / 10) * (dx / 10) + (dy / 10) * (dy / 10)) * 10;
                int ravg = ((rx < 0 ? -rx : rx) + (ry < 0 ? -ry : ry)) / 2;
                if (dist > 10 && ravg >= dist / 2) {
                    int hsq = (ravg / 10) * (ravg / 10) - (dist / 20) * (dist / 20);
                    int sag = ravg - (hsq > 0 ? xp_isqrt(hsq) * 10 : 0);
                    int sgn = (sweep != 0) ? -1 : 1;
                    int nx = MulDiv(-dy * sgn, sag, dist);
                    int ny = MulDiv(dx * sgn, sag, dist);
                    add_cubic_pts(pts, &pcnt, 256, &st->mat, cx, cy,
                                  cx + (mx + nx - cx) * 2 / 3, cy + (my + ny - cy) * 2 / 3,
                                  ex + (mx + nx - ex) * 2 / 3, ey + (my + ny - ey) * 2 / 3, ex, ey);
                } else if (pcnt < 256) {
                    mat_apply(&st->mat, ex, ey, &pts[pcnt].x, &pts[pcnt].y);
                    pcnt++;
                }
            }
            last_cx = ex; last_cy = ey; cx = ex; cy = ey;
        } else {
            break;
        }
    }

    if (pcnt >= 2) {
        if (st->has_fill && pcnt >= 3) {
            diag_cmd_polygon(sc, pts, (uint32_t)pcnt, 1, st->fill, st->has_stroke, st->stroke, sw, st->dash);
        } else if (st->has_stroke) {
            diag_cmd_polyline(sc, pts, (uint32_t)pcnt, st->stroke, sw, st->dash);
        }
    }
}

typedef struct SvgAttr {
    const char* k; size_t kl;
    const char* v; size_t vl;
} SvgAttr;

static const SvgAttr* find_attr(const SvgAttr* attrs, int n, const char* name) {
    int i;
    size_t nl = xp_strlen(name);
    for (i = 0; i < n; i++) {
        if (attrs[i].kl == nl && xp_strnicmp(attrs[i].k, name, nl) == 0) return &attrs[i];
    }
    return NULL;
}

static int attr_fixed100(const SvgAttr* attrs, int n, const char* name, int def_val) {
    const SvgAttr* a = find_attr(attrs, n, name);
    int v = def_val;
    if (a && xp_parse_fixed100(a->v, a->vl, &v, NULL)) return v;
    return def_val;
}

HBITMAP svg_render_utf8_to_bitmap(const char* svg_utf8, size_t len, int* out_w, int* out_h) {
    SvgParser* pr;
    DiagScene sc;
    DiagTheme dth;
    HBITMAP bmp = NULL;
    int bw = 0, bh = 0;

    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!svg_utf8 || len < 10) return NULL;

    pr = (SvgParser*)xp_calloc(1, sizeof(SvgParser));
    if (!pr) return NULL;
    diagram_scene_init(&sc);
    diagram_theme_from_app(&dth, theme_get(THEME_LIGHT));
    dth.bg = RGB(255, 255, 255);

    pr->s = svg_utf8;
    pr->len = len;
    pr->sc = &sc;
    pr->doc_w = 320;
    pr->doc_h = 200;

    /* Root default SVG style: black fill, no stroke */
    pr->stack[0].has_fill    = 1;
    pr->stack[0].fill        = RGB(0, 0, 0);
    pr->stack[0].has_stroke  = 0;
    pr->stack[0].stroke      = RGB(0, 0, 0);
    pr->stack[0].stroke_w100 = 100;
    pr->stack[0].font_px     = 14;
    pr->stack[0].mat         = mat_identity();
    pr->sp = 0;

    while (pr->pos < pr->len) {
        size_t lt = pr->pos;
        while (lt < pr->len && pr->s[lt] != '<') lt++;
        if (lt >= pr->len) break;
        pr->pos = lt + 1;
        if (pr->pos >= pr->len) break;

        /* Comment or XML PI */
        if (pr->s[pr->pos] == '!' || pr->s[pr->pos] == '?') {
            if (pr->pos + 2 < pr->len && pr->s[pr->pos] == '!' && pr->s[pr->pos + 1] == '-' && pr->s[pr->pos + 2] == '-') {
                pr->pos += 3;
                while (pr->pos + 2 < pr->len &&
                       !(pr->s[pr->pos] == '-' && pr->s[pr->pos + 1] == '-' && pr->s[pr->pos + 2] == '>')) {
                    pr->pos++;
                }
                if (pr->pos + 2 < pr->len) pr->pos += 3;
            } else {
                while (pr->pos < pr->len && pr->s[pr->pos] != '>') pr->pos++;
                if (pr->pos < pr->len) pr->pos++;
            }
            continue;
        }

        /* Closing tag </...> */
        if (pr->s[pr->pos] == '/') {
            size_t ts = ++pr->pos, te;
            while (pr->pos < pr->len && pr->s[pr->pos] != '>' && pr->s[pr->pos] != ' ') pr->pos++;
            te = pr->pos;
            while (pr->pos < pr->len && pr->s[pr->pos] != '>') pr->pos++;
            if (pr->pos < pr->len) pr->pos++;

            if ((te - ts == 4 && xp_strnicmp(pr->s + ts, "defs", 4) == 0) ||
                (te - ts == 8 && xp_strnicmp(pr->s + ts, "clipPath", 8) == 0) ||
                (te - ts == 5 && xp_strnicmp(pr->s + ts, "style", 5) == 0)) {
                if (pr->in_defs > 0) pr->in_defs--;
            } else if (te - ts == 1 && (pr->s[ts] == 'g' || pr->s[ts] == 'G')) {
                if (pr->sp > 0) pr->sp--;
            }
            continue;
        }

        /* Opening tag <tag attr="val" ... [/]> */
        {
            size_t tag_s = pr->pos, tag_e;
            SvgAttr attrs[24];
            int ac = 0;
            int self_close = 0;
            SvgStyle cur;

            while (pr->pos < pr->len && pr->s[pr->pos] != ' ' && pr->s[pr->pos] != '\t' &&
                   pr->s[pr->pos] != '\r' && pr->s[pr->pos] != '\n' &&
                   pr->s[pr->pos] != '>' && pr->s[pr->pos] != '/') {
                pr->pos++;
            }
            tag_e = pr->pos;

            while (pr->pos < pr->len && pr->s[pr->pos] != '>') {
                while (pr->pos < pr->len && (pr->s[pr->pos] == ' ' || pr->s[pr->pos] == '\t' ||
                       pr->s[pr->pos] == '\r' || pr->s[pr->pos] == '\n')) pr->pos++;
                if (pr->pos >= pr->len || pr->s[pr->pos] == '>') break;
                if (pr->s[pr->pos] == '/') { self_close = 1; pr->pos++; continue; }
                {
                    size_t ks = pr->pos, ke, vs, ve;
                    char qch;
                    while (pr->pos < pr->len && pr->s[pr->pos] != '=' && pr->s[pr->pos] != '>' && pr->s[pr->pos] != ' ') pr->pos++;
                    ke = pr->pos;
                    while (pr->pos < pr->len && (pr->s[pr->pos] == ' ' || pr->s[pr->pos] == '=')) pr->pos++;
                    if (pr->pos < pr->len && (pr->s[pr->pos] == '"' || pr->s[pr->pos] == '\'')) {
                        qch = pr->s[pr->pos++];
                        vs = pr->pos;
                        while (pr->pos < pr->len && pr->s[pr->pos] != qch) pr->pos++;
                        ve = pr->pos;
                        if (pr->pos < pr->len) pr->pos++;
                        if (ac < 24) {
                            attrs[ac].k = pr->s + ks; attrs[ac].kl = ke - ks;
                            attrs[ac].v = pr->s + vs; attrs[ac].vl = ve - vs;
                            ac++;
                        }
                    } else {
                        while (pr->pos < pr->len && pr->s[pr->pos] != ' ' && pr->s[pr->pos] != '>') pr->pos++;
                    }
                }
            }
            if (pr->pos < pr->len && pr->s[pr->pos] == '>') pr->pos++;

            {
                const char* tag = pr->s + tag_s;
                size_t tl = tag_e - tag_s;

                if ((tl == 4 && xp_strnicmp(tag, "defs", 4) == 0) ||
                    (tl == 8 && xp_strnicmp(tag, "clipPath", 8) == 0) ||
                    (tl == 5 && xp_strnicmp(tag, "style", 5) == 0)) {
                    if (!self_close) pr->in_defs++;
                    continue;
                }
                if (pr->in_defs > 0) continue;

                cur = pr->stack[pr->sp];
                {
                    int ai;
                    for (ai = 0; ai < ac; ai++) {
                        apply_style_kv(&cur, attrs[ai].k, attrs[ai].kl, attrs[ai].v, attrs[ai].vl);
                    }
                }

                if (tl == 3 && xp_strnicmp(tag, "svg", 3) == 0) {
                    const SvgAttr* vb = find_attr(attrs, ac, "viewBox");
                    int w100 = attr_fixed100(attrs, ac, "width", 0);
                    int h100 = attr_fixed100(attrs, ac, "height", 0);
                    if (vb) {
                        size_t vp = 0;
                        if (next_fixed100(vb->v, vb->vl, &vp, &pr->vb_x100) &&
                            next_fixed100(vb->v, vb->vl, &vp, &pr->vb_y100) &&
                            next_fixed100(vb->v, vb->vl, &vp, &pr->vb_w100) &&
                            next_fixed100(vb->v, vb->vl, &vp, &pr->vb_h100) &&
                            pr->vb_w100 > 0 && pr->vb_h100 > 0) {
                            pr->has_vb = 1;
                        }
                    }
                    if (w100 > 0 && h100 > 0) {
                        pr->doc_w = w100 / 100;
                        pr->doc_h = h100 / 100;
                    } else if (pr->has_vb) {
                        pr->doc_w = pr->vb_w100 / 100;
                        pr->doc_h = pr->vb_h100 / 100;
                    }
                    if (pr->doc_w < 16) pr->doc_w = 16;
                    if (pr->doc_h < 16) pr->doc_h = 16;
                    if (pr->doc_w > 1600) { pr->doc_h = MulDiv(pr->doc_h, 1600, pr->doc_w); pr->doc_w = 1600; }
                    if (pr->doc_h > 1600) { pr->doc_w = MulDiv(pr->doc_w, 1600, pr->doc_h); pr->doc_h = 1600; }

                    if (pr->has_vb && pr->vb_w100 > 0 && pr->vb_h100 > 0) {
                        SvgMat vbm = mat_identity();
                        vbm.a     = MulDiv(pr->doc_w * 100, 4096, pr->vb_w100);
                        vbm.d     = MulDiv(pr->doc_h * 100, 4096, pr->vb_h100);
                        vbm.tx100 = -MulDiv(pr->vb_x100, vbm.a, 4096);
                        vbm.ty100 = -MulDiv(pr->vb_y100, vbm.d, 4096);
                        cur.mat   = mat_mul(vbm, cur.mat);
                    }
                    pr->stack[0] = cur;
                    sc.width  = pr->doc_w;
                    sc.height = pr->doc_h;
                } else if (tl == 1 && (tag[0] == 'g' || tag[0] == 'G')) {
                    if (!self_close && pr->sp + 1 < SVG_STACK_MAX) {
                        pr->stack[++pr->sp] = cur;
                    }
                } else if (tl == 4 && xp_strnicmp(tag, "rect", 4) == 0) {
                    int x = attr_fixed100(attrs, ac, "x", 0);
                    int y = attr_fixed100(attrs, ac, "y", 0);
                    int w = attr_fixed100(attrs, ac, "width", 0);
                    int h = attr_fixed100(attrs, ac, "height", 0);
                    int rx = attr_fixed100(attrs, ac, "rx", 0);
                    const SvgAttr* wa = find_attr(attrs, ac, "width");
                    const SvgAttr* ha = find_attr(attrs, ac, "height");
                    if (wa && wa->vl > 0 && wa->v[wa->vl - 1] == '%') w = MulDiv(pr->doc_w * 100, w, 10000);
                    if (ha && ha->vl > 0 && ha->v[ha->vl - 1] == '%') h = MulDiv(pr->doc_h * 100, h, 10000);
                    if (w > 0 && h > 0) {
                        int x0, y0, x1, y1, sw = mat_scale_val(&cur.mat, cur.stroke_w100);
                        if (sw < 1) sw = 1;
                        mat_apply(&cur.mat, x, y, &x0, &y0);
                        mat_apply(&cur.mat, x + w, y + h, &x1, &y1);
                        if (rx > 0) {
                            int rpx = mat_scale_val(&cur.mat, rx);
                            diag_cmd_round_rect(&sc, x0, y0, x1 - x0, y1 - y0, rpx,
                                                cur.has_fill, cur.fill, cur.has_stroke, cur.stroke, sw, cur.dash);
                        } else {
                            diag_cmd_rect(&sc, x0, y0, x1 - x0, y1 - y0,
                                          cur.has_fill, cur.fill, cur.has_stroke, cur.stroke, sw, cur.dash);
                        }
                    }
                } else if (tl == 6 && xp_strnicmp(tag, "circle", 6) == 0) {
                    int cx = attr_fixed100(attrs, ac, "cx", 0);
                    int cy = attr_fixed100(attrs, ac, "cy", 0);
                    int r  = attr_fixed100(attrs, ac, "r", 0);
                    if (r > 0) {
                        int x0, y0, x1, y1, sw = mat_scale_val(&cur.mat, cur.stroke_w100);
                        if (sw < 1) sw = 1;
                        mat_apply(&cur.mat, cx - r, cy - r, &x0, &y0);
                        mat_apply(&cur.mat, cx + r, cy + r, &x1, &y1);
                        diag_cmd_ellipse(&sc, x0, y0, x1 - x0, y1 - y0,
                                         cur.has_fill, cur.fill, cur.has_stroke, cur.stroke, sw, cur.dash);
                    }
                } else if (tl == 7 && xp_strnicmp(tag, "ellipse", 7) == 0) {
                    int cx = attr_fixed100(attrs, ac, "cx", 0);
                    int cy = attr_fixed100(attrs, ac, "cy", 0);
                    int rx = attr_fixed100(attrs, ac, "rx", 0);
                    int ry = attr_fixed100(attrs, ac, "ry", 0);
                    if (rx > 0 && ry > 0) {
                        int x0, y0, x1, y1, sw = mat_scale_val(&cur.mat, cur.stroke_w100);
                        if (sw < 1) sw = 1;
                        mat_apply(&cur.mat, cx - rx, cy - ry, &x0, &y0);
                        mat_apply(&cur.mat, cx + rx, cy + ry, &x1, &y1);
                        diag_cmd_ellipse(&sc, x0, y0, x1 - x0, y1 - y0,
                                         cur.has_fill, cur.fill, cur.has_stroke, cur.stroke, sw, cur.dash);
                    }
                } else if (tl == 4 && xp_strnicmp(tag, "line", 4) == 0) {
                    int x1 = attr_fixed100(attrs, ac, "x1", 0);
                    int y1 = attr_fixed100(attrs, ac, "y1", 0);
                    int x2 = attr_fixed100(attrs, ac, "x2", 0);
                    int y2 = attr_fixed100(attrs, ac, "y2", 0);
                    int ox1, oy1, ox2, oy2, sw = mat_scale_val(&cur.mat, cur.stroke_w100);
                    if (sw < 1) sw = 1;
                    mat_apply(&cur.mat, x1, y1, &ox1, &oy1);
                    mat_apply(&cur.mat, x2, y2, &ox2, &oy2);
                    if (cur.has_stroke) {
                        diag_cmd_line(&sc, ox1, oy1, ox2, oy2, cur.stroke, sw, cur.dash);
                    }
                } else if ((tl == 8 && xp_strnicmp(tag, "polyline", 8) == 0) ||
                           (tl == 7 && xp_strnicmp(tag, "polygon", 7) == 0)) {
                    const SvgAttr* pa = find_attr(attrs, ac, "points");
                    if (pa) {
                        DiagPoint pts[128];
                        int pcnt = 0;
                        size_t pp = 0;
                        int vx, vy;
                        int sw = mat_scale_val(&cur.mat, cur.stroke_w100);
                        if (sw < 1) sw = 1;
                        while (pcnt < 128 && next_fixed100(pa->v, pa->vl, &pp, &vx) &&
                               next_fixed100(pa->v, pa->vl, &pp, &vy)) {
                            mat_apply(&cur.mat, vx, vy, &pts[pcnt].x, &pts[pcnt].y);
                            pcnt++;
                        }
                        if (tl == 7 && pcnt >= 3) {
                            diag_cmd_polygon(&sc, pts, (uint32_t)pcnt, cur.has_fill, cur.fill,
                                             cur.has_stroke, cur.stroke, sw, cur.dash);
                        } else if (pcnt >= 2 && cur.has_stroke) {
                            diag_cmd_polyline(&sc, pts, (uint32_t)pcnt, cur.stroke, sw, cur.dash);
                        }
                    }
                } else if (tl == 4 && xp_strnicmp(tag, "path", 4) == 0) {
                    const SvgAttr* da = find_attr(attrs, ac, "d");
                    if (da) svg_emit_path(&sc, &cur, da->v, da->vl);
                } else if (tl == 4 && xp_strnicmp(tag, "text", 4) == 0 && !self_close) {
                    int x = attr_fixed100(attrs, ac, "x", 0);
                    int y = attr_fixed100(attrs, ac, "y", 0);
                    size_t cs = pr->pos, ce;
                    while (pr->pos < pr->len && pr->s[pr->pos] != '<') pr->pos++;
                    ce = pr->pos;
                    if (ce > cs) {
                        int ox, oy;
                        int fpx = mat_scale_val(&cur.mat, cur.font_px * 100);
                        size_t wlen = 0;
                        WCHAR* wtxt;
                        if (fpx < 8) fpx = 8;
                        mat_apply(&cur.mat, x, y, &ox, &oy);
                        /* Decode simple XML entities &amp; &lt; &gt; &quot; */
                        {
                            XpBuf dec;
                            size_t k;
                            xp_buf_init(&dec);
                            for (k = cs; k < ce; k++) {
                                if (pr->s[k] == '&') {
                                    if (k + 4 < ce && xp_strnicmp(pr->s + k, "&amp;", 5) == 0) { xp_buf_append_ch(&dec, '&'); k += 4; continue; }
                                    if (k + 3 < ce && xp_strnicmp(pr->s + k, "&lt;", 4) == 0) { xp_buf_append_ch(&dec, '<'); k += 3; continue; }
                                    if (k + 3 < ce && xp_strnicmp(pr->s + k, "&gt;", 4) == 0) { xp_buf_append_ch(&dec, '>'); k += 3; continue; }
                                    if (k + 5 < ce && xp_strnicmp(pr->s + k, "&quot;", 6) == 0) { xp_buf_append_ch(&dec, '"'); k += 5; continue; }
                                }
                                xp_buf_append_ch(&dec, pr->s[k]);
                            }
                            wtxt = xp_utf8_to_wide(dec.data ? dec.data : "", dec.len, &wlen);
                            xp_buf_free(&dec);
                        }
                        if (wtxt && wlen > 0) {
                            int bx = ox;
                            int bw_box = 400;
                            if (cur.align_h == DALIGN_CENTER) bx = ox - bw_box / 2;
                            else if (cur.align_h == DALIGN_RIGHT) bx = ox - bw_box;
                            diag_cmd_text(&sc, bx, oy - fpx, bw_box, fpx + 6, wtxt, wlen,
                                          cur.has_fill ? cur.fill : RGB(0, 0, 0),
                                          fpx, cur.bold, cur.italic, cur.align_h, DVALIGN_MIDDLE);
                        }
                        xp_free(wtxt);
                    }
                }
            }
        }
    }

    if (sc.width > 0 && sc.height > 0 && sc.cmd_count > 0) {
        bmp = diagram_render_bitmap(NULL, &sc, &dth, NULL, 100, &bw, &bh);
    }
    diagram_scene_free(&sc);
    xp_free(pr);

    if (out_w) *out_w = bw;
    if (out_h) *out_h = bh;
    return bmp;
}

HBITMAP svg_load_file_to_bitmap(const WCHAR* path, int* out_w, int* out_h) {
    size_t len = 0;
    XpEncoding enc;
    char* utf8;
    HBITMAP bmp;
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!path || !path[0]) return NULL;
    utf8 = xp_read_file_as_utf8(path, &len, &enc);
    if (!utf8) return NULL;
    bmp = svg_render_utf8_to_bitmap(utf8, len, out_w, out_h);
    xp_free(utf8);
    return bmp;
}

int svg_probe_file_size(const WCHAR* path, int* out_w, int* out_h) {
    HANDLE hf;
    char buf[2048];
    DWORD got = 0;
    size_t pos = 0, len;
    int doc_w = 320, doc_h = 200;
    int found_svg = 0;

    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!path || !path[0]) return 0;

    hf = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                     NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return 0;
    ReadFile(hf, buf, sizeof(buf) - 1, &got, NULL);
    CloseHandle(hf);
    if (got == 0) return 0;
    buf[got] = 0;
    len = (size_t)got;

    while (pos < len) {
        size_t tag_s, tag_e;
        SvgAttr attrs[24];
        int ac = 0;
        while (pos < len && buf[pos] != '<') pos++;
        if (pos >= len) break;
        pos++;
        if (pos >= len) break;
        if (buf[pos] == '!' || buf[pos] == '?') {
            if (pos + 2 < len && buf[pos] == '!' && buf[pos + 1] == '-' && buf[pos + 2] == '-') {
                pos += 3;
                while (pos + 2 < len && !(buf[pos] == '-' && buf[pos + 1] == '-' && buf[pos + 2] == '>')) pos++;
                if (pos + 2 < len) pos += 3;
            } else {
                while (pos < len && buf[pos] != '>') pos++;
                if (pos < len) pos++;
            }
            continue;
        }
        if (buf[pos] == '/') {
            while (pos < len && buf[pos] != '>') pos++;
            if (pos < len) pos++;
            continue;
        }
        tag_s = pos;
        while (pos < len && buf[pos] != ' ' && buf[pos] != '\t' &&
               buf[pos] != '\r' && buf[pos] != '\n' && buf[pos] != '>' && buf[pos] != '/') pos++;
        tag_e = pos;
        while (pos < len && buf[pos] != '>') {
            while (pos < len && (buf[pos] == ' ' || buf[pos] == '\t' ||
                   buf[pos] == '\r' || buf[pos] == '\n')) pos++;
            if (pos >= len || buf[pos] == '>') break;
            if (buf[pos] == '/') { pos++; continue; }
            {
                size_t ks = pos, ke, vs, ve;
                char qch;
                while (pos < len && buf[pos] != '=' && buf[pos] != '>' && buf[pos] != ' ') pos++;
                ke = pos;
                while (pos < len && (buf[pos] == ' ' || buf[pos] == '=')) pos++;
                if (pos < len && (buf[pos] == '"' || buf[pos] == '\'')) {
                    qch = buf[pos++];
                    vs = pos;
                    while (pos < len && buf[pos] != qch) pos++;
                    ve = pos;
                    if (pos < len) pos++;
                    if (ac < 24) {
                        attrs[ac].k = buf + ks; attrs[ac].kl = ke - ks;
                        attrs[ac].v = buf + vs; attrs[ac].vl = ve - vs;
                        ac++;
                    }
                } else {
                    while (pos < len && buf[pos] != ' ' && buf[pos] != '>') pos++;
                }
            }
        }
        if (pos < len && buf[pos] == '>') pos++;
        if (tag_e - tag_s == 3 && xp_strnicmp(buf + tag_s, "svg", 3) == 0) {
            const SvgAttr* vb = find_attr(attrs, ac, "viewBox");
            int w100 = attr_fixed100(attrs, ac, "width", 0);
            int h100 = attr_fixed100(attrs, ac, "height", 0);
            int vb_x = 0, vb_y = 0, vb_w = 0, vb_h = 0, has_vb = 0;
            if (vb) {
                size_t vp = 0;
                if (next_fixed100(vb->v, vb->vl, &vp, &vb_x) &&
                    next_fixed100(vb->v, vb->vl, &vp, &vb_y) &&
                    next_fixed100(vb->v, vb->vl, &vp, &vb_w) &&
                    next_fixed100(vb->v, vb->vl, &vp, &vb_h) &&
                    vb_w > 0 && vb_h > 0) {
                    has_vb = 1;
                }
            }
            if (w100 > 0 && h100 > 0) {
                doc_w = w100 / 100;
                doc_h = h100 / 100;
            } else if (has_vb) {
                doc_w = vb_w / 100;
                doc_h = vb_h / 100;
            }
            if (doc_w < 16) doc_w = 16;
            if (doc_h < 16) doc_h = 16;
            if (doc_w > 1600) { doc_h = MulDiv(doc_h, 1600, doc_w); doc_w = 1600; }
            if (doc_h > 1600) { doc_w = MulDiv(doc_w, 1600, doc_h); doc_h = 1600; }
            found_svg = 1;
            break;
        }
    }
    if (!found_svg) return 0;
    if (out_w) *out_w = doc_w;
    if (out_h) *out_h = doc_h;
    return 1;
}
