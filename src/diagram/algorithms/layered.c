#include "layered.h"

/* =========================================================================
 * Sugiyama Layered Graph Layout Algorithm (Pure C, Zero-CRT)
 *  Stage 1: Cycle Breaking (DFS back-edge reversal preserving original dir)
 *  Stage 2: Longest-Path Layer Assignment (ranking)
 *  Stage 3: Crossing Minimization (4 bidirectional Barycenter sweeps)
 *  Stage 4: Coordinate Assignment (TD/TB/BT/LR/RL + cluster bounds)
 *  Stage 5: Multi-edge separation, Self-loop arcs & Node-boundary routing
 * ========================================================================= */

static int lg_grow(void** p, int* cap, int need, size_t esz) {
    int ncap;
    void* np;
    if (need <= *cap) return 1;
    ncap = *cap ? *cap * 2 : 16;
    while (ncap < need) ncap *= 2;
    np = xp_realloc(*p, (size_t)ncap * esz);
    if (!np) return 0;
    *p = np;
    *cap = ncap;
    return 1;
}

void lg_init(LgGraph* g, LgDir dir) {
    memset(g, 0, sizeof(*g));
    g->dir      = dir;
    g->rank_sep = 54;
    g->node_sep = 34;
    g->margin   = 26;
}

void lg_free(LgGraph* g) {
    xp_free(g->nodes);
    xp_free(g->edges);
    xp_free(g->clusters);
    memset(g, 0, sizeof(*g));
}

int lg_add_node(LgGraph* g, int w, int h, int cluster_id, LgShape shape) {
    int idx;
    if (g->node_count >= LG_MAX_NODES) return -1;
    if (!lg_grow((void**)&g->nodes, &g->node_cap, g->node_count + 1, sizeof(LgNode))) return -1;
    idx = g->node_count++;
    memset(&g->nodes[idx], 0, sizeof(LgNode));
    g->nodes[idx].w          = w > 20 ? w : 20;
    g->nodes[idx].h          = h > 20 ? h : 20;
    g->nodes[idx].cluster_id = cluster_id;
    g->nodes[idx].shape      = shape;
    return idx;
}

int lg_add_edge(LgGraph* g, int from, int to, int label_w, int label_h) {
    int idx;
    if (from < 0 || from >= g->node_count || to < 0 || to >= g->node_count) return -1;
    if (g->edge_count >= LG_MAX_EDGES) return -1;
    if (!lg_grow((void**)&g->edges, &g->edge_cap, g->edge_count + 1, sizeof(LgEdge))) return -1;
    idx = g->edge_count++;
    memset(&g->edges[idx], 0, sizeof(LgEdge));
    g->edges[idx].from    = from;
    g->edges[idx].to      = to;
    g->edges[idx].label_w = label_w;
    g->edges[idx].label_h = label_h;
    return idx;
}

int lg_add_cluster(LgGraph* g, int parent_id, int title_h, int pad) {
    int idx;
    if (g->cluster_count >= LG_MAX_CLUSTERS) return -1;
    if (!lg_grow((void**)&g->clusters, &g->cluster_cap, g->cluster_count + 1, sizeof(LgCluster))) return -1;
    idx = g->cluster_count++;
    memset(&g->clusters[idx], 0, sizeof(LgCluster));
    g->clusters[idx].parent_id = parent_id;
    g->clusters[idx].title_h   = title_h;
    g->clusters[idx].pad       = pad > 8 ? pad : 16;
    return idx;
}

