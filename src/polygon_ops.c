#include "polygon_ops.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "geometry_utils.h"

/* first allocations of the overlay's growable arrays */
#define SPLITS_INITIAL_CAPACITY 64
#define VERTICES_INITIAL_CAPACITY 64
#define RINGS_INITIAL_CAPACITY 8
#define PARTS_INITIAL_CAPACITY 4

/* ==== planar overlay ======================================================================================== */

typedef struct {
    DPoint a, b;
    int source;          /* 0 = subject polygon, 1 = second ring (bounds / buffer) */
} Seg;

typedef struct {
    int seg;
    double t;            /* position along the segment, 0..1 */
    DPoint p;
} Split;

typedef struct {
    int u, v;            /* vertex indices, u < v */
} Edge;

typedef bool (*InsideFn)(const void *ctx, double x, double y);

typedef struct {
    DPoint *v;           /* shell vertices, counter-clockwise, not closed */
    size_t n;
    double area;         /* shell area minus hole areas */
} Part;

typedef struct {
    Part *items;
    size_t len, cap;
} PartList;

static void parts_free(PartList *pl) {
    for (size_t i = 0; i < pl->len; i++)
        free(pl->items[i].v);
    free(pl->items);
    pl->items = NULL;
    pl->len = 0;
    pl->cap = 0;
}

