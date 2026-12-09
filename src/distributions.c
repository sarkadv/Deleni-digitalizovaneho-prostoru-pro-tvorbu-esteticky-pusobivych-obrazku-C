#include "distributions.h"

#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "color_utils.h"
#include "convolution.h"
#include "delaunay.h"
#include "geometry_utils.h"
#include "polygon_ops.h"
#include "rng.h"

#define POINT_COUNT_MULTIPLIER 100000.0
#define POINT_COUNT_LOG_BASE 1.05

int distribution_point_count(int width, int height) {
    assert(width > 0 && height > 0);     /* log(0) has no value (Python raises ValueError) */
    /* (w*h*100000)^2 is exact in Python; the double product below is that number correctly rounded,
     * like Python's conversion of the integer to float in math.log */
    double v = (double) width * height * POINT_COUNT_MULTIPLIER;
    return py_round(log(v * v) / log(POINT_COUNT_LOG_BASE)) * 2;
}

/* ==== uniform =================================================================================================== */

#define UNIFORM_DISTANCE_DIVISOR 100

static void uniform_distribution(const Image *image, int x_min, int x_max, int y_min, int y_max, PointVec *out) {
    int min_side = image->width < image->height ? image->width : image->height;
    int min_distance = (int) (min_side / (double) UNIFORM_DISTANCE_DIVISOR);
    int count = distribution_point_count(image->width, image->height);

    /* discrete uniform distribution, upper bounds excluded (scipy.stats.randint) */
    int *xs = xmalloc(sizeof(int) * (size_t) count);
    int *ys = xmalloc(sizeof(int) * (size_t) count);
    for (int i = 0; i < count; i++)
        xs[i] = rng_randint_excl(x_min, x_max);
    for (int i = 0; i < count; i++)
        ys[i] = rng_randint_excl(y_min, y_max);
    Point *pts = xmalloc(sizeof(Point) * (size_t) count);
    for (int i = 0; i < count; i++) {
        pts[i].x = xs[i];
        pts[i].y = ys[i];
    }
    /* close points removed */
    remove_similar_points(pts, (size_t) count, min_distance, out);
    free(xs);
    free(ys);
    free(pts);
}

/* ==== normal distribution around the rule-of-thirds points ======================================================== */

#define NORMAL_DISTANCE_DIVISOR 100

static void normal_points(double cx, double cy, int count, double sd_x, double sd_y, PointVec *out) {
    double *xs = xmalloc(sizeof(double) * (size_t) count);
    double *ys = xmalloc(sizeof(double) * (size_t) count);
    for (int i = 0; i < count; i++)
        xs[i] = rng_normal(cx, sd_x);
    for (int i = 0; i < count; i++)
        ys[i] = rng_normal(cy, sd_y);
    size_t start = out->len;
    for (int i = 0; i < count; i++) {
        Point p = {py_round(xs[i]), py_round(ys[i])};
        pv_push(out, p);
    }
    free(xs);
    free(ys);
    /* no duplicates among the points of one centre (a set in Python).
     * `part` is a view into `out`, not an owner: it must never be grown (pv_push) or freed (pv_free). */
    PointVec part = {out->data + start, out->len - start, out->len - start};
    pv_unique(&part);
    out->len = start + part.len;
}