/* Stage 1: Iterative DFS cycle breaking (reverses back-edges temporarily) */
static void break_cycles(LgGraph* g) {
    uint8_t state[LG_MAX_NODES]; /* 0=unvisited, 1=visiting, 2=done */
    int stack_node[LG_MAX_NODES];
    int stack_edge[LG_MAX_NODES];
    int start;

    memset(state, 0, sizeof(state));
    for (start = 0; start < g->node_count; start++) {
        int sp = 0;
        if (state[start] != 0) continue;
        state[start] = 1;
        stack_node[0] = start;
        stack_edge[0] = 0;
        sp = 1;

        while (sp > 0) {
            int u = stack_node[sp - 1];
            int ei = stack_edge[sp - 1];
            int found = 0;
            while (ei < g->edge_count) {
                LgEdge* e = &g->edges[ei];
                ei++;
                if (e->from == u && e->to != u) {
                    int v = e->to;
                    if (state[v] == 1) {
                        /* Back-edge detected -> reverse for acyclic ranking */
                        e->reversed = 1;
                    } else if (state[v] == 0) {
                        stack_edge[sp - 1] = ei;
                        state[v] = 1;
                        if (sp < LG_MAX_NODES) {
                            stack_node[sp] = v;
                            stack_edge[sp] = 0;
                            sp++;
                        }
                        found = 1;
                        break;
                    }
                }
            }
            if (!found) {
                state[u] = 2;
                sp--;
            }
        }
    }
}

/* Effective directed endpoints after cycle breaking */
static int eff_src(const LgEdge* e) { return e->reversed ? e->to : e->from; }
static int eff_dst(const LgEdge* e) { return e->reversed ? e->from : e->to; }

/* Stage 2: Longest-path topological ranking */
static int assign_ranks(LgGraph* g) {
    int indeg[LG_MAX_NODES];
    int queue[LG_MAX_NODES];
    int qh = 0, qt = 0;
    int i, max_rank = 0;

    memset(indeg, 0, sizeof(indeg));
    for (i = 0; i < g->node_count; i++) g->nodes[i].rank = 0;

    for (i = 0; i < g->edge_count; i++) {
        int u = eff_src(&g->edges[i]);
        int v = eff_dst(&g->edges[i]);
        if (u != v) indeg[v]++;
    }

    for (i = 0; i < g->node_count; i++) {
        if (indeg[i] == 0) queue[qt++] = i;
    }

    while (qh < qt) {
        int u = queue[qh++];
        for (i = 0; i < g->edge_count; i++) {
            int eu = eff_src(&g->edges[i]);
            int ev = eff_dst(&g->edges[i]);
            if (eu == u && ev != u) {
                if (g->nodes[ev].rank < g->nodes[u].rank + 1) {
                    g->nodes[ev].rank = g->nodes[u].rank + 1;
                }
                indeg[ev]--;
                if (indeg[ev] == 0 && qt < LG_MAX_NODES) {
                    queue[qt++] = ev;
                }
            }
        }
    }

    for (i = 0; i < g->node_count; i++) {
        if (g->nodes[i].rank > max_rank) max_rank = g->nodes[i].rank;
    }
    return max_rank + 1;
}

/* Stage 3: Barycenter Crossing Minimization */
static void minimize_crossings(LgGraph* g, int num_ranks) {
    int layer_nodes[LG_MAX_NODES];
    int layer_start[LG_MAX_NODES + 1];
    int layer_cnt[LG_MAX_NODES];
    int r, i, pass;

    if (num_ranks <= 1 || g->node_count <= 2) {
        for (i = 0; i < g->node_count; i++) g->nodes[i].order = i;
        return;
    }

    memset(layer_cnt, 0, (size_t)num_ranks * sizeof(int));
    for (i = 0; i < g->node_count; i++) layer_cnt[g->nodes[i].rank]++;

    layer_start[0] = 0;
    for (r = 0; r < num_ranks; r++) {
        layer_start[r + 1] = layer_start[r] + layer_cnt[r];
        layer_cnt[r] = 0;
    }

    for (i = 0; i < g->node_count; i++) {
        int rk = g->nodes[i].rank;
        int pos = layer_start[rk] + layer_cnt[rk]++;
        layer_nodes[pos] = i;
        g->nodes[i].order = layer_cnt[rk] - 1;
    }

    /* Group same-cluster nodes slightly together initially, then run 4 bidirectional barycenter sweeps */
    for (pass = 0; pass < 4; pass++) {
        int dir = (pass % 2 == 0) ? 1 : -1;
        int r_start = (dir > 0) ? 1 : (num_ranks - 2);
        int r_end   = (dir > 0) ? num_ranks : -1;

        for (r = r_start; r != r_end; r += dir) {
            int s = layer_start[r];
            int cnt = layer_start[r + 1] - s;
            int bary[LG_MAX_NODES];
            int j, k;
            if (cnt <= 1) continue;

            for (j = 0; j < cnt; j++) {
                int u = layer_nodes[s + j];
                int sum = 0, deg = 0;
                for (k = 0; k < g->edge_count; k++) {
                    int a = eff_src(&g->edges[k]);
                    int b = eff_dst(&g->edges[k]);
                    if (a == b) continue;
                    if (dir > 0 && b == u && g->nodes[a].rank < r) {
                        sum += g->nodes[a].order * 100;
                        deg++;
                    } else if (dir < 0 && a == u && g->nodes[b].rank > r) {
                        sum += g->nodes[b].order * 100;
                        deg++;
                    }
                }
                if (deg > 0) bary[j] = sum / deg;
                else bary[j] = g->nodes[u].order * 100 + 50;
                /* Slight cluster cohesion bias */
                if (g->nodes[u].cluster_id >= 0) {
                    bary[j] += (g->nodes[u].cluster_id % 7) * 8;
                }
            }

            /* Insertion sort by barycenter */
            for (j = 1; j < cnt; j++) {
                int key_n = layer_nodes[s + j];
                int key_b = bary[j];
                int m = j - 1;
                while (m >= 0 && bary[m] > key_b) {
                    layer_nodes[s + m + 1] = layer_nodes[s + m];
                    bary[m + 1] = bary[m];
                    m--;
                }
                layer_nodes[s + m + 1] = key_n;
                bary[m + 1] = key_b;
            }
            for (j = 0; j < cnt; j++) {
                g->nodes[layer_nodes[s + j]].order = j;
            }
        }
    }
}

