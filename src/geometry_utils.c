#include "geometry_utils.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "rng.h"

void find_rectangle_bounds(const Point *vertices, int n, int *min_x, int *max_x, int *min_y, int *max_y) {
    int ax = INT_MAX;
    int bx = INT_MIN;
    int ay = INT_MAX;
    int by = INT_MIN;
    for (int i = 0; i < n; i++) {
        if (vertices[i].x < ax)
            ax = vertices[i].x;
        if (vertices[i].x > bx)
            bx = vertices[i].x;
        if (vertices[i].y < ay)
            ay = vertices[i].y;
        if (vertices[i].y > by)
            by = vertices[i].y;
    }
    if (n == 0) {
        ax = 0;
        bx = 0;
        ay = 0;
        by = 0;
    }
    *min_x = ax;
    *max_x = bx;
    *min_y = ay;
    *max_y = by;
}

void find_rectangle_size(const Point *vertices, int n, int *min_x, int *min_y, int *nx, int *ny) {
    int max_x;
    int max_y;
    find_rectangle_bounds(vertices, n, min_x, &max_x, min_y, &max_y);
    *nx = max_x - *min_x;      /* never negative: the bounds have max >= min */
    *ny = max_y - *min_y;
}

/* ---- convex hull of integer points --------------------------------------------------------------- */

static inline int64_t cross(Point o, Point a, Point b) {
    return (int64_t) (a.x - o.x) * (b.y - o.y) - (int64_t) (a.y - o.y) * (b.x - o.x);
}

static int cmp_points(const void *pa, const void *pb) {
    const Point *a = pa;
    const Point *b = pb;
    if (a->x != b->x)
        return a->x < b->x ? -1 : 1;
    if (a->y != b->y)
        return a->y < b->y ? -1 : 1;
    return 0;
}

/* Andrew's monotone chain; counter-clockwise hull without collinear points. Returns the hull size. */
static int convex_hull(const Point *pts, int n, Point *hull) {
    Point *s = xmalloc(sizeof(Point) * (size_t) n);
    if (n > 0)
        memcpy(s, pts, sizeof(Point) * (size_t) n);
    qsort(s, (size_t) n, sizeof(Point), cmp_points);
    int m = 0;
    for (int i = 0; i < n; i++) {             /* remove duplicates */
        if (m == 0 || !point_eq(s[m - 1], s[i])) {
            s[m] = s[i];
            m++;
        }
    }
    if (m <= 2) {
        if (m > 0)
            memcpy(hull, s, sizeof(Point) * (size_t) m);
        free(s);
        return m;
    }
    int k = 0;
    for (int i = 0; i < m; i++) {
        while (k >= 2 && cross(hull[k - 2], hull[k - 1], s[i]) <= 0)
            k--;
        hull[k] = s[i];
        k++;
    }
    for (int i = m - 2, t = k + 1; i >= 0; i--) {
        while (k >= t && cross(hull[k - 2], hull[k - 1], s[i]) <= 0)
            k--;
        hull[k] = s[i];
        k++;
    }
    free(s);
    k--;    /* last point equals the first; collinear points give the segment between the extreme points */
    return k;
}

/* convex_hull.contains(point): interior of a polygon, of a segment (without end points) or nothing for a point */
static bool hull_contains(const Point *hull, int k, Point p) {
    if (k >= 3) {
        for (int i = 0; i < k; i++)
            if (cross(hull[i], hull[(i + 1) % k], p) <= 0)
                return false;
        return true;
    }
    if (k == 2) {
        Point a = hull[0];
        Point b = hull[1];
        if (cross(a, b, p) != 0)
            return false;
        int64_t dot1 = (int64_t) (p.x - a.x) * (b.x - a.x) + (int64_t) (p.y - a.y) * (b.y - a.y);
        int64_t dot2 = (int64_t) (p.x - b.x) * (a.x - b.x) + (int64_t) (p.y - b.y) * (a.y - b.y);
        return dot1 > 0 && dot2 > 0;
    }
    return false;
}

