#include "polygon_ops.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "geometry_utils.h"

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
    pl->len = pl->cap = 0;
}

static inline double orient(DPoint a, DPoint b, DPoint c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

/* parameter of p projected on segment a-b (0 at a, 1 at b) */
static double seg_param(DPoint a, DPoint b, DPoint p) {
    double dx = b.x - a.x, dy = b.y - a.y;
    return ((p.x - a.x) * dx + (p.y - a.y) * dy) / (dx * dx + dy * dy);
}

typedef struct {
    Split *items;
    size_t len, cap;
} SplitVec;

static void add_split(SplitVec *sv, const Seg *segs, int s, DPoint p, double t) {
    (void) segs;
    if (sv->len == sv->cap) {
        sv->cap = sv->cap ? sv->cap * 2 : 64;
        sv->items = xrealloc(sv->items, sv->cap * sizeof(Split));
    }
    sv->items[sv->len].seg = s;
    sv->items[sv->len].t = t;
    sv->items[sv->len].p = p;
    sv->len++;
}

/* splits segments i and j at their common points */
static void intersect_segments(const Seg *segs, int i, int j, SplitVec *sv) {
    DPoint a = segs[i].a, b = segs[i].b, c = segs[j].a, d = segs[j].b;
    if (fmax(a.x, b.x) < fmin(c.x, d.x) || fmax(c.x, d.x) < fmin(a.x, b.x) ||
        fmax(a.y, b.y) < fmin(c.y, d.y) || fmax(c.y, d.y) < fmin(a.y, b.y))
        return;

    double o1 = orient(c, d, a), o2 = orient(c, d, b), o3 = orient(a, b, c), o4 = orient(a, b, d);

    if ((o1 == 0 && o2 == 0) || (o3 == 0 && o4 == 0)) {
        /* collinear: the end points of each segment lying inside the other one split it */
        double tc = seg_param(a, b, c), td = seg_param(a, b, d);
        if (tc > 0 && tc < 1) add_split(sv, segs, i, c, tc);
        if (td > 0 && td < 1) add_split(sv, segs, i, d, td);
        double ta = seg_param(c, d, a), tb = seg_param(c, d, b);
        if (ta > 0 && ta < 1) add_split(sv, segs, j, a, ta);
        if (tb > 0 && tb < 1) add_split(sv, segs, j, b, tb);
        return;
    }

    /* an end point touching the inside of the other segment */
    if (o1 == 0) {
        double t = seg_param(c, d, a);
        if (t > 0 && t < 1) add_split(sv, segs, j, a, t);
    }
    if (o2 == 0) {
        double t = seg_param(c, d, b);
        if (t > 0 && t < 1) add_split(sv, segs, j, b, t);
    }
    if (o3 == 0) {
        double t = seg_param(a, b, c);
        if (t > 0 && t < 1) add_split(sv, segs, i, c, t);
    }
    if (o4 == 0) {
        double t = seg_param(a, b, d);
        if (t > 0 && t < 1) add_split(sv, segs, i, d, t);
    }

    /* proper crossing */
    if (((o1 > 0 && o2 < 0) || (o1 < 0 && o2 > 0)) && ((o3 > 0 && o4 < 0) || (o3 < 0 && o4 > 0))) {
        double t = o1 / (o1 - o2);
        DPoint p = {a.x + t * (b.x - a.x), a.y + t * (b.y - a.y)};
        /* exact coordinates on axis-parallel segments */
        if (c.x == d.x) p.x = c.x;
        if (c.y == d.y) p.y = c.y;
        if (a.x == b.x) p.x = a.x;
        if (a.y == b.y) p.y = a.y;
        double s = o3 / (o3 - o4);
        add_split(sv, segs, i, p, t);
        add_split(sv, segs, j, p, s);
    }
}

typedef struct {
    DPoint *items;
    size_t len, cap;
    double eps;
} VertexPool;

static int pool_add(VertexPool *vp, DPoint p) {
    for (size_t k = 0; k < vp->len; k++)
        if (fabs(vp->items[k].x - p.x) <= vp->eps && fabs(vp->items[k].y - p.y) <= vp->eps)
            return (int) k;
    if (vp->len == vp->cap) {
        vp->cap = vp->cap ? vp->cap * 2 : 64;
        vp->items = xrealloc(vp->items, vp->cap * sizeof(DPoint));
    }
    vp->items[vp->len] = p;
    return (int) vp->len++;
}

static int cmp_split(const void *pa, const void *pb) {
    const Split *a = pa, *b = pb;
    if (a->seg != b->seg)
        return a->seg < b->seg ? -1 : 1;
    if (a->t != b->t)
        return a->t < b->t ? -1 : 1;
    return 0;
}

static int cmp_edge(const void *pa, const void *pb) {
    const Edge *a = pa, *b = pb;
    if (a->u != b->u)
        return a->u < b->u ? -1 : 1;
    if (a->v != b->v)
        return a->v < b->v ? -1 : 1;
    return 0;
}

/* distance along the ray m + t * dir to the nearest edge other than `self` (INFINITY if none) */
static double ray_hit(const DPoint *V, const Edge *edges, size_t ne, size_t self, DPoint m, DPoint dir) {
    double best = INFINITY;
    for (size_t k = 0; k < ne; k++) {
        if (k == self)
            continue;
        DPoint p = V[edges[k].u], q = V[edges[k].v];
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

/* Overlay of ring P (subject) and ring B; parts of the area where inside() is true. */
static void overlay(const DPoint *P, size_t np, const DPoint *B, size_t nb, InsideFn inside, const void *ctx,
                    PartList *result) {
    memset(result, 0, sizeof *result);

    /* segments */
    Seg *segs = xmalloc(sizeof(Seg) * (np + nb + 1));
    int ns = 0;
    double scale = 1;
    for (int pass = 0; pass < 2; pass++) {
        const DPoint *R = pass == 0 ? P : B;
        size_t n = pass == 0 ? np : nb;
        for (size_t i = 0; i < n; i++) {
            DPoint a = R[i], b = R[(i + 1) % n];
            scale = fmax(scale, fmax(fabs(a.x), fabs(a.y)));
            if (a.x == b.x && a.y == b.y)
                continue;
            segs[ns].a = a;
            segs[ns].b = b;
            segs[ns].source = pass;
            ns++;
        }
    }

    /* split points: the end points plus all intersections */
    SplitVec sv = {0};
    for (int i = 0; i < ns; i++) {
        add_split(&sv, segs, i, segs[i].a, 0.0);
        add_split(&sv, segs, i, segs[i].b, 1.0);
    }
    for (int i = 0; i < ns; i++)
        for (int j = i + 1; j < ns; j++)
            if (segs[i].source == 0 || segs[j].source == 0)    /* ring B is simple */
                intersect_segments(segs, i, j, &sv);
    qsort(sv.items, sv.len, sizeof(Split), cmp_split);

    /* vertices (nearly equal intersection points merged) and atomic edges */
    VertexPool vp = {0};
    vp.eps = 1e-9 * scale;
    Edge *edges = xmalloc(sizeof(Edge) * (sv.len + 1));
    size_t ne = 0;
    int prev_v = -1, prev_seg = -1;
    for (size_t k = 0; k < sv.len; k++) {
        int v = pool_add(&vp, sv.items[k].p);
        if (sv.items[k].seg == prev_seg && v != prev_v) {
            edges[ne].u = prev_v < v ? prev_v : v;
            edges[ne].v = prev_v < v ? v : prev_v;
            ne++;
        }
        prev_seg = sv.items[k].seg;
        prev_v = v;
    }
    free(sv.items);
    free(segs);
    qsort(edges, ne, sizeof(Edge), cmp_edge);
    size_t nu = 0;
    for (size_t k = 0; k < ne; k++)
        if (nu == 0 || cmp_edge(&edges[nu - 1], &edges[k]) != 0)
            edges[nu++] = edges[k];
    ne = nu;
    const DPoint *V = vp.items;

    /* keep the edges separating inside from outside, directed with the inside on the left */
    int *from = xmalloc(sizeof(int) * (ne + 1));
    int *to = xmalloc(sizeof(int) * (ne + 1));
    size_t nh = 0;
    for (size_t k = 0; k < ne; k++) {
        DPoint a = V[edges[k].u], b = V[edges[k].v];
        DPoint m = {(a.x + b.x) / 2, (a.y + b.y) / 2};
        double len = hypot(b.x - a.x, b.y - a.y);
        DPoint left = {-(b.y - a.y) / len, (b.x - a.x) / len};
        DPoint right = {-left.x, -left.y};
        double tl = ray_hit(V, edges, ne, k, m, left), tr = ray_hit(V, edges, ne, k, m, right);
        if (!isfinite(tl)) tl = len;
        if (!isfinite(tr)) tr = len;
        bool in_left = inside(ctx, m.x + left.x * tl / 2, m.y + left.y * tl / 2);
        bool in_right = inside(ctx, m.x + right.x * tr / 2, m.y + right.y * tr / 2);
        if (in_left == in_right)
            continue;
        from[nh] = in_left ? edges[k].u : edges[k].v;
        to[nh] = in_left ? edges[k].v : edges[k].u;
        nh++;
    }
    free(edges);

    /* rings: at each vertex continue with the first outgoing edge clockwise from the way back */
    bool *used = xcalloc(nh + 1, sizeof(bool));
    DPointVec ring;
    dpv_init(&ring);
    typedef struct { DPoint *v; size_t n; double signed_area; } RawRing;
    RawRing *rings = NULL;
    size_t nrings = 0, rings_cap = 0;
    for (size_t start = 0; start < nh; start++) {
        if (used[start])
            continue;
        ring.len = 0;
        size_t h = start;
        bool closed = false;
        for (size_t steps = 0; steps <= nh; steps++) {
            used[h] = true;
            dpv_push(&ring, V[from[h]]);
            DPoint b = V[to[h]], a = V[from[h]];
            double back = atan2(a.y - b.y, a.x - b.x);
            size_t best = (size_t) -1;
            double best_turn = INFINITY;
            for (size_t k = 0; k < nh; k++) {
                if (from[k] != to[h])
                    continue;
                DPoint c = V[to[k]];
                double turn = back - atan2(c.y - b.y, c.x - b.x);
                while (turn <= 0) turn += 2 * M_PI;
                while (turn > 2 * M_PI) turn -= 2 * M_PI;
                if (turn < best_turn) {
                    best_turn = turn;
                    best = k;
                }
            }
            if (best == (size_t) -1)
                break;
            if (best == start) {
                closed = true;
                break;
            }
            if (used[best])
                break;
            h = best;
        }
        if (!closed || ring.len < 3)
            continue;
        double s = 0;
        for (size_t i = 0; i < ring.len; i++) {
            DPoint p = ring.data[i], q = ring.data[(i + 1) % ring.len];
            s += p.x * q.y - q.x * p.y;
        }
        if (s == 0)
            continue;
        if (nrings == rings_cap) {
            rings_cap = rings_cap ? rings_cap * 2 : 8;
            rings = xrealloc(rings, rings_cap * sizeof(RawRing));
        }
        rings[nrings].v = xmalloc(ring.len * sizeof(DPoint));
        memcpy(rings[nrings].v, ring.data, ring.len * sizeof(DPoint));
        rings[nrings].n = ring.len;
        rings[nrings].signed_area = s / 2;
        nrings++;
    }
    dpv_free(&ring);
    free(used);
    free(from);
    free(to);
    free(vp.items);

    /* shells (counter-clockwise) get the holes (clockwise) they contain */
    int *owner = xmalloc(sizeof(int) * (nrings + 1));
    for (size_t i = 0; i < nrings; i++) {
        owner[i] = -1;
        if (rings[i].signed_area > 0)
            continue;
        double best_area = INFINITY;
        for (size_t j = 0; j < nrings; j++) {
            if (rings[j].signed_area <= 0 || rings[j].signed_area >= best_area)
                continue;
            bool in = false;
            for (size_t k = 0; k < rings[i].n && !in; k++)
                in = polygon_contains(rings[j].v, rings[j].n, rings[i].v[k].x, rings[i].v[k].y);
            if (in) {
                best_area = rings[j].signed_area;
                owner[i] = (int) j;
            }
        }
    }
    for (size_t i = 0; i < nrings; i++) {
        if (rings[i].signed_area <= 0)
            continue;
        double area = rings[i].signed_area;
        for (size_t j = 0; j < nrings; j++)
            if (owner[j] == (int) i)
                area += rings[j].signed_area;
        if (result->len == result->cap) {
            result->cap = result->cap ? result->cap * 2 : 4;
            result->items = xrealloc(result->items, result->cap * sizeof(Part));
        }
        result->items[result->len].v = rings[i].v;
        result->items[result->len].n = rings[i].n;
        result->items[result->len].area = area;
        result->len++;
        rings[i].v = NULL;
    }
    for (size_t i = 0; i < nrings; i++)
        free(rings[i].v);
    free(rings);
    free(owner);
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
            DPoint a = v[i], b = v[(i + 1) % n], c = v[j], d = v[(j + 1) % n];
            double o1 = orient(c, d, a), o2 = orient(c, d, b), o3 = orient(a, b, c), o4 = orient(a, b, d);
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

/* LineString([a, b]).buffer(1): a capsule with round caps (a circle if a == b), counter-clockwise */
static void line_buffer(Point a, Point b, double distance, DPointVec *out) {
    out->len = 0;
    double step = M_PI / 2 / BUFFER_QUADRANT_SEGMENTS;
    if (point_eq(a, b)) {
        for (int k = 0; k < 4 * BUFFER_QUADRANT_SEGMENTS; k++) {
            DPoint p = {a.x + distance * cos(k * step), a.y + distance * sin(k * step)};
            dpv_push(out, p);
        }
        return;
    }
    double dx = b.x - a.x, dy = b.y - a.y, len = hypot(dx, dy);
    double nx = -dy / len * distance, ny = dx / len * distance;    /* left normal */
    double theta = atan2(dy, dx);
    int arc = 2 * BUFFER_QUADRANT_SEGMENTS;
    DPoint p;
    /* right side a -> b */
    p.x = a.x - nx; p.y = a.y - ny; dpv_push(out, p);
    p.x = b.x - nx; p.y = b.y - ny; dpv_push(out, p);
    for (int k = 1; k < arc; k++) {           /* cap around b, from the right side to the left side */
        double ang = theta - M_PI / 2 + k * step;
        p.x = b.x + distance * cos(ang); p.y = b.y + distance * sin(ang); dpv_push(out, p);
    }
    /* left side b -> a */
    p.x = b.x + nx; p.y = b.y + ny; dpv_push(out, p);
    p.x = a.x + nx; p.y = a.y + ny; dpv_push(out, p);
    for (int k = 1; k < arc; k++) {           /* cap around a */
        double ang = theta + M_PI / 2 + k * step;
        p.x = a.x + distance * cos(ang); p.y = a.y + distance * sin(ang); dpv_push(out, p);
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
    (*parts)[0] = xmalloc(sizeof(Point) * (size_t) (n ? n : 1));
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