static void normal_thirds_distribution(const Image *image, PointVec *out) {
    int w = image->width;
    int h = image->height;
    int min_side = w < h ? w : h;
    int min_distance = (int) (min_side / (double) NORMAL_DISTANCE_DIVISOR);
    int count = distribution_point_count(w, h);

    /* intersections of the thirds = means of the normal distributions, clockwise from the top left */
    double cx[4] = {w * (1.0 / 3), w * (2.0 / 3), w * (1.0 / 3), w * (2.0 / 3)};
    double cy[4] = {h * (1.0 / 3), h * (1.0 / 3), h * (2.0 / 3), h * (2.0 / 3)};
    /* standard deviation = half of the distance between the means */
    double sd_x = (cx[1] - cx[0]) / 2;
    double sd_y = (cy[2] - cy[0]) / 2;

    PointVec all;
    pv_init(&all);
    for (int c = 0; c < 4; c++)
        normal_points(cx[c], cy[c], (int) (count / 4.0), sd_x, sd_y, &all);

    /* points inside the image, without duplicates */
    PointVec inside;
    pv_init(&inside);
    for (size_t i = 0; i < all.len; i++)
        if (is_point_in_image(image, all.data[i]))
            pv_push(&inside, all.data[i]);
    pv_unique(&inside);

    remove_similar_points(inside.data, inside.len, min_distance, out);
    pv_free(&all);
    pv_free(&inside);
}

/* ==== Mitchell's best-candidate algorithm ========================================================================= */

#define CANDIDATE_COUNT_MULTIPLIER 2
#define GRID_MIN_CAPACITY 16         /* smallest point storage of the grid */

/* uniform grid of the accepted points for nearest-neighbour queries */
typedef struct {
    int min_x, min_y, cell;
    int gx, gy;
    int *head;          /* first point of every cell, -1 = none */
    int *next;          /* next point in the same cell */
    Point *pts;
    int n, cap;
} Grid;

static void grid_init(Grid *g, int x_min, int x_max, int y_min, int y_max, int expected) {
    int64_t rx = (int64_t) x_max - x_min;
    int64_t ry = (int64_t) y_max - y_min;
    if (rx < 1)
        rx = 1;
    if (ry < 1)
        ry = 1;
    int cell = (int) ceil(sqrt((double) rx * (double) ry / (expected > 0 ? expected : 1)));
    if (cell < 1)
        cell = 1;
    g->min_x = x_min;
    g->min_y = y_min;
    g->cell = cell;
    g->gx = (int) (rx / cell + 1);
    g->gy = (int) (ry / cell + 1);
    g->head = xmalloc(sizeof(int) * (size_t) g->gx * (size_t) g->gy);
    for (int64_t i = 0; i < (int64_t) g->gx * g->gy; i++)
        g->head[i] = -1;
    g->cap = expected > GRID_MIN_CAPACITY ? expected : GRID_MIN_CAPACITY;
    g->next = xmalloc(sizeof(int) * (size_t) g->cap);
    g->pts = xmalloc(sizeof(Point) * (size_t) g->cap);
    g->n = 0;
}

static void grid_free(Grid *g) {
    free(g->head);
    free(g->next);
    free(g->pts);
}

static inline int grid_cx(const Grid *g, int x) {
    return clamp_int((x - g->min_x) / g->cell, 0, g->gx - 1);
}

static inline int grid_cy(const Grid *g, int y) {
    return clamp_int((y - g->min_y) / g->cell, 0, g->gy - 1);
}

static void grid_add(Grid *g, Point p) {
    if (g->n == g->cap) {
        g->cap *= 2;
        g->next = xrealloc(g->next, sizeof(int) * (size_t) g->cap);
        g->pts = xrealloc(g->pts, sizeof(Point) * (size_t) g->cap);
    }
    int c = grid_cy(g, p.y) * g->gx + grid_cx(g, p.x);
    g->pts[g->n] = p;
    g->next[g->n] = g->head[c];
    g->head[c] = g->n;
    g->n++;
}

/* Squared distance from q to the nearest point; stops early (returning a value <= cutoff) as soon as a point
 * at squared distance <= cutoff is found. */