static inline double orient(DPoint a, DPoint b, DPoint c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

/* parameter of p projected on segment a-b (0 at a, 1 at b) */
static double seg_param(DPoint a, DPoint b, DPoint p) {
    double dx = b.x - a.x;
    double dy = b.y - a.y;
    return ((p.x - a.x) * dx + (p.y - a.y) * dy) / (dx * dx + dy * dy);
}

typedef struct {
    Split *items;
    size_t len, cap;
} SplitVec;

#define VERTEX_MERGE_TOLERANCE 1e-9    /* relative distance at which intersection points are merged */

static void add_split(SplitVec *sv, int seg, DPoint p, double t) {
    if (sv->len == sv->cap) {
        sv->cap = sv->cap ? sv->cap * 2 : SPLITS_INITIAL_CAPACITY;
        sv->items = xrealloc(sv->items, sv->cap * sizeof(Split));
    }
    sv->items[sv->len].seg = seg;
    sv->items[sv->len].t = t;
    sv->items[sv->len].p = p;
    sv->len++;
}

/* Splits segment `seg` (from a to b) at p if p lies strictly inside it. */
static void split_inside_segment(SplitVec *sv, int seg, DPoint a, DPoint b, DPoint p) {
    double t = seg_param(a, b, p);
    if (t > 0 && t < 1)
        add_split(sv, seg, p, t);
}

/* splits segments i and j at their common points */
static void intersect_segments(const Seg *segs, int i, int j, SplitVec *sv) {
    DPoint a = segs[i].a;
    DPoint b = segs[i].b;
    DPoint c = segs[j].a;
    DPoint d = segs[j].b;
    if (fmax(a.x, b.x) < fmin(c.x, d.x) || fmax(c.x, d.x) < fmin(a.x, b.x) ||
        fmax(a.y, b.y) < fmin(c.y, d.y) || fmax(c.y, d.y) < fmin(a.y, b.y))
        return;

    double o1 = orient(c, d, a);
    double o2 = orient(c, d, b);
    double o3 = orient(a, b, c);
    double o4 = orient(a, b, d);

    if ((o1 == 0 && o2 == 0) || (o3 == 0 && o4 == 0)) {
        /* collinear: the end points of each segment lying inside the other one split it */
        split_inside_segment(sv, i, a, b, c);
        split_inside_segment(sv, i, a, b, d);
        split_inside_segment(sv, j, c, d, a);
        split_inside_segment(sv, j, c, d, b);
        return;
    }

    /* an end point touching the inside of the other segment */
    if (o1 == 0)
        split_inside_segment(sv, j, c, d, a);
    if (o2 == 0)
        split_inside_segment(sv, j, c, d, b);
    if (o3 == 0)
        split_inside_segment(sv, i, a, b, c);
    if (o4 == 0)
        split_inside_segment(sv, i, a, b, d);

    /* proper crossing */
    if (((o1 > 0 && o2 < 0) || (o1 < 0 && o2 > 0)) && ((o3 > 0 && o4 < 0) || (o3 < 0 && o4 > 0))) {
        double t = o1 / (o1 - o2);
        DPoint p = {a.x + t * (b.x - a.x), a.y + t * (b.y - a.y)};
        /* exact coordinates on axis-parallel segments */
        if (c.x == d.x)
            p.x = c.x;
        if (c.y == d.y)
            p.y = c.y;
        if (a.x == b.x)
            p.x = a.x;
        if (a.y == b.y)
            p.y = a.y;
        double s = o3 / (o3 - o4);
        add_split(sv, i, p, t);
        add_split(sv, j, p, s);
    }
}

typedef struct {
    DPoint *items;
    size_t len, cap;
    double eps;
} VertexPool;

/* index of p in the pool (an existing vertex within eps, or p added) */
static int pool_add(VertexPool *vp, DPoint p) {
    for (size_t k = 0; k < vp->len; k++)
        if (fabs(vp->items[k].x - p.x) <= vp->eps && fabs(vp->items[k].y - p.y) <= vp->eps)
            return (int) k;
    if (vp->len == vp->cap) {
        vp->cap = vp->cap ? vp->cap * 2 : VERTICES_INITIAL_CAPACITY;
        vp->items = xrealloc(vp->items, vp->cap * sizeof(DPoint));
    }
    vp->items[vp->len] = p;
    vp->len++;
    return (int) (vp->len - 1);
}

static int cmp_split(const void *pa, const void *pb) {
    const Split *a = pa;
    const Split *b = pb;
    if (a->seg != b->seg)
        return a->seg < b->seg ? -1 : 1;
    if (a->t != b->t)
        return a->t < b->t ? -1 : 1;
    return 0;
}

static int cmp_edge(const void *pa, const void *pb) {
    const Edge *a = pa;
    const Edge *b = pb;
    if (a->u != b->u)
        return a->u < b->u ? -1 : 1;
    if (a->v != b->v)
        return a->v < b->v ? -1 : 1;
    return 0;
}

/* distance along the ray m + t * dir to the nearest edge other than `self` (INFINITY if none) */
static double ray_hit(const DPoint *vertices, const Edge *edges, size_t ne, size_t self, DPoint m, DPoint dir) {
    double best = INFINITY;
    for (size_t k = 0; k < ne; k++) {
        if (k == self)
            continue;
        DPoint p = vertices[edges[k].u];
        DPoint q = vertices[edges[k].v];
        DPoint e = {q.x - p.x, q.y - p.y};
        double den = dir.x * e.y - dir.y * e.x;
        if (den == 0)
            continue;
        DPoint w = {p.x - m.x, p.y - m.y};
        double t = (w.x * e.y - w.y * e.x) / den;
        double s = (w.x * dir.y - w.y * dir.x) / den;
        if (t > 0 && s >= 0 && s <= 1 && t < best)
            best = t;
    }
    return best;
}

/* Step 1: the non-degenerate segments of both rings (subject first) in segs, which must hold
 * n_subject + n_second segments. *scale = the largest absolute coordinate (at least 1). Returns the count. */
static int collect_segments(const DPoint *subject, size_t n_subject, const DPoint *second, size_t n_second,
                            Seg *segs, double *scale) {
    int ns = 0;
    *scale = 1;
    for (int source = 0; source < 2; source++) {
        const DPoint *ring = source == 0 ? subject : second;
        size_t n = source == 0 ? n_subject : n_second;
        for (size_t i = 0; i < n; i++) {
            DPoint a = ring[i];
            DPoint b = ring[(i + 1) % n];
            *scale = fmax(*scale, fmax(fabs(a.x), fabs(a.y)));
            if (a.x == b.x && a.y == b.y)
                continue;
            segs[ns].a = a;
            segs[ns].b = b;
            segs[ns].source = source;
            ns++;
        }
    }
    return ns;
}

/* Step 2: the atomic edges - segments split at their end points and all intersections, nearly equal points
 * merged into the vertices of vp; sorted and without duplicates. Returns the edges (malloc'ed), *ne of them. */
static Edge *atomic_edges(const Seg *segs, int ns, VertexPool *vp, size_t *ne) {
    SplitVec sv = {0};
    for (int i = 0; i < ns; i++) {
        add_split(&sv, i, segs[i].a, 0.0);
        add_split(&sv, i, segs[i].b, 1.0);
    }
    for (int i = 0; i < ns; i++)
        for (int j = i + 1; j < ns; j++)
            if (segs[i].source == 0 || segs[j].source == 0)    /* the second ring is simple */
                intersect_segments(segs, i, j, &sv);
    qsort(sv.items, sv.len, sizeof(Split), cmp_split);

    Edge *edges = xmalloc(sizeof(Edge) * (sv.len + 1));
    size_t count = 0;
    int prev_v = -1;
    int prev_seg = -1;
    for (size_t k = 0; k < sv.len; k++) {
        int v = pool_add(vp, sv.items[k].p);
        if (sv.items[k].seg == prev_seg && v != prev_v) {
            edges[count].u = prev_v < v ? prev_v : v;
            edges[count].v = prev_v < v ? v : prev_v;
            count++;
        }
        prev_seg = sv.items[k].seg;
        prev_v = v;
    }
    free(sv.items);

    qsort(edges, count, sizeof(Edge), cmp_edge);
    size_t unique = 0;
    for (size_t k = 0; k < count; k++) {
        if (unique == 0 || cmp_edge(&edges[unique - 1], &edges[k]) != 0) {
            edges[unique] = edges[k];
            unique++;
        }
    }
    *ne = unique;
    return edges;
}

/* Step 3: the edges separating inside from outside, directed with the inside on the left (from[k] -> to[k];
 * both arrays hold ne entries). Returns their number. */
static size_t boundary_edges(const DPoint *vertices, const Edge *edges, size_t ne, InsideFn inside,
                             const void *ctx, int *from, int *to) {
    size_t nh = 0;
    for (size_t k = 0; k < ne; k++) {
        DPoint a = vertices[edges[k].u];
        DPoint b = vertices[edges[k].v];
        DPoint m = {(a.x + b.x) / 2, (a.y + b.y) / 2};
        double len = hypot(b.x - a.x, b.y - a.y);
        DPoint left = {-(b.y - a.y) / len, (b.x - a.x) / len};
        DPoint right = {-left.x, -left.y};
        /* a point half-way to the nearest other edge on each side */
        double tl = ray_hit(vertices, edges, ne, k, m, left);
        double tr = ray_hit(vertices, edges, ne, k, m, right);
        if (!isfinite(tl))
            tl = len;
        if (!isfinite(tr))
            tr = len;
        bool in_left = inside(ctx, m.x + left.x * tl / 2, m.y + left.y * tl / 2);
        bool in_right = inside(ctx, m.x + right.x * tr / 2, m.y + right.y * tr / 2);
        if (in_left == in_right)
            continue;
        from[nh] = in_left ? edges[k].u : edges[k].v;
        to[nh] = in_left ? edges[k].v : edges[k].u;
        nh++;
    }
    return nh;
}

typedef struct {
    DPoint *v;           /* owned */
    size_t n;
    double signed_area;  /* > 0: counter-clockwise shell, < 0: clockwise hole */
} RawRing;

typedef struct {
    RawRing *items;      /* owned */
    size_t len, cap;
} RingList;

static void rings_push(RingList *rl, const DPointVec *ring, double signed_area) {
    if (rl->len == rl->cap) {
        rl->cap = rl->cap ? rl->cap * 2 : RINGS_INITIAL_CAPACITY;
        rl->items = xrealloc(rl->items, rl->cap * sizeof(RawRing));
    }
    RawRing *r = &rl->items[rl->len];
    r->v = xmalloc(ring->len * sizeof(DPoint));
    memcpy(r->v, ring->data, ring->len * sizeof(DPoint));
    r->n = ring->len;
    r->signed_area = signed_area;
    rl->len++;
}

static double ring_signed_area2(const DPointVec *ring) {
    double s = 0;
    for (size_t i = 0; i < ring->len; i++) {
        DPoint p = ring->data[i];
        DPoint q = ring->data[(i + 1) % ring->len];
        s += p.x * q.y - q.x * p.y;
    }
    return s;
}

/* Edge that continues the ring after edge h: of the edges leaving its end vertex, the first one clockwise from
 * the way back. (size_t) -1 if there is none. */
static size_t next_ring_edge(const DPoint *vertices, const int *from, const int *to, size_t nh, size_t h) {
    DPoint b = vertices[to[h]];
    DPoint a = vertices[from[h]];
    double back = atan2(a.y - b.y, a.x - b.x);
    size_t best = (size_t) -1;
    double best_turn = INFINITY;
    for (size_t k = 0; k < nh; k++) {
        if (from[k] != to[h])
            continue;
        DPoint c = vertices[to[k]];
        double turn = back - atan2(c.y - b.y, c.x - b.x);
        while (turn <= 0)
            turn += 2 * PI;
        while (turn > 2 * PI)
            turn -= 2 * PI;
        if (turn < best_turn) {
            best_turn = turn;
            best = k;
        }
    }
    return best;
}

/* Step 4: the directed boundary edges joined into closed rings with non-zero area. */
static void trace_rings(const DPoint *vertices, const int *from, const int *to, size_t nh, RingList *rings) {
    bool *used = xcalloc(nh + 1, sizeof(bool));
    DPointVec ring;
    dpv_init(&ring);
    for (size_t start = 0; start < nh; start++) {
        if (used[start])
            continue;
        ring.len = 0;
        size_t h = start;
        bool closed = false;
        for (size_t steps = 0; steps <= nh; steps++) {
            used[h] = true;
            dpv_push(&ring, vertices[from[h]]);
            size_t next = next_ring_edge(vertices, from, to, nh, h);
            if (next == (size_t) -1)
                break;
            if (next == start) {
                closed = true;
                break;
            }
            if (used[next])
                break;
            h = next;
        }
        if (!closed || ring.len < 3)
            continue;
        double s = ring_signed_area2(&ring);
        if (s == 0)
            continue;
        rings_push(rings, &ring, s / 2);
    }
    dpv_free(&ring);
    free(used);
}

/* Step 5: every shell (counter-clockwise ring) with the holes (clockwise rings) it contains becomes a part of
 * the result; the shells' vertex arrays move into the result. */
static void assemble_parts(RingList *rings, PartList *result) {
    RawRing *r = rings->items;
    size_t n = rings->len;
    /* the smallest shell containing each hole */
    int *owner = xmalloc(sizeof(int) * (n + 1));
    for (size_t i = 0; i < n; i++) {
        owner[i] = -1;
        if (r[i].signed_area > 0)
            continue;
        double best_area = INFINITY;
        for (size_t j = 0; j < n; j++) {
            if (r[j].signed_area <= 0 || r[j].signed_area >= best_area)
                continue;
            bool in = false;
            for (size_t k = 0; k < r[i].n && !in; k++)
                in = polygon_contains(r[j].v, r[j].n, r[i].v[k].x, r[i].v[k].y);
            if (in) {
                best_area = r[j].signed_area;
                owner[i] = (int) j;
            }
        }
    }
    for (size_t i = 0; i < n; i++) {
        if (r[i].signed_area <= 0)
            continue;
        double area = r[i].signed_area;
        for (size_t j = 0; j < n; j++)
            if (owner[j] == (int) i)
                area += r[j].signed_area;
        if (result->len == result->cap) {
            result->cap = result->cap ? result->cap * 2 : PARTS_INITIAL_CAPACITY;
            result->items = xrealloc(result->items, result->cap * sizeof(Part));
        }
        result->items[result->len].v = r[i].v;
        result->items[result->len].n = r[i].n;
        result->items[result->len].area = area;
        result->len++;
        r[i].v = NULL;
    }
    free(owner);
}

/* Overlay of the subject ring and a second (simple) ring; the parts of the area where inside() is true. */
static void overlay(const DPoint *subject, size_t n_subject, const DPoint *second, size_t n_second,
                    InsideFn inside, const void *ctx, PartList *result) {
    memset(result, 0, sizeof *result);

    Seg *segs = xmalloc(sizeof(Seg) * (n_subject + n_second + 1));
    double scale;
    int ns = collect_segments(subject, n_subject, second, n_second, segs, &scale);

    VertexPool vp = {0};
    vp.eps = VERTEX_MERGE_TOLERANCE * scale;
    size_t ne;
    Edge *edges = atomic_edges(segs, ns, &vp, &ne);
    free(segs);

    int *from = xmalloc(sizeof(int) * (ne + 1));
    int *to = xmalloc(sizeof(int) * (ne + 1));
    size_t nh = boundary_edges(vp.items, edges, ne, inside, ctx, from, to);
    free(edges);

    RingList rings = {0};
    trace_rings(vp.items, from, to, nh, &rings);
    free(from);
    free(to);
    free(vp.items);

    assemble_parts(&rings, result);
    for (size_t i = 0; i < rings.len; i++)
        free(rings.items[i].v);
    free(rings.items);
}

/* ==== crop_polygon_by_bounds ================================================================================= */

typedef struct {
    const DPoint *polygon;
    size_t np;
    const DPoint *bounds;
    size_t nb;
} CropCtx;

static bool crop_inside(const void *ctx, double x, double y) {
    const CropCtx *c = ctx;
    return polygon_contains(c->polygon, c->np, x, y) && polygon_contains(c->bounds, c->nb, x, y);
}

/* Shapely validity of the bounds polygon: at least 3 points, non-zero area, no crossing edges. */
static bool valid_simple_polygon(const DPoint *v, size_t n) {
    if (n < 3 || polygon_area(v, n) == 0)
        return false;
    for (size_t i = 0; i < n; i++) {
        for (size_t j = i + 1; j < n; j++) {
            if (j == i + 1 || (i == 0 && j == n - 1))
                continue;
            DPoint a = v[i];
            DPoint b = v[(i + 1) % n];
            DPoint c = v[j];
            DPoint d = v[(j + 1) % n];
            double o1 = orient(c, d, a);
            double o2 = orient(c, d, b);
            double o3 = orient(a, b, c);
            double o4 = orient(a, b, d);
            if (((o1 > 0 && o2 < 0) || (o1 < 0 && o2 > 0)) && ((o3 > 0 && o4 < 0) || (o3 < 0 && o4 > 0)))
                return false;
        }
    }
    return true;
}

void crop_polygon_by_bounds(const DPoint *bounds, size_t nb, const DPoint *vertices, size_t nv, DPointVec *out) {
    out->len = 0;
    /* a closing point repeating the first one is not needed */
    while (nb > 1 && bounds[nb - 1].x == bounds[0].x && bounds[nb - 1].y == bounds[0].y)
        nb--;
    if (!valid_simple_polygon(bounds, nb)) {
        for (size_t i = 0; i < nv; i++)
            dpv_push(out, vertices[i]);
        return;
    }
    if (nv < 3)
        return;

    CropCtx ctx = {vertices, nv, bounds, nb};
    PartList parts;
    overlay(vertices, nv, bounds, nb, crop_inside, &ctx, &parts);
    if (parts.len > 0) {
        size_t best = 0;
        for (size_t i = 1; i < parts.len; i++)
            if (parts.items[i].area > parts.items[best].area)
                best = i;
        /* Shapely/GEOS overlay results have clockwise shells: reverse, then close the ring */
        const Part *p = &parts.items[best];
        dpv_push(out, p->v[0]);
        for (size_t i = p->n - 1; i >= 1; i--)
            dpv_push(out, p->v[i]);
        dpv_push(out, p->v[0]);
    }
    parts_free(&parts);
}

/* ==== split_polygon ========================================================================================== */

#define BUFFER_QUADRANT_SEGMENTS 16    /* Shapely's default resolution of buffer() */

static void push_xy(DPointVec *out, double x, double y) {
    DPoint p = {x, y};
    dpv_push(out, p);
}

/* LineString([a, b]).buffer(1): a capsule with round caps (a circle if a == b), counter-clockwise */
static void line_buffer(Point a, Point b, double distance, DPointVec *out) {
    out->len = 0;
    double step = PI / 2 / BUFFER_QUADRANT_SEGMENTS;
    if (point_eq(a, b)) {
        for (int k = 0; k < 4 * BUFFER_QUADRANT_SEGMENTS; k++) {
            DPoint p = {a.x + distance * cos(k * step), a.y + distance * sin(k * step)};
            dpv_push(out, p);
        }
        return;
    }
    double dx = b.x - a.x;
    double dy = b.y - a.y;
    double len = hypot(dx, dy);
    /* left normal */
    double nx = -dy / len * distance;
    double ny = dx / len * distance;
    double theta = atan2(dy, dx);
    int arc = 2 * BUFFER_QUADRANT_SEGMENTS;
    /* right side a -> b */
    push_xy(out, a.x - nx, a.y - ny);
    push_xy(out, b.x - nx, b.y - ny);
    for (int k = 1; k < arc; k++) {           /* cap around b, from the right side to the left side */
        double ang = theta - PI / 2 + k * step;
        push_xy(out, b.x + distance * cos(ang), b.y + distance * sin(ang));
    }
    /* left side b -> a */
    push_xy(out, b.x + nx, b.y + ny);
    push_xy(out, a.x + nx, a.y + ny);
    for (int k = 1; k < arc; k++) {           /* cap around a */
        double ang = theta + PI / 2 + k * step;
        push_xy(out, a.x + distance * cos(ang), a.y + distance * sin(ang));
    }
}

typedef struct {
    const DPoint *polygon;
    size_t np;
    const DPoint *cut;
    size_t nc;
} SplitCtx;

static bool split_inside(const void *ctx, double x, double y) {
    const SplitCtx *c = ctx;
    return polygon_contains(c->polygon, c->np, x, y) && !polygon_contains(c->cut, c->nc, x, y);
}

static int return_original(const Point *vertices, int n, Point ***parts, int **counts) {
    *parts = xmalloc(sizeof(Point *));
    *counts = xmalloc(sizeof(int));
    (*parts)[0] = xmalloc(sizeof(Point) * (size_t) n);
    if (n)
        memcpy((*parts)[0], vertices, sizeof(Point) * (size_t) n);
    (*counts)[0] = n;
    return 1;
}

int split_polygon(const Point *vertices, int n, Point ***parts, int **counts) {
    /* centre of the longest side */
    int longest = find_polygon_longest_side(vertices, n);
    if (longest < 0 || n < 3)
        return return_original(vertices, n, parts, counts);
    Point center1 = line_center(vertices[longest], vertices[(longest + 1) % n]);

    /* centre of the side farthest from the first centre */
    double max_distance = -INFINITY;
    Point center2 = center1;
    for (int i = 0; i < n; i++) {
        Point c = line_center(vertices[i], vertices[(i + 1) % n]);
        double d = euclidean_distance(c, center1);
        if (d > max_distance) {
            max_distance = d;
            center2 = c;
        }
    }

    DPoint *poly = xmalloc(sizeof(DPoint) * (size_t) n);
    for (int i = 0; i < n; i++) {
        poly[i].x = vertices[i].x;
        poly[i].y = vertices[i].y;
    }
    DPointVec cut;
    dpv_init(&cut);
    line_buffer(center1, center2, 1.0, &cut);

    SplitCtx ctx = {poly, (size_t) n, cut.data, cut.len};
    PartList pl;
    overlay(poly, (size_t) n, cut.data, cut.len, split_inside, &ctx, &pl);
    free(poly);
    dpv_free(&cut);

    if (pl.len < 2) {
        /* the line did not divide the polygon (e.g. the polygon is too small) */
        parts_free(&pl);
        return return_original(vertices, n, parts, counts);
    }

    *parts = xmalloc(sizeof(Point *) * pl.len);
    *counts = xmalloc(sizeof(int) * pl.len);
    for (size_t i = 0; i < pl.len; i++) {
        const Part *p = &pl.items[i];
        Point *out = xmalloc(sizeof(Point) * p->n);
        /* clockwise like the GEOS result, vertices rounded */
        out[0].x = py_round(p->v[0].x);
        out[0].y = py_round(p->v[0].y);
        for (size_t k = 1; k < p->n; k++) {
            out[k].x = py_round(p->v[p->n - k].x);
            out[k].y = py_round(p->v[p->n - k].y);
        }
        (*parts)[i] = out;
        (*counts)[i] = (int) p->n;
    }
    int np = (int) pl.len;
    parts_free(&pl);
    return np;
}

void split_polygon_free(Point **parts, int *counts, int nparts) {
    for (int i = 0; i < nparts; i++)
        free(parts[i]);
    free(parts);
    free(counts);
}
