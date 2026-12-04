#include "delaunay.h"

#include <stdlib.h>
#include <string.h>


/*
 * Triangles store 3 vertices (counter-clockwise) and the neighbour across the edge opposite each vertex.
 * The convex hull is closed by "ghost" triangles that contain the infinite vertex GHOST: ghost (a, b, GHOST)
 * stands for the hull edge a -> b, with the outside of the hull on its left.
 */
#define GHOST (-1)
#define DEAD (-2)

typedef struct {
    int v[3];
    int nb[3];
} Tri;

typedef struct {
    const Point *p;      /* unique points */
    int np;
    Tri *t;
    int nt, cap;
    int *free_list;
    int nfree, free_cap;
    int last;            /* a live finite triangle, start of point location */
    int *mark;           /* per triangle: stamp of the insertion that put it into the cavity */
    int stamp;
    uint32_t walk_state; /* private generator of the stochastic walk (the result must not depend on the
                          * program's random generator, and must not change its sequence) */
} Mesh;

/* ---- exact predicates ------------------------------------------------------------------------------- */

static inline int64_t orient(Point a, Point b, Point c) {
    return (int64_t) (b.x - a.x) * (c.y - a.y) - (int64_t) (b.y - a.y) * (c.x - a.x);
}

/* > 0 if d lies inside the circle through the counter-clockwise triangle a, b, c */
static inline int incircle(Point a, Point b, Point c, Point d) {
    __int128 adx = a.x - d.x, ady = a.y - d.y;
    __int128 bdx = b.x - d.x, bdy = b.y - d.y;
    __int128 cdx = c.x - d.x, cdy = c.y - d.y;
    __int128 al = adx * adx + ady * ady, bl = bdx * bdx + bdy * bdy, cl = cdx * cdx + cdy * cdy;
    __int128 det = adx * (bdy * cl - cdy * bl) - ady * (bdx * cl - cdx * bl) + al * (bdx * cdy - cdx * bdy);
    return det > 0 ? 1 : det < 0 ? -1 : 0;
}

/* p strictly between a and b on their line */
static inline int strictly_between(Point a, Point b, Point p) {
    int64_t d1 = (int64_t) (p.x - a.x) * (b.x - a.x) + (int64_t) (p.y - a.y) * (b.y - a.y);
    int64_t d2 = (int64_t) (p.x - b.x) * (a.x - b.x) + (int64_t) (p.y - b.y) * (a.y - b.y);
    return d1 > 0 && d2 > 0;
}

static inline int ghost_index(const Tri *t) {
    return t->v[0] == GHOST ? 0 : t->v[1] == GHOST ? 1 : t->v[2] == GHOST ? 2 : -1;
}

/* Is triangle t in conflict with point q (its circumcircle contains q / q is outside its hull edge)? */
static int in_conflict(const Mesh *m, int t, Point q) {
    const Tri *tr = &m->t[t];
    int g = ghost_index(tr);
    if (g < 0)
        return incircle(m->p[tr->v[0]], m->p[tr->v[1]], m->p[tr->v[2]], q) > 0;
    Point a = m->p[tr->v[(g + 1) % 3]], b = m->p[tr->v[(g + 2) % 3]];
    int64_t o = orient(a, b, q);
    if (o > 0)
        return 1;
    return o == 0 && strictly_between(a, b, q);
}

/* ---- triangle storage ------------------------------------------------------------------------------- */

static int new_tri(Mesh *m, int a, int b, int c) {
    int t;
    if (m->nfree > 0) {
        t = m->free_list[--m->nfree];
    } else {
        if (m->nt == m->cap) {
            m->cap = m->cap ? m->cap * 2 : 64;
            m->t = xrealloc(m->t, sizeof(Tri) * (size_t) m->cap);
            m->mark = xrealloc(m->mark, sizeof(int) * (size_t) m->cap);
        }
        t = m->nt++;
    }
    m->t[t].v[0] = a;
    m->t[t].v[1] = b;
    m->t[t].v[2] = c;
    m->t[t].nb[0] = m->t[t].nb[1] = m->t[t].nb[2] = -1;
    m->mark[t] = 0;
    return t;
}