/* Boundary intersection for edge endpoints (exact for rect, diamond, circle, hexagon) */
void lg_clip_to_node(const LgNode* n, int tx, int ty, int* out_x, int* out_y) {
    int cx = n->x + n->w / 2;
    int cy = n->y + n->h / 2;
    int dx = tx - cx;
    int dy = ty - cy;
    int hw = n->w / 2;
    int hh = n->h / 2;

    if (dx == 0 && dy == 0) { *out_x = cx; *out_y = cy; return; }
    if (hw < 1) hw = 1;
    if (hh < 1) hh = 1;

    if (n->shape == LG_SHAPE_DIAMOND) {
        /* |x|/hw + |y|/hh = 1 => t = 1 / (|dx|/hw + |dy|/hh) */
        int adx = dx < 0 ? -dx : dx;
        int ady = dy < 0 ? -dy : dy;
        int den = MulDiv(adx, 1024, hw) + MulDiv(ady, 1024, hh);
        if (den < 1) den = 1;
        *out_x = cx + MulDiv(dx, 1024, den);
        *out_y = cy + MulDiv(dy, 1024, den);
        return;
    }

    if (n->shape == LG_SHAPE_CIRCLE || n->shape == LG_SHAPE_DOUBLE_CIRCLE) {
        /* Ellipse: (dx/hw)^2 + (dy/hh)^2 = 1 */
        int nx = MulDiv(dx, 1024, hw);
        int ny = MulDiv(dy, 1024, hh);
        int mag = xp_isqrt(nx * nx + ny * ny);
        if (mag < 1) mag = 1;
        *out_x = cx + MulDiv(dx, 1024, mag);
        *out_y = cy + MulDiv(dy, 1024, mag);
        return;
    }

    /* Rectangle / Rounded / Stadium / Cylinder / Hexagon / Parallelogram */
    {
        int adx = dx < 0 ? -dx : dx;
        int ady = dy < 0 ? -dy : dy;
        /* Compare adx/hw vs ady/hh -> adx*hh vs ady*hw */
        if (adx * hh >= ady * hw) {
            int sx = (dx > 0) ? hw : -hw;
            *out_x = cx + sx;
            *out_y = cy + MulDiv(dy, hw, adx > 0 ? adx : 1);
        } else {
            int sy = (dy > 0) ? hh : -hh;
            *out_x = cx + MulDiv(dx, hh, ady > 0 ? ady : 1);
            *out_y = cy + sy;
        }
    }
}