static int64_t grid_nearest(const Grid *g, Point q, int64_t cutoff) {
    int cx = grid_cx(g, q.x);
    int cy = grid_cy(g, q.y);
    int64_t best = INT64_MAX;
    int max_ring = g->gx > g->gy ? g->gx : g->gy;
    for (int r = 0; r <= max_ring; r++) {
        for (int yy = cy - r; yy <= cy + r; yy++) {
            if (yy < 0 || yy >= g->gy)
                continue;
            bool edge_row = yy == cy - r || yy == cy + r;
            for (int xx = cx - r; xx <= cx + r; xx += edge_row ? 1 : 2 * r) {
                if (xx >= 0 && xx < g->gx) {
                    for (int k = g->head[yy * g->gx + xx]; k >= 0; k = g->next[k]) {
                        int64_t dx = (int64_t) g->pts[k].x - q.x;
                        int64_t dy = (int64_t) g->pts[k].y - q.y;
                        int64_t d2 = dx * dx + dy * dy;
                        if (d2 < best) {
                            best = d2;
                            if (best <= cutoff)
                                return best;
                        }
                    }
                }
                if (r == 0)
                    break;
            }
        }
        /* points in farther rings are more than r * cell away */
        int64_t reach = (int64_t) r * g->cell;
        if (best != INT64_MAX && best <= reach * reach)
            break;
    }
    return best;
}

static void candidates(int count, int x_min, int x_max, int y_min, int y_max, PointVec *out) {
    out->len = 0;
    int *xs = xmalloc(sizeof(int) * (size_t) count);
    for (int i = 0; i < count; i++)
        xs[i] = rng_randint_excl(x_min, x_max);
    for (int i = 0; i < count; i++) {
        Point p = {xs[i], rng_randint_excl(y_min, y_max)};
        pv_push(out, p);
    }
    free(xs);
    pv_unique(out);      /* duplicates removed */
}

static void mitchell_distribution(const Image *image, int x_min, int x_max, int y_min, int y_max, PointVec *out) {
    int count = distribution_point_count(image->width, image->height);
    /* there cannot be more different points than possible positions (upper bounds excluded) */
    int64_t positions = ((int64_t) x_max - x_min) * ((int64_t) y_max - y_min);
    if (positions < count)
        count = (int) (positions > 0 ? positions : 0);

    Grid grid;
    grid_init(&grid, x_min, x_max, y_min, y_max, count);
    PointVec cand;
    pv_init(&cand);

    /* the first point at random */
    candidates(1, x_min, x_max, y_min, y_max, &cand);
    pv_push(out, cand.data[0]);
    grid_add(&grid, cand.data[0]);

    while ((int64_t) out->len < count) {
        candidates(CANDIDATE_COUNT_MULTIPLIER * (int) out->len, x_min, x_max, y_min, y_max, &cand);
        /* the candidate with the largest distance to its nearest accepted point (the first one on ties) */
        int64_t best = -1;
        size_t best_index = 0;
        for (size_t i = 0; i < cand.len; i++) {
            int64_t d2 = grid_nearest(&grid, cand.data[i], best);
            if (d2 > best) {
                best = d2;
                best_index = i;
            }
        }
        if (best == 0)
            continue;       /* every candidate coincides with an accepted point */
        pv_push(out, cand.data[best_index]);
        grid_add(&grid, cand.data[best_index]);
    }
    pv_free(&cand);
    grid_free(&grid);
}

/* ==== Laplace operator ==================================================================================== */

#define LAPLACE_POINT_COUNT_MULTIPLIER 0.05   /* share of pixels with the largest gradient taken as edges */
#define AREA_DIVISOR 500
#define SIDE_DIVISOR 20
#define LAPLACE_DISTANCE_DIVISOR 65
#define MAX_VERTEX_COLOR_DIFFERENCE 0.85

typedef struct {
    int max_triangle_area;
    int max_side_length;
} LaplaceParams;