static void kill_tri(Mesh *m, int t) {
    m->t[t].v[0] = DEAD;
    if (m->nfree == m->free_cap) {
        m->free_cap = m->free_cap ? m->free_cap * 2 : 64;
        m->free_list = xrealloc(m->free_list, sizeof(int) * (size_t) m->free_cap);
    }
    m->free_list[m->nfree++] = t;
}

/* ---- insertion -------------------------------------------------------------------------------------- */

/* Walks from m->last towards q. Returns a triangle in conflict with q, or -1 if q is an existing vertex. */
static int locate(Mesh *m, int qi) {
    Point q = m->p[qi];
    int t = m->last;
    for (;;) {
        Tri *tr = &m->t[t];
        if (ghost_index(tr) >= 0)
            return t;       /* entered through its hull edge: q is outside the hull there */
        m->walk_state ^= m->walk_state << 13;
        m->walk_state ^= m->walk_state >> 17;
        m->walk_state ^= m->walk_state << 5;
        int start = (int) (m->walk_state % 3), moved = 0;
        for (int k = 0; k < 3; k++) {
            int e = (start + k) % 3;
            Point a = m->p[tr->v[(e + 1) % 3]], b = m->p[tr->v[(e + 2) % 3]];
            if (orient(a, b, q) < 0) {
                t = tr->nb[e];
                moved = 1;
                break;
            }
        }
        if (!moved) {
            for (int k = 0; k < 3; k++)
                if (point_eq(m->p[tr->v[k]], q))
                    return -1;
            return t;       /* q inside or on the boundary of t */
        }
    }
}

typedef struct {
    int u, v;            /* boundary edge u -> v, as in the cavity triangle */
    int outside;         /* triangle on the other side */
    int outside_edge;    /* index in `outside` of the edge pointing back into the cavity */
    int tri;             /* new triangle (u, v, q) */
} Boundary;

typedef struct {
    int *stack;
    int stack_cap;
    int *cavity;
    int cavity_cap;
    Boundary *boundary;
    int boundary_cap;
    int *start_of, *end_of;   /* per vertex (+1 for GHOST): new triangle whose boundary edge starts/ends there */
} Work;

static void insert_point(Mesh *m, Work *w, int qi) {
    int t0 = locate(m, qi);
    if (t0 < 0)
        return;     /* repeated point */
    Point q = m->p[qi];
    m->stamp++;
    int nstack = 0, ncav = 0, nbd = 0;
    w->stack[nstack++] = t0;
    m->mark[t0] = m->stamp;
    while (nstack > 0) {
        int c = w->stack[--nstack];
        if (ncav == w->cavity_cap) {
            w->cavity_cap *= 2;
            w->cavity = xrealloc(w->cavity, sizeof(int) * (size_t) w->cavity_cap);
        }
        w->cavity[ncav++] = c;
        for (int e = 0; e < 3; e++) {
            int nb = m->t[c].nb[e];
            if (m->mark[nb] == m->stamp)
                continue;
            if (in_conflict(m, nb, q)) {
                m->mark[nb] = m->stamp;
                if (nstack == w->stack_cap) {
                    w->stack_cap *= 2;
                    w->stack = xrealloc(w->stack, sizeof(int) * (size_t) w->stack_cap);
                }
                w->stack[nstack++] = nb;
            } else {
                if (nbd == w->boundary_cap) {
                    w->boundary_cap *= 2;
                    w->boundary = xrealloc(w->boundary, sizeof(Boundary) * (size_t) w->boundary_cap);
                }
                Boundary *b = &w->boundary[nbd++];
                b->u = m->t[c].v[(e + 1) % 3];
                b->v = m->t[c].v[(e + 2) % 3];
                b->outside = nb;
                b->outside_edge = m->t[nb].nb[0] == c ? 0 : m->t[nb].nb[1] == c ? 1 : 2;
            }
        }
    }

    for (int k = 0; k < ncav; k++)
        kill_tri(m, w->cavity[k]);

    for (int k = 0; k < nbd; k++) {
        Boundary *b = &w->boundary[k];
        int t = new_tri(m, b->u, b->v, qi);
        b->tri = t;
        m->t[t].nb[2] = b->outside;
        m->t[b->outside].nb[b->outside_edge] = t;
        w->start_of[b->u + 1] = t;
        w->end_of[b->v + 1] = t;
    }
    for (int k = 0; k < nbd; k++) {
        Boundary *b = &w->boundary[k];
        Tri *tr = &m->t[b->tri];
        tr->nb[0] = w->start_of[b->v + 1];    /* across v -> q */
        tr->nb[1] = w->end_of[b->u + 1];      /* across q -> u */
        if (b->u != GHOST && b->v != GHOST)
            m->last = b->tri;
    }
}