/* Compute multi-edge counts for parallel edges between same unordered node pair */
static void tag_multi_edges(LgGraph* g) {
    int i, j;
    for (i = 0; i < g->edge_count; i++) {
        int a1 = g->edges[i].from, b1 = g->edges[i].to;
        int lo1 = a1 < b1 ? a1 : b1, hi1 = a1 < b1 ? b1 : a1;
        int total = 0, idx = 0;
        for (j = 0; j < g->edge_count; j++) {
            int a2 = g->edges[j].from, b2 = g->edges[j].to;
            int lo2 = a2 < b2 ? a2 : b2, hi2 = a2 < b2 ? b2 : a2;
            if (lo1 == lo2 && hi1 == hi2) {
                if (j == i) idx = total;
                total++;
            }
        }
        g->edges[i].multi_idx   = idx;
        g->edges[i].multi_total = total;
    }
}

void lg_layout(LgGraph* g) {
    int num_ranks;
    int horiz;
    int r, i;
    int* scratch;
    int* rank_depth;  /* max node height (TD) or width (LR) in each rank */
    int* rank_span;   /* sum of node widths (TD) or heights (LR) in each rank */
    int* rank_pos;
    int* ordered;
    int max_span = 0;
    int cur_primary;
    int extra_cluster_pad = (g->cluster_count > 0) ? 28 : 0;

    if (g->node_count <= 0) {
        g->total_w = 120;
        g->total_h = 80;
        return;
    }

    scratch = (int*)xp_calloc(LG_MAX_NODES * 4, sizeof(int));
    if (!scratch) return;
    rank_depth = scratch;
    rank_span  = scratch + LG_MAX_NODES;
    rank_pos   = scratch + LG_MAX_NODES * 2;
    ordered    = scratch + LG_MAX_NODES * 3;

    horiz = (g->dir == LG_DIR_LR || g->dir == LG_DIR_RL);

    break_cycles(g);
    num_ranks = assign_ranks(g);
    minimize_crossings(g, num_ranks);
    tag_multi_edges(g);

    /* Ensure extra spacing between ranks if edges carry labels */
    {
        int max_lbl = 0;
        for (i = 0; i < g->edge_count; i++) {
            int ls = horiz ? g->edges[i].label_w : g->edges[i].label_h;
            if (ls > max_lbl) max_lbl = ls;
        }
        if (max_lbl > 0) {
            int want = max_lbl + 28;
            if (want > g->rank_sep) g->rank_sep = want;
        }
    }

    for (r = 0; r < num_ranks; r++) {
        int count_in_r = 0;
        for (i = 0; i < g->node_count; i++) {
            if (g->nodes[i].rank == r) {
                int d = horiz ? g->nodes[i].w : g->nodes[i].h;
                int s = horiz ? g->nodes[i].h : g->nodes[i].w;
                if (d > rank_depth[r]) rank_depth[r] = d;
                rank_span[r] += s;
                count_in_r++;
            }
        }
        if (count_in_r > 1) rank_span[r] += (count_in_r - 1) * g->node_sep;
        if (rank_span[r] > max_span) max_span = rank_span[r];
    }

    /* Assign primary-axis rank coordinates */
    cur_primary = g->margin + extra_cluster_pad;
    for (r = 0; r < num_ranks; r++) {
        int rr = (g->dir == LG_DIR_BT || g->dir == LG_DIR_RL) ? (num_ranks - 1 - r) : r;
        int gap = g->rank_sep;
        /* Add subtle breathing room if rank crosses cluster boundary */
        rank_pos[rr] = cur_primary;
        cur_primary += rank_depth[rr] + gap;
    }

    /* Assign secondary-axis coordinates (centered per rank) */
    for (r = 0; r < num_ranks; r++) {
        int cnt = 0, j;
        int sec = g->margin + extra_cluster_pad + (max_span - rank_span[r]) / 2;

        for (i = 0; i < g->node_count; i++) {
            if (g->nodes[i].rank == r) ordered[cnt++] = i;
        }
        /* Sort by computed order */
        for (j = 1; j < cnt; j++) {
            int k = ordered[j];
            int m = j - 1;
            while (m >= 0 && g->nodes[ordered[m]].order > g->nodes[k].order) {
                ordered[m + 1] = ordered[m];
                m--;
            }
            ordered[m + 1] = k;
        }

        for (j = 0; j < cnt; j++) {
            LgNode* n = &g->nodes[ordered[j]];
            if (horiz) {
                n->x = rank_pos[r] + (rank_depth[r] - n->w) / 2;
                n->y = sec;
                sec += n->h + g->node_sep;
            } else {
                n->x = sec;
                n->y = rank_pos[r] + (rank_depth[r] - n->h) / 2;
                sec += n->w + g->node_sep;
            }
        }
    }

    /* Compute cluster bounding boxes (bottom-up for nested clusters) */
    for (i = g->cluster_count - 1; i >= 0; i--) {
        LgCluster* cl = &g->clusters[i];
        int minx = 0x3FFFFFFF, miny = 0x3FFFFFFF, maxx = -0x3FFFFFFF, maxy = -0x3FFFFFFF;
        int any = 0, k;
        for (k = 0; k < g->node_count; k++) {
            if (g->nodes[k].cluster_id == i) {
                if (g->nodes[k].x < minx) minx = g->nodes[k].x;
                if (g->nodes[k].y < miny) miny = g->nodes[k].y;
                if (g->nodes[k].x + g->nodes[k].w > maxx) maxx = g->nodes[k].x + g->nodes[k].w;
                if (g->nodes[k].y + g->nodes[k].h > maxy) maxy = g->nodes[k].y + g->nodes[k].h;
                any = 1;
            }
        }
        for (k = 0; k < g->cluster_count; k++) {
            if (g->clusters[k].parent_id == i && g->clusters[k].has_bounds) {
                if (g->clusters[k].x < minx) minx = g->clusters[k].x;
                if (g->clusters[k].y < miny) miny = g->clusters[k].y;
                if (g->clusters[k].x + g->clusters[k].w > maxx) maxx = g->clusters[k].x + g->clusters[k].w;
                if (g->clusters[k].y + g->clusters[k].h > maxy) maxy = g->clusters[k].y + g->clusters[k].h;
                any = 1;
            }
        }
        if (any) {
            cl->has_bounds = 1;
            cl->x = minx - cl->pad;
            cl->y = miny - cl->pad - cl->title_h;
            cl->w = (maxx - minx) + cl->pad * 2;
            cl->h = (maxy - miny) + cl->pad * 2 + cl->title_h;
        }
    }

    /* Push non-member nodes cleanly outside cluster boxes so subgraph frames never cut through them */
    for (i = 0; i < g->cluster_count; i++) {
        const LgCluster* cl = &g->clusters[i];
        int k;
        if (!cl->has_bounds) continue;
        for (k = 0; k < g->node_count; k++) {
            LgNode* n = &g->nodes[k];
            int cid = n->cluster_id;
            int is_member = 0;
            while (cid >= 0 && cid < g->cluster_count) {
                if (cid == i) { is_member = 1; break; }
                cid = g->clusters[cid].parent_id;
            }
            if (is_member) continue;
            if (!horiz) {
                if (n->y + n->h > cl->y && n->y < cl->y + cl->h &&
                    n->x < cl->x + cl->w + 18 && n->x + n->w > cl->x - 18) {
                    int ncx = n->x + n->w / 2;
                    int ccx = cl->x + cl->w / 2;
                    if (ncx >= ccx) n->x = cl->x + cl->w + 22;
                    else            n->x = cl->x - 22 - n->w;
                }
            } else {
                if (n->x + n->w > cl->x && n->x < cl->x + cl->w &&
                    n->y < cl->y + cl->h + 18 && n->y + n->h > cl->y - 18) {
                    int ncy = n->y + n->h / 2;
                    int ccy = cl->y + cl->h / 2;
                    if (ncy >= ccy) n->y = cl->y + cl->h + 22;
                    else            n->y = cl->y - 22 - n->h;
                }
            }
        }
    }

    /* Stage 5: Edge routing (self-loops, back-edges, long-span bypass, multi-edges, direct) */
    {
        int max_x = 0, max_y = 0;
        int min_x = 0x3FFFFFFF, min_y = 0x3FFFFFFF;
        int back_lane = 0;

        for (i = 0; i < g->node_count; i++) {
            if (g->nodes[i].x < min_x) min_x = g->nodes[i].x;
            if (g->nodes[i].y < min_y) min_y = g->nodes[i].y;
            if (g->nodes[i].x + g->nodes[i].w > max_x) max_x = g->nodes[i].x + g->nodes[i].w;
            if (g->nodes[i].y + g->nodes[i].h > max_y) max_y = g->nodes[i].y + g->nodes[i].h;
        }
        for (i = 0; i < g->cluster_count; i++) {
            if (g->clusters[i].has_bounds) {
                if (g->clusters[i].x < min_x) min_x = g->clusters[i].x;
                if (g->clusters[i].y < min_y) min_y = g->clusters[i].y;
                if (g->clusters[i].x + g->clusters[i].w > max_x) max_x = g->clusters[i].x + g->clusters[i].w;
                if (g->clusters[i].y + g->clusters[i].h > max_y) max_y = g->clusters[i].y + g->clusters[i].h;
            }
        }

        for (i = 0; i < g->edge_count; i++) {
            LgEdge* e = &g->edges[i];
            const LgNode* u = &g->nodes[e->from];
            const LgNode* v = &g->nodes[e->to];
            int ux = u->x + u->w / 2, uy = u->y + u->h / 2;
            int vx = v->x + v->w / 2, vy = v->y + v->h / 2;

            if (e->from == e->to) {
                /* Self-loop: route on outer side (left if a right neighbor exists on same rank) */
                int loop_w = 26 + e->multi_idx * 14;
                int has_right = 0, has_left = 0, k;
                for (k = 0; k < g->node_count; k++) {
                    if (k == e->from || g->nodes[k].rank != u->rank) continue;
                    if (g->nodes[k].x > u->x) has_right = 1;
                    if (g->nodes[k].x < u->x) has_left = 1;
                }
                if (has_right && !has_left) {
                    int lx = u->x;
                    e->route[0].x = lx;          e->route[0].y = uy - u->h / 4;
                    e->route[1].x = lx - loop_w; e->route[1].y = uy - u->h / 4;
                    e->route[2].x = lx - loop_w; e->route[2].y = uy + u->h / 4;
                    e->route[3].x = lx;          e->route[3].y = uy + u->h / 4;
                    e->route_count = 4;
                    e->label_x = lx - loop_w - (e->label_w > 0 ? e->label_w / 2 + 8 : 8);
                    e->label_y = uy;
                    if (lx - loop_w - e->label_w - 16 < min_x) min_x = lx - loop_w - e->label_w - 16;
                } else {
                    int rx = u->x + u->w;
                    e->route[0].x = rx;          e->route[0].y = uy - u->h / 4;
                    e->route[1].x = rx + loop_w; e->route[1].y = uy - u->h / 4;
                    e->route[2].x = rx + loop_w; e->route[2].y = uy + u->h / 4;
                    e->route[3].x = rx;          e->route[3].y = uy + u->h / 4;
                    e->route_count = 4;
                    e->label_x = rx + loop_w + (e->label_w > 0 ? e->label_w / 2 + 6 : 8);
                    e->label_y = uy;
                    if (rx + loop_w + e->label_w + 12 > max_x) max_x = rx + loop_w + e->label_w + 12;
                }
                continue;
            }

            if (e->reversed) {
                /* Cycle back-edge: route smoothly around outer side to avoid cutting through nodes! */
                int off = 24 + (back_lane++) * 18;
                if (horiz) {
                    int lane_y = max_y + off;
                    e->route[0].x = ux; e->route[0].y = u->y + u->h;
                    e->route[1].x = ux; e->route[1].y = lane_y;
                    e->route[2].x = vx; e->route[2].y = lane_y;
                    e->route[3].x = vx; e->route[3].y = v->y + v->h;
                    e->route_count = 4;
                    e->label_x = (ux + vx) / 2;
                    e->label_y = lane_y;
                    if (lane_y + 18 > max_y) max_y = lane_y + 18;
                } else {
                    int lane_x = max_x + off;
                    e->route[0].x = u->x + u->w; e->route[0].y = uy;
                    e->route[1].x = lane_x;      e->route[1].y = uy;
                    e->route[2].x = lane_x;      e->route[2].y = vy;
                    e->route[3].x = v->x + v->w; e->route[3].y = vy;
                    e->route_count = 4;
                    e->label_x = lane_x;
                    e->label_y = (uy + vy) / 2;
                    if (lane_x + e->label_w / 2 + 16 > max_x) max_x = lane_x + e->label_w / 2 + 16;
                }
                continue;
            }

            /* Normal edge (or multi-edge / long-span edge) */
            {
                int rank_diff = v->rank - u->rank;
                int spread = 0;
                int sx0, sy0, ex0, ey0;
                if (rank_diff < 0) rank_diff = -rank_diff;
                if (e->multi_total > 1) {
                    spread = (e->multi_idx * 2 - (e->multi_total - 1)) * 16;
                }

                if (spread != 0 || rank_diff > 1) {
                    /* Curved / dogleg 3-point route avoiding intermediate nodes */
                    int mx = (ux + vx) / 2;
                    int my = (uy + vy) / 2;
                    int bypass = spread;
                    if (bypass == 0 && rank_diff > 1) {
                        /* Check if straight center line intersects any intermediate node */
                        int k, hit = 0;
                        for (k = 0; k < g->node_count; k++) {
                            if (k == e->from || k == e->to) continue;
                            if (g->nodes[k].x - 6 <= mx && mx <= g->nodes[k].x + g->nodes[k].w + 6 &&
                                g->nodes[k].y - 6 <= my && my <= g->nodes[k].y + g->nodes[k].h + 6) {
                                hit = 1;
                                bypass = (mx < (max_x + min_x) / 2) ? -(g->nodes[k].w / 2 + 22) : (g->nodes[k].w / 2 + 22);
                                break;
                            }
                        }
                        (void)hit;
                    }
                    if (horiz) my += bypass;
                    else       mx += bypass;

                    lg_clip_to_node(u, mx, my, &sx0, &sy0);
                    lg_clip_to_node(v, mx, my, &ex0, &ey0);
                    e->route[0].x = sx0; e->route[0].y = sy0;
                    e->route[1].x = mx;  e->route[1].y = my;
                    e->route[2].x = ex0; e->route[2].y = ey0;
                    e->route_count = 3;
                    e->label_x = mx;
                    e->label_y = my;
                    if (mx + e->label_w / 2 > max_x) max_x = mx + e->label_w / 2;
                    if (mx - e->label_w / 2 < min_x) min_x = mx - e->label_w / 2;
                    if (my + e->label_h / 2 > max_y) max_y = my + e->label_h / 2;
                    if (my - e->label_h / 2 < min_y) min_y = my - e->label_h / 2;
                } else {
                    lg_clip_to_node(u, vx, vy, &sx0, &sy0);
                    lg_clip_to_node(v, ux, uy, &ex0, &ey0);
                    e->route[0].x = sx0; e->route[0].y = sy0;
                    e->route[1].x = ex0; e->route[1].y = ey0;
                    e->route_count = 2;
                    e->label_x = (sx0 + ex0) / 2;
                    e->label_y = (sy0 + ey0) / 2;
                }
            }
        }

        /* Normalize all coordinates so min_x/min_y sits cleanly at g->margin */
        {
            int dx_shift = g->margin - min_x;
            int dy_shift = g->margin - min_y;
            if (dx_shift != 0 || dy_shift != 0) {
                for (i = 0; i < g->node_count; i++) {
                    g->nodes[i].x += dx_shift;
                    g->nodes[i].y += dy_shift;
                }
                for (i = 0; i < g->cluster_count; i++) {
                    if (g->clusters[i].has_bounds) {
                        g->clusters[i].x += dx_shift;
                        g->clusters[i].y += dy_shift;
                    }
                }
                for (i = 0; i < g->edge_count; i++) {
                    int p;
                    for (p = 0; p < g->edges[i].route_count; p++) {
                        g->edges[i].route[p].x += dx_shift;
                        g->edges[i].route[p].y += dy_shift;
                    }
                    g->edges[i].label_x += dx_shift;
                    g->edges[i].label_y += dy_shift;
                }
                max_x += dx_shift;
                max_y += dy_shift;
            }
            g->total_w = max_x + g->margin;
            g->total_h = max_y + g->margin;
        }
    }
    xp_free(scratch);
}