/* new points for one triangle of the current triangulation (split_triangle of the three subclasses) */
static int split_triangle(DistributionType type, const LaplaceParams *lp, const Point *t, const Image *image,
                          Point *new_points) {
    switch (type) {
        case DISTRIBUTION_LAPLACE_AREA: {
            int64_t a2 = (int64_t) t[0].x * (t[1].y - t[2].y) + (int64_t) t[1].x * (t[2].y - t[0].y)
                         + (int64_t) t[2].x * (t[0].y - t[1].y);
            double area = (double) (a2 < 0 ? -a2 : a2) / 2;
            if (area > lp->max_triangle_area) {
                new_points[0] = find_polygon_centroid(t, 3);
                return 1;
            }
            return 0;
        }
        case DISTRIBUTION_LAPLACE_LENGTH: {
            int count = 0;
            for (int i = 0; i < 3; i++) {
                Point other = t[(i + 1) % 3];
                if (euclidean_distance(t[i], other) > lp->max_side_length) {
                    new_points[count] = line_center(t[i], other);
                    count++;
                }
            }
            return count;
        }
        default: {   /* DISTRIBUTION_LAPLACE_GRADIENT */
            Color average = find_points_average_color(image, t, 3);
            for (int i = 0; i < 3; i++) {
                Color c = get_point_color(image, t[i]);
                if (get_colors_difference(c, average) > MAX_VERTEX_COLOR_DIFFERENCE) {
                    new_points[0] = find_polygon_centroid(t, 3);
                    return 1;
                }
            }
            return 0;
        }
    }
}

/* Laplace filter (LAPLACE_CONVOLUTION_MATRIX) of channel c at pixel (i, j) of the edge-padded image, like
 * separate_color_channels + convolute, computed directly to save memory. All terms are small integers, so the
 * double sum is exact. */
static int laplace_at(const Image *image, int i, int j, int c) {
    int w = image->width;
    int h = image->height;
    double sum = 0;
    for (int ic = -1; ic <= 1; ic++) {
        for (int jc = -1; jc <= 1; jc++) {
            int y = clamp_int(i + ic, 0, h - 1);
            int x = clamp_int(j + jc, 0, w - 1);
            sum += LAPLACE_CONVOLUTION_MATRIX[(ic + 1) * 3 + (jc + 1)] * image->rgb[((size_t) y * w + x) * 3 + c];
        }
    }
    return (int) sum;
}

/* Gradient of every pixel (row-major): sum of the Laplace filter of the three channels (malloc'ed). */
static int *laplace_gradient(const Image *image) {
    int w = image->width;
    int h = image->height;
    size_t n = (size_t) w * h;
    int *gradient = xmalloc(sizeof(int) * n);
    for (int i = 0; i < h; i++)
        for (int j = 0; j < w; j++)
            gradient[(size_t) i * w + j] = laplace_at(image, i, j, 0) + laplace_at(image, i, j, 1)
                                           + laplace_at(image, i, j, 2);
    return gradient;
}

/* The `keep` pixels with the largest |gradient|, largest first, stable (row-major order on ties), appended to
 * out. Counting sort: bucket b holds the pixels with |gradient| = max_abs - b. */
static void pixels_by_gradient(const int *gradient, int width, size_t n, size_t keep, PointVec *out) {
    int max_abs = 0;
    for (size_t k = 0; k < n; k++) {
        int a = abs(gradient[k]);
        if (a > max_abs)
            max_abs = a;
    }
    size_t *bucket_start = xcalloc((size_t) max_abs + 2, sizeof(size_t));
    for (size_t k = 0; k < n; k++)
        bucket_start[max_abs - abs(gradient[k]) + 1]++;
    for (int b = 1; b <= max_abs + 1; b++)
        bucket_start[b] += bucket_start[b - 1];
    Point *sorted = xmalloc(sizeof(Point) * n);
    for (size_t k = 0; k < n; k++) {
        size_t *next_free = &bucket_start[max_abs - abs(gradient[k])];
        sorted[*next_free].x = (int) (k % (size_t) width);
        sorted[*next_free].y = (int) (k / (size_t) width);
        (*next_free)++;
    }
    pv_append(out, sorted, keep);
    free(sorted);
    free(bucket_start);
}