/* ---- building the mesh ------------------------------------------------------------------------------ */

/* Hilbert curve index of (x, y) in a 65536 x 65536 grid */
static uint64_t hilbert(uint32_t x, uint32_t y) {
    const uint32_t n = 65536;
    uint64_t d = 0;
    for (uint32_t s = n / 2; s > 0; s /= 2) {
        uint32_t rx = (x & s) > 0, ry = (y & s) > 0;
        d += (uint64_t) s * s * ((3 * rx) ^ ry);
        if (ry == 0) {
            if (rx == 1) {
                x = n - 1 - x;
                y = n - 1 - y;
            }
            uint32_t tmp = x;
            x = y;
            y = tmp;
        }
    }
    return d;
}

typedef struct {
    uint64_t key;
    int index;
} Keyed;

static int cmp_keyed(const void *pa, const void *pb) {
    const Keyed *a = pa, *b = pb;
    if (a->key != b->key)
        return a->key < b->key ? -1 : 1;
    return a->index - b->index;
}

/* Builds the triangulation of the unique points. Returns 0 if all points are collinear. */
static int build_mesh(Mesh *m, const Point *up, int nu) {
    memset(m, 0, sizeof *m);
    m->p = up;
    m->np = nu;
    m->walk_state = 2463534242u;
    if (nu < 3)
        return 0;

    /* insertion order along a Hilbert curve keeps the walks short */
    int minx = up[0].x, maxx = up[0].x, miny = up[0].y, maxy = up[0].y;
    for (int i = 1; i < nu; i++) {
        if (up[i].x < minx) minx = up[i].x;
        if (up[i].x > maxx) maxx = up[i].x;
        if (up[i].y < miny) miny = up[i].y;
        if (up[i].y > maxy) maxy = up[i].y;
    }
    double span = (double) (maxx - minx > maxy - miny ? maxx - minx : maxy - miny);
    if (span == 0)
        span = 1;
    Keyed *order = xmalloc(sizeof(Keyed) * (size_t) nu);
    for (int i = 0; i < nu; i++) {
        uint32_t hx = (uint32_t) ((up[i].x - minx) / span * 65535.0);
        uint32_t hy = (uint32_t) ((up[i].y - miny) / span * 65535.0);
        order[i].key = hilbert(hx, hy);
        order[i].index = i;
    }
    qsort(order, (size_t) nu, sizeof(Keyed), cmp_keyed);

    /* first triangle: two first points and the first point not collinear with them */
    int a = order[0].index, b = order[1].index, c = -1, ck = -1;
    for (int k = 2; k < nu; k++) {
        if (orient(up[a], up[b], up[order[k].index]) != 0) {
            c = order[k].index;
            ck = k;
            break;
        }
    }
    if (c < 0) {
        free(order);
        return 0;
    }
    if (orient(up[a], up[b], up[c]) < 0) {
        int tmp = b;
        b = c;
        c = tmp;
    }
    int t = new_tri(m, a, b, c);
    int gab = new_tri(m, b, a, GHOST), gbc = new_tri(m, c, b, GHOST), gca = new_tri(m, a, c, GHOST);
    /* neighbours: t's edge opposite c is a->b, etc. */
    m->t[t].nb[2] = gab;
    m->t[t].nb[0] = gbc;
    m->t[t].nb[1] = gca;
    m->t[gab].nb[2] = t;
    m->t[gbc].nb[2] = t;
    m->t[gca].nb[2] = t;
    /* ghost (x, y, G): edge opposite x is y -> G, edge opposite y is G -> x */
    m->t[gab].nb[0] = gca;  /* a -> G  |  ghost (a, c, G) has G -> a opposite c */
    m->t[gca].nb[1] = gab;
    m->t[gab].nb[1] = gbc;  /* G -> b  |  ghost (c, b, G) has b -> G opposite c */
    m->t[gbc].nb[0] = gab;
    m->t[gbc].nb[1] = gca;  /* G -> c  |  ghost (a, c, G) has c -> G opposite a */
    m->t[gca].nb[0] = gbc;
    m->last = t;

    Work w;
    w.stack_cap = w.cavity_cap = w.boundary_cap = 64;
    w.stack = xmalloc(sizeof(int) * 64);
    w.cavity = xmalloc(sizeof(int) * 64);
    w.boundary = xmalloc(sizeof(Boundary) * 64);
    w.start_of = xmalloc(sizeof(int) * (size_t) (nu + 1));
    w.end_of = xmalloc(sizeof(int) * (size_t) (nu + 1));

    for (int k = 2; k < nu; k++)
        if (k != ck)
            insert_point(m, &w, order[k].index);

    free(w.stack);
    free(w.cavity);
    free(w.boundary);
    free(w.start_of);
    free(w.end_of);
    free(order);
    return 1;
}

