#ifndef SHINKOU_DIAGRAM_LAYERED_H
#define SHINKOU_DIAGRAM_LAYERED_H

#include "../diagram.h"

/* =========================================================================
 * Sugiyama Layered Graph Layout Algorithm (Pure C, Zero-CRT)
 * Shared by Flowchart, Class Diagram, State Diagram, and ER Diagram.
 * Supports: TD/TB/BT/LR/RL orientations, cycle breaking, longest-path rank,
 * barycenter crossing minimization, subgraph clusters, self-loops,
 * multi-edge separation, and exact boundary clipping.
 * ========================================================================= */

typedef enum LgDir {
    LG_DIR_TD = 0, /* Top -> Down (TB) */
    LG_DIR_BT,     /* Bottom -> Top */
    LG_DIR_LR,     /* Left -> Right */
    LG_DIR_RL      /* Right -> Left */
} LgDir;

typedef enum LgShape {
    LG_SHAPE_RECT = 0,
    LG_SHAPE_ROUND,
    LG_SHAPE_STADIUM,
    LG_SHAPE_DIAMOND,
    LG_SHAPE_CIRCLE,
    LG_SHAPE_DOUBLE_CIRCLE,
    LG_SHAPE_CYLINDER,
    LG_SHAPE_HEXAGON,
    LG_SHAPE_PARALLELOGRAM,
    LG_SHAPE_TRAPEZOID,
    LG_SHAPE_SUBROUTINE,
    LG_SHAPE_ASYM
} LgShape;

#define LG_MAX_NODES    256
#define LG_MAX_EDGES    512
#define LG_MAX_CLUSTERS 48
#define LG_MAX_ROUTE    12

typedef struct LgNode {
    int     w;           /* input: node width (logical px) */
    int     h;           /* input: node height (logical px) */
    int     cluster_id;  /* input: -1 if none, else 0..cluster_count-1 */
    LgShape shape;       /* input: boundary shape for edge clipping */
    int     x;           /* output: top-left x */
    int     y;           /* output: top-left y */
    int     rank;        /* computed layer index */
    int     order;       /* computed order within layer */
} LgNode;

typedef struct LgEdge {
    int       from;
    int       to;
    int       reversed;      /* internal: 1 if temporarily reversed during cycle breaking */
    int       multi_idx;     /* 0, 1, 2... index among parallel edges between same pair */
    int       multi_total;   /* total parallel edges between same pair */
    int       label_w;       /* input: edge label width (0 if none) */
    int       label_h;       /* input: edge label height */
    DiagPoint route[LG_MAX_ROUTE]; /* output: routed polyline points */
    int       route_count;
    int       label_x;       /* output: center x of edge label */
    int       label_y;       /* output: center y of edge label */
} LgEdge;

typedef struct LgCluster {
    int parent_id;   /* -1 if top-level */
    int title_h;     /* input: header space reserved at top of cluster box */
    int pad;         /* input: padding around member nodes */
    int has_bounds;  /* output: 1 if non-empty */
    int x, y, w, h;  /* output: bounding box */
} LgCluster;

typedef struct LgGraph {
    LgDir      dir;
    int        rank_sep;     /* gap between layers (logical px, e.g. 48) */
    int        node_sep;     /* gap between sibling nodes (logical px, e.g. 32) */
    int        margin;       /* outer diagram margin (logical px, e.g. 24) */

    LgNode*    nodes;
    int        node_count;
    int        node_cap;

    LgEdge*    edges;
    int        edge_count;
    int        edge_cap;

    LgCluster* clusters;
    int        cluster_count;
    int        cluster_cap;

    int        total_w;      /* output: total scene width */
    int        total_h;      /* output: total scene height */
} LgGraph;

void lg_init(LgGraph* g, LgDir dir);
void lg_free(LgGraph* g);
int  lg_add_node(LgGraph* g, int w, int h, int cluster_id, LgShape shape);
int  lg_add_edge(LgGraph* g, int from, int to, int label_w, int label_h);
int  lg_add_cluster(LgGraph* g, int parent_id, int title_h, int pad);

/* Run full Sugiyama layered layout & edge routing */
void lg_layout(LgGraph* g);

/* Compute intersection of ray from center of node toward (tx, ty) with node boundary */
void lg_clip_to_node(const LgNode* n, int tx, int ty, int* out_x, int* out_y);

#endif /* SHINKOU_DIAGRAM_LAYERED_H */