void find_points_in_polygon(const Point *vertices, int n, int limit, const Image *image, PointVec *out) {
    out->len = 0;
    bool any_inside = false;
    for (int i = 0; i < n; i++) {
        if (is_point_in_image(image, vertices[i])) {
            any_inside = true;
            break;
        }
    }
    if (!any_inside)
        return;

    int min_x;
    int min_y;
    int nx;
    int ny;
    find_rectangle_size(vertices, n, &min_x, &min_y, &nx, &ny);
    int *xi = xmalloc(sizeof(int) * (size_t) nx);
    int *yi = xmalloc(sizeof(int) * (size_t) ny);
    for (int i = 0; i < nx; i++)
        xi[i] = i;
    for (int i = 0; i < ny; i++)
        yi[i] = i;
    rng_shuffle_ints(xi, nx);
    rng_shuffle_ints(yi, ny);

    Point *hull = xmalloc(sizeof(Point) * (size_t) (2 * n + 2));
    int k = convex_hull(vertices, n, hull);

    pv_append(out, vertices, (size_t) n);
    for (int i = 0; i < nx; i++) {
        for (int j = 0; j < ny; j++) {
            Point p = {min_x + xi[i], min_y + yi[j]};
            if (!is_point_in_image(image, p))
                continue;
            bool is_vertex = false;
            for (int v = 0; v < n; v++) {
                if (point_eq(vertices[v], p)) {
                    is_vertex = true;
                    break;
                }
            }
            if (is_vertex)
                continue;      /* already added before the loop */
            if (hull_contains(hull, k, p))
                pv_push(out, p);
            if (limit != -1 && (long long) out->len >= limit)
                goto done;
        }
    }
done:
    free(hull);
    free(xi);
    free(yi);
}

/* ---- polygons given by floating-point vertices --------------------------------------------------------- */

double polygon_area(const DPoint *v, size_t n) {
    double s = 0;
    for (size_t i = 0; i < n; i++) {
        DPoint a = v[i];
        DPoint b = v[(i + 1) % n];
        s += a.x * b.y - b.x * a.y;
    }
    return fabs(s) / 2;
}

double polygon_area_int(const Point *v, size_t n) {
    int64_t s = 0;
    for (size_t i = 0; i < n; i++) {
        Point a = v[i];
        Point b = v[(i + 1) % n];
        s += (int64_t) a.x * b.y - (int64_t) b.x * a.y;
    }
    return (double) (s < 0 ? -s : s) / 2;
}

bool polygon_contains(const DPoint *v, size_t n, double px, double py) {
    if (n < 3)
        return false;
    bool inside = false;
    for (size_t i = 0; i < n; i++) {
        DPoint a = v[i];
        DPoint b = v[(i + 1) % n];
        double o = (b.x - a.x) * (py - a.y) - (b.y - a.y) * (px - a.x);
        if (o == 0 && px >= fmin(a.x, b.x) && px <= fmax(a.x, b.x) && py >= fmin(a.y, b.y) && py <= fmax(a.y, b.y))
            return false;       /* on the boundary */
        if (a.y <= py && py < b.y) {
            if (o > 0)
                inside = !inside;
        } else if (b.y <= py && py < a.y) {
            if (o < 0)
                inside = !inside;
        }
    }
    return inside;
}

#define RANDOM_POINT_ATTEMPTS 1000

bool random_point_in_polygon(const DPoint *v, size_t n, const Point *excluded, Point *out) {
    if (n == 0)
        return false;       /* empty polygon */
    double ax = v[0].x;
    double bx = v[0].x;
    double ay = v[0].y;
    double by = v[0].y;
    for (size_t i = 1; i < n; i++) {
        ax = fmin(ax, v[i].x);
        bx = fmax(bx, v[i].x);
        ay = fmin(ay, v[i].y);
        by = fmax(by, v[i].y);
    }
    int min_x = py_round(ax);
    int max_x = py_round(bx);
    int min_y = py_round(ay);
    int max_y = py_round(by);

    for (int attempt = 0; attempt < RANDOM_POINT_ATTEMPTS; attempt++) {
        int x = rng_randint(min_x, max_x);
        int y = rng_randint(min_y, max_y);
        if (polygon_contains(v, n, x, y)) {
            Point p = {x, y};
            if (!excluded || !point_eq(p, *excluded)) {
                *out = p;
                return true;
            }
        }
    }

    /* random search failed (e.g. a very thin polygon) -> all integer points of the polygon */
    PointVec candidates;
    pv_init(&candidates);
    for (int x = min_x; x <= max_x; x++) {
        for (int y = min_y; y <= max_y; y++) {
            Point p = {x, y};
            if (excluded && point_eq(p, *excluded))
                continue;
            if (polygon_contains(v, n, x, y))
                pv_push(&candidates, p);
        }
    }
    bool found = candidates.len > 0;
    if (found)
        *out = candidates.data[rng_below(candidates.len)];
    pv_free(&candidates);
    return found;
}