static void free_mesh(Mesh *m) {
    free(m->t);
    free(m->free_list);
    free(m->mark);
}

/* Unique points. map[i] = index of input point i among the unique points; first[u] = first input index of u. */
static int unique_points(const Point *points, int n, Point **unique, int **map, int **first) {
    Keyed *k = xmalloc(sizeof(Keyed) * (size_t) (n ? n : 1));
    for (int i = 0; i < n; i++) {
        k[i].key = (uint64_t) ((int64_t) points[i].x + 0x80000000LL) << 32 | (uint64_t) ((int64_t) points[i].y + 0x80000000LL);
        k[i].index = i;
    }
    qsort(k, (size_t) n, sizeof(Keyed), cmp_keyed);      /* equal points: smallest input index first */
    int *mp = xmalloc(sizeof(int) * (size_t) (n ? n : 1));
    int *fi = xmalloc(sizeof(int) * (size_t) (n ? n : 1));
    int nu = 0;
    for (int i = 0; i < n; i++) {
        if (i == 0 || k[i].key != k[i - 1].key)
            fi[nu++] = k[i].index;
        mp[k[i].index] = nu - 1;
    }
    free(k);
    /* unique points in the order of their first occurrence */
    int *order = xmalloc(sizeof(int) * (size_t) (nu ? nu : 1));
    Keyed *byfirst = xmalloc(sizeof(Keyed) * (size_t) (nu ? nu : 1));
    for (int u = 0; u < nu; u++) {
        byfirst[u].key = (uint64_t) fi[u];
        byfirst[u].index = u;
    }
    qsort(byfirst, (size_t) nu, sizeof(Keyed), cmp_keyed);
    for (int r = 0; r < nu; r++)
        order[byfirst[r].index] = r;
    Point *up = xmalloc(sizeof(Point) * (size_t) (nu ? nu : 1));
    for (int u = 0; u < nu; u++) {
        up[order[u]] = points[fi[u]];
    }
    for (int i = 0; i < n; i++)
        mp[i] = order[mp[i]];
    for (int r = 0; r < nu; r++)
        fi[r] = (int) byfirst[r].key;
    free(byfirst);
    free(order);
    *unique = up;
    *map = mp;
    *first = fi;
    return nu;
}

int delaunay_triangulate(const Point *points, int n, int **triangles) {
    Point *up;
    int *map, *first;
    int nu = unique_points(points, n, &up, &map, &first);
    Mesh m;
    int ntri = 0;
    *triangles = NULL;
    if (build_mesh(&m, up, nu)) {
        *triangles = xmalloc(sizeof(int) * 3 * (size_t) (m.nt ? m.nt : 1));
        for (int t = 0; t < m.nt; t++) {
            const Tri *tr = &m.t[t];
            if (tr->v[0] == DEAD || ghost_index(tr) >= 0)
                continue;
            for (int k = 0; k < 3; k++)
                (*triangles)[3 * ntri + k] = first[tr->v[k]];
            ntri++;
        }
    }
    free_mesh(&m);
    free(up);
    free(map);
    free(first);
    return ntri;
}