/* Triangulates the points and adds new ones (split_triangle) until no triangle needs splitting. */
static void refine_triangulation(const Image *image, DistributionType type, const LaplaceParams *lp,
                                 PointVec *coords) {
    PointSet present;
    ps_init(&present, coords->len * 2);
    for (size_t k = 0; k < coords->len; k++)
        ps_add(&present, coords->data[k]);

    bool change = true;
    while (change) {
        change = false;
        int *tris;
        int ntri = delaunay_triangulate(coords->data, (int) coords->len, &tris);
        for (int t = 0; t < ntri; t++) {
            Point tp[3] = {coords->data[tris[3 * t]], coords->data[tris[3 * t + 1]],
                           coords->data[tris[3 * t + 2]]};
            Point np[3];
            int count = split_triangle(type, lp, tp, image, np);
            for (int k = 0; k < count; k++) {
                if (ps_add(&present, np[k])) {
                    pv_push(coords, np[k]);
                    change = true;
                }
            }
        }
        free(tris);
    }
    ps_free(&present);
}

static void laplace_distribution(const Image *image, DistributionType type, PointVec *out) {
    int w = image->width;
    int h = image->height;
    int min_side = w < h ? w : h;
    LaplaceParams lp;
    lp.max_triangle_area = (int) ((double) w * h / AREA_DIVISOR);
    lp.max_side_length = (int) (min_side / (double) SIDE_DIVISOR);
    int min_distance = (int) (min_side / (double) LAPLACE_DISTANCE_DIVISOR);

    /* the pixels with the largest gradient are the edges of the image */
    size_t n = (size_t) w * h;
    size_t keep = (size_t) ((double) n * LAPLACE_POINT_COUNT_MULTIPLIER);
    int *gradient = laplace_gradient(image);
    PointVec coords;
    pv_init(&coords);
    pixels_by_gradient(gradient, w, n, keep, &coords);
    free(gradient);

    /* triangulate and add points until no triangle is too large */
    refine_triangulation(image, type, &lp, &coords);

    /* points far enough from each other (no tiny triangles) */
    remove_similar_points(coords.data, coords.len, min_distance, out);
    pv_free(&coords);
}

/* ==== splitting Voronoi regions by colour error =============================================================== */

#define MAX_STANDARD_DEVIATION 0.15
#define MIN_AREA_SIZE_DIVISOR 10000

/* some points of the polygon, drawn with a normal distribution around the generator */
static void points_around_generator(const Image *image, const Point *vertices, int n, Point generator,
                                    const DPoint *bounds, bool intersects_bounds, PointVec *out) {
    out->len = 0;
    DPointVec poly;
    dpv_init(&poly);
    DPoint *v = xmalloc(sizeof(DPoint) * (size_t) n);
    for (int i = 0; i < n; i++) {
        v[i].x = vertices[i].x;
        v[i].y = vertices[i].y;
    }
    if (intersects_bounds) {
        /* cropped so no points are found outside the image */
        crop_polygon_by_bounds(bounds, 4, v, (size_t) n, &poly);
    } else {
        for (int i = 0; i < n; i++)
            dpv_push(&poly, v[i]);
    }
    free(v);

    if (poly.len == 0) {
        /* no vertex of the polygon in the image */
        pv_push(out, generator);
        dpv_free(&poly);
        return;
    }

    /* largest distance between a (truncated) vertex and the generator */
    int64_t max_dx = INT64_MIN;
    int64_t max_dy = INT64_MIN;
    for (size_t i = 0; i < poly.len; i++) {
        int64_t dx = llabs((int64_t) (int) poly.data[i].x - generator.x);
        int64_t dy = llabs((int64_t) (int) poly.data[i].y - generator.y);
        if (dx > max_dx)
            max_dx = dx;
        if (dy > max_dy)
            max_dy = dy;
    }
    /* standard deviation = a third of the largest distance */
    double sd_x = (double) max_dx / 3;
    double sd_y = (double) max_dy / 3;

    int count = (int) (polygon_area(poly.data, poly.len) / 2);
    double *xs = xmalloc(sizeof(double) * (size_t) count);     /* count >= 0: an area */
    double *ys = xmalloc(sizeof(double) * (size_t) count);
    for (int i = 0; i < count; i++)
        xs[i] = rng_normal(generator.x, sd_x);
    for (int i = 0; i < count; i++)
        ys[i] = rng_normal(generator.y, sd_y);
    for (int i = 0; i < count; i++) {
        Point p = {py_round(xs[i]), py_round(ys[i])};
        /* inside the image and inside the polygon */
        if (is_point_in_image(image, p) && polygon_contains(poly.data, poly.len, p.x, p.y))
            pv_push(out, p);
    }
    pv_unique(out);
    free(xs);
    free(ys);
    dpv_free(&poly);
}