Point find_polygon_centroid(const Point *v, int n) {
    Point c = {-1, -1};
    if (n == 0)
        return c;
    int64_t sx = 0;
    int64_t sy = 0;
    for (int i = 0; i < n; i++) {
        sx += v[i].x;
        sy += v[i].y;
    }
    c.x = (int) ((double) sx / n);
    c.y = (int) ((double) sy / n);
    return c;
}

int find_polygon_longest_side(const Point *v, int n) {
    double max_distance = -INFINITY;
    int best = -1;
    for (int i = 0; i < n; i++) {
        double d = euclidean_distance(v[i], v[(i + 1) % n]);
        if (d > max_distance) {
            max_distance = d;
            best = i;
        }
    }
    return best;
}

double euclidean_distance(Point a, Point b) {
    int64_t dx = (int64_t) a.x - b.x;
    int64_t dy = (int64_t) a.y - b.y;
    return sqrt((double) (dx * dx + dy * dy));
}

Point line_center(Point a, Point b) {
    Point c = {(int) ((a.x + (double) b.x) / 2), (int) ((a.y + (double) b.y) / 2)};
    return c;
}

/* ---- removing close points -------------------------------------------------------------------------------- */

void remove_similar_points(const Point *pts, size_t n, int min_distance, PointVec *out) {
    out->len = 0;
    if (n == 0)
        return;
    int64_t r2 = (int64_t) min_distance * min_distance;
    if (min_distance < 0) {
        pv_append(out, pts, n);     /* no point is closer than a negative distance */
        return;
    }

    int ax = pts[0].x;
    int bx = pts[0].x;
    int ay = pts[0].y;
    int by = pts[0].y;
    for (size_t i = 1; i < n; i++) {
        if (pts[i].x < ax)
            ax = pts[i].x;
        if (pts[i].x > bx)
            bx = pts[i].x;
        if (pts[i].y < ay)
            ay = pts[i].y;
        if (pts[i].y > by)
            by = pts[i].y;
    }
    /* uniform grid: cells at least min_distance wide, about one point per cell */
    double area = ((double) bx - ax + 1) * ((double) by - ay + 1);
    int64_t cell = (int64_t) ceil(sqrt(area / (double) n));
    if (cell < min_distance)
        cell = min_distance;
    if (cell < 1)
        cell = 1;
    int64_t gx = ((int64_t) bx - ax) / cell + 1;
    int64_t gy = ((int64_t) by - ay) / cell + 1;
    int *head = xmalloc(sizeof(int) * (size_t) (gx * gy));
    for (int64_t i = 0; i < gx * gy; i++)
        head[i] = -1;
    int *next = xmalloc(sizeof(int) * n);
    for (size_t i = 0; i < n; i++) {
        int64_t c = ((int64_t) pts[i].y - ay) / cell * gx + ((int64_t) pts[i].x - ax) / cell;
        next[i] = head[c];
        head[c] = (int) i;
    }

    uint8_t *visited = xcalloc(n, 1);
    for (size_t i = 0; i < n; i++) {
        if (visited[i])
            continue;
        pv_push(out, pts[i]);
        int64_t cx = ((int64_t) pts[i].x - ax) / cell;
        int64_t cy = ((int64_t) pts[i].y - ay) / cell;
        for (int64_t yy = cy - 1; yy <= cy + 1; yy++) {
            if (yy < 0 || yy >= gy)
                continue;
            for (int64_t xx = cx - 1; xx <= cx + 1; xx++) {
                if (xx < 0 || xx >= gx)
                    continue;
                for (int j = head[yy * gx + xx]; j >= 0; j = next[j]) {
                    int64_t dx = (int64_t) pts[j].x - pts[i].x;
                    int64_t dy = (int64_t) pts[j].y - pts[i].y;
                    if (dx * dx + dy * dy <= r2)
                        visited[j] = 1;
                }
            }
        }
    }
    free(visited);
    free(head);
    free(next);
}