/* circumcentre of a triangle with integer vertices */
static DPoint circumcenter(Point a, Point b, Point c) {
    double bx = (double) b.x - a.x, by = (double) b.y - a.y;
    double cx = (double) c.x - a.x, cy = (double) c.y - a.y;
    double bl = bx * bx + by * by, cl = cx * cx + cy * cy;
    double d = 2 * (bx * cy - by * cx);
    DPoint p = {a.x + (cy * bl - by * cl) / d, a.y + (bx * cl - cx * bl) / d};
    return p;
}

void voronoi_build(const Point *points, int n, Voronoi *vd) {
    memset(vd, 0, sizeof *vd);
    vd->n = n;
    vd->status = xmalloc((size_t) (n ? n : 1));
    vd->start = xcalloc((size_t) (n ? n : 1), sizeof(int));
    vd->count = xcalloc((size_t) (n ? n : 1), sizeof(int));
    for (int i = 0; i < n; i++)
        vd->status[i] = VORONOI_EMPTY;

    Point *up;
    int *map, *first;
    int nu = unique_points(points, n, &up, &map, &first);
    Mesh m;
    if (!build_mesh(&m, up, nu)) {
        free_mesh(&m);
        free(up);
        free(map);
        free(first);
        vd->vertices = xmalloc(sizeof(DPoint));
        return;
    }

    /* one triangle around every vertex, circumcentres of the finite triangles */
    int *around = xmalloc(sizeof(int) * (size_t) nu);
    for (int u = 0; u < nu; u++)
        around[u] = -1;
    DPoint *centre = xmalloc(sizeof(DPoint) * (size_t) m.nt);
    for (int t = 0; t < m.nt; t++) {
        const Tri *tr = &m.t[t];
        if (tr->v[0] == DEAD)
            continue;
        for (int k = 0; k < 3; k++)
            if (tr->v[k] != GHOST)
                around[tr->v[k]] = t;
        if (ghost_index(tr) < 0)
            centre[t] = circumcenter(up[tr->v[0]], up[tr->v[1]], up[tr->v[2]]);
    }

    size_t cap = 6 * (size_t) nu + 16, len = 0;
    vd->vertices = xmalloc(sizeof(DPoint) * cap);
    int8_t *ustatus = xmalloc((size_t) nu);
    int *ustart = xmalloc(sizeof(int) * (size_t) nu), *ucount = xmalloc(sizeof(int) * (size_t) nu);
    for (int u = 0; u < nu; u++) {
        ustart[u] = (int) len;
        ucount[u] = 0;
        int t0 = around[u];
        int t = t0, infinite = 0;
        size_t begin = len;
        do {
            const Tri *tr = &m.t[t];
            if (ghost_index(tr) >= 0) {
                infinite = 1;
                break;
            }
            if (len == cap) {
                cap *= 2;
                vd->vertices = xrealloc(vd->vertices, sizeof(DPoint) * cap);
            }
            vd->vertices[len++] = centre[t];
            int k = tr->v[0] == u ? 0 : tr->v[1] == u ? 1 : 2;
            t = tr->nb[(k + 1) % 3];     /* next triangle counter-clockwise around u */
        } while (t != t0);
        if (infinite) {
            len = begin;
            ustatus[u] = VORONOI_INFINITE;
        } else {
            ustatus[u] = VORONOI_FINITE;
            ucount[u] = (int) (len - begin);
        }
    }

    for (int i = 0; i < n; i++) {
        int u = map[i];
        if (first[u] != i)
            continue;        /* repeated point: no region of its own */
        vd->status[i] = ustatus[u];
        vd->start[i] = ustart[u];
        vd->count[i] = ucount[u];
    }

    free(ustatus);
    free(ustart);
    free(ucount);
    free(centre);
    free(around);
    free_mesh(&m);
    free(up);
    free(map);
    free(first);
}

void voronoi_free(Voronoi *vd) {
    free(vd->status);
    free(vd->start);
    free(vd->count);
    free(vd->vertices);
    memset(vd, 0, sizeof *vd);
}