static double polygon_color_standard_deviation(const Image *image, const Point *vertices, int n, Point generator,
                                               const DPoint *bounds, bool intersects_bounds) {
    PointVec pts;
    pv_init(&pts);
    points_around_generator(image, vertices, n, generator, bounds, intersects_bounds, &pts);
    if (pts.len <= 1) {
        pv_free(&pts);
        return 0;
    }
    Color average = find_points_average_color(image, pts.data, pts.len);
    double sd_r = 0;
    double sd_g = 0;
    double sd_b = 0;
    for (size_t i = 0; i < pts.len; i++) {
        const uint8_t *px = image->rgb + ((size_t) pts.data[i].y * image->width + pts.data[i].x) * 3;
        double dr = px[0] / 255.0 - average.r;
        double dg = px[1] / 255.0 - average.g;
        double db = px[2] / 255.0 - average.b;
        sd_r += dr * dr;
        sd_g += dg * dg;
        sd_b += db * db;
    }
    double factor = 1.0 / (double) (pts.len - 1);
    sd_r = sd_r * factor;
    sd_g = sd_g * factor;
    sd_b = sd_b * factor;
    pv_free(&pts);
    return sqrt(sd_r) + sqrt(sd_g) + sqrt(sd_b);
}

/* What one round of error_distribution keeps between its regions. */
typedef struct {
    const Image *image;
    double min_area;                /* regions smaller than this are not split */
    DPoint bounds[4];               /* the image bounds */
    PointSet final_generators;      /* generators of final regions */
    PointVec region;                /* scratch: the rounded vertices of the current region */
    DPointVec polygon, cropped;     /* scratch: the region as doubles, cropped to the bounds */
} ErrorSplit;

/* Region i of the Voronoi diagram of coords: either final (its generator is added to final_generators) or
 * split by a new point appended to coords. Returns true if a point was added. */
static bool split_region_by_error(ErrorSplit *es, const Voronoi *vd, int i, PointVec *coords) {
    Point generator = coords->data[i];
    if (ps_contains(&es->final_generators, generator))
        return false;      /* final region */
    if (vd->status[i] != VORONOI_FINITE || vd->count[i] < 1) {
        /* no region, or unbounded (outside the image) */
        ps_add(&es->final_generators, generator);
        return false;
    }

    es->region.len = 0;
    bool intersects_bounds = false;
    for (int k = 0; k < vd->count[i]; k++) {
        DPoint v = vd->vertices[vd->start[i] + k];
        Point p = {py_round(v.x), py_round(v.y)};
        pv_push(&es->region, p);
        if (!is_point_in_image(es->image, p))
            intersects_bounds = true;
    }

    if (polygon_area_int(es->region.data, es->region.len) < es->min_area) {
        /* smaller than the minimum area: not split further */
        ps_add(&es->final_generators, generator);
        return false;
    }

    double sd = polygon_color_standard_deviation(es->image, es->region.data, (int) es->region.len, generator,
                                                 es->bounds, intersects_bounds);
    if (sd <= MAX_STANDARD_DEVIATION) {
        ps_add(&es->final_generators, generator);
        return false;
    }

    es->polygon.len = 0;
    for (size_t k = 0; k < es->region.len; k++) {
        DPoint d = {es->region.data[k].x, es->region.data[k].y};
        dpv_push(&es->polygon, d);
    }
    const DPoint *pv = es->polygon.data;
    size_t pn = es->polygon.len;
    if (intersects_bounds) {
        /* cropped, so the new point is not outside the image */
        crop_polygon_by_bounds(es->bounds, 4, es->polygon.data, es->polygon.len, &es->cropped);
        pv = es->cropped.data;
        pn = es->cropped.len;
    }
    /* a new point in the region, different from the generator */
    Point new_point;
    if (!random_point_in_polygon(pv, pn, &generator, &new_point)) {
        /* no other integer point in the region: it cannot be split */
        ps_add(&es->final_generators, generator);
        return false;
    }
    pv_push(coords, new_point);
    return true;
}

static void error_distribution(const Image *image, int x_min, int x_max, int y_min, int y_max, PointVec *out) {
    int w = image->width;
    int h = image->height;

    /* starting points: uniform distribution */
    PointVec coords;
    pv_init(&coords);
    uniform_distribution(image, x_min, x_max, y_min, y_max, &coords);

    /* far points, so no non-convex regions are made inside the image */
    Point far[4];
    voronoi_far_points(w, h, far);
    pv_append(&coords, far, 4);

    ErrorSplit es = {
        .image = image,
        .min_area = (double) w * h / MIN_AREA_SIZE_DIVISOR,
        .bounds = {{0, 0}, {0, h - 1}, {w - 1, h - 1}, {w - 1, 0}},
    };
    ps_init(&es.final_generators, coords.len * 2);
    pv_init(&es.region);
    dpv_init(&es.polygon);
    dpv_init(&es.cropped);

    /* new Voronoi diagrams until no region is split */
    bool change = true;
    while (change) {
        change = false;
        Voronoi vd;
        voronoi_build(coords.data, (int) coords.len, &vd);
        int count = (int) coords.len;
        for (int i = 0; i < count; i++)
            if (split_region_by_error(&es, &vd, i, &coords))
                change = true;
        voronoi_free(&vd);
    }
    ps_free(&es.final_generators);
    pv_free(&es.region);
    dpv_free(&es.polygon);
    dpv_free(&es.cropped);
    pv_append(out, coords.data, coords.len);
    pv_free(&coords);
}

/* ==== dispatcher ============================================================================================ */

void generate_points(const Image *image, DistributionType distribution, int x_min, int x_max, int y_min, int y_max,
                     PointVec *out) {
    out->len = 0;
    switch (distribution) {
        case DISTRIBUTION_UNIFORM:
            uniform_distribution(image, x_min, x_max, y_min, y_max, out);
            break;
        case DISTRIBUTION_NORMAL_THIRDS:
            normal_thirds_distribution(image, out);
            break;
        case DISTRIBUTION_LAPLACE_AREA:
        case DISTRIBUTION_LAPLACE_LENGTH:
        case DISTRIBUTION_LAPLACE_GRADIENT:
            laplace_distribution(image, distribution, out);
            break;
        case DISTRIBUTION_QUADTREE: {
            /* the corners of the image: the space the quadtree divides */
            Point corners[4] = {{0, 0}, {image->width, 0}, {image->width, image->height}, {0, image->height}};
            pv_append(out, corners, 4);
            break;
        }
        case DISTRIBUTION_ERROR:
            error_distribution(image, x_min, x_max, y_min, y_max, out);
            break;
        case DISTRIBUTION_MITCHELL:
            mitchell_distribution(image, x_min, x_max, y_min, y_max, out);
            break;
        default:
            break;
    }
}
