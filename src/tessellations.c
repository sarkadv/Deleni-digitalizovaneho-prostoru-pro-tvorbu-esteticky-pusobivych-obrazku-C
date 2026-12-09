#include "tessellations.h"

#include <stdlib.h>
#include <string.h>

#include "color_utils.h"
#include "delaunay.h"
#include "geometry_utils.h"
#include "polygon_ops.h"

/* ==== Voronoi diagram ======================================================================================== */

static void voronoi_tessellation(const Point *points, int n, const Image *image, RegionVec *out) {
    int w = image->width;
    int h = image->height;
    /* far points, so no non-convex regions are made inside the image */
    Point *pts = xmalloc(sizeof(Point) * (size_t) (n + 4));
    if (n > 0)
        memcpy(pts, points, sizeof(Point) * (size_t) n);
    voronoi_far_points(w, h, pts + n);
    int total = n + 4;

    /* image bounds */
    DPoint bounds[4] = {{0, 0}, {0, h}, {w, h}, {w, 0}};

    Voronoi vd;
    voronoi_build(pts, total, &vd);
    DPointVec vertices;
    DPointVec cropped;
    dpv_init(&vertices);
    dpv_init(&cropped);
    PointVec region;
    pv_init(&region);

    for (int i = 0; i < total; i++) {
        if (vd.status[i] != VORONOI_FINITE || vd.count[i] < 1)
            continue;     /* no region, or an unbounded one outside the image */

        vertices.len = 0;
        bool intersects_bounds = false;
        for (int k = 0; k < vd.count[i]; k++) {
            DPoint v = vd.vertices[vd.start[i] + k];
            Point p = {py_round(v.x), py_round(v.y)};
            if (!is_point_in_image(image, p))
                intersects_bounds = true;
            DPoint d = {p.x, p.y};
            dpv_push(&vertices, d);
        }
        const DPoint *src = vertices.data;
        size_t ns = vertices.len;
        if (intersects_bounds) {
            crop_polygon_by_bounds(bounds, 4, vertices.data, vertices.len, &cropped);
            src = cropped.data;
            ns = cropped.len;
        }
        region.len = 0;
        for (size_t k = 0; k < ns; k++) {
            Point p = {py_round(src[k].x), py_round(src[k].y)};
            pv_push(&region, p);
        }
        Point generator = pts[i];
        rv_push(out, REGION_VORONOI, region.data, (int) region.len, get_point_color(image, generator), generator);
    }

    pv_free(&region);
    dpv_free(&vertices);
    dpv_free(&cropped);
    voronoi_free(&vd);
    free(pts);
}

/* ==== Delaunay triangulation ===================================================================================== */

static Color delaunay_base_color(const Image *image, const Point *t, bool fast) {
    PointVec pts;
    pv_init(&pts);
    if (fast) {
        /* only some points of the triangle: half of its area */
        int limit = (int) (polygon_area_int(t, 3) / 2);
        find_points_in_polygon(t, 3, limit, image, &pts);
    } else {
        /* all integer points of the triangle */
        find_points_in_polygon(t, 3, -1, image, &pts);
    }
    Color c;
    find_points_most_common_colors(image, pts.data, pts.len, 1, &c);
    pv_free(&pts);
    return c;
}

static void delaunay_tessellation(const Point *points, int n, const Image *image, bool fast, RegionVec *out) {
    int w = image->width;
    int h = image->height;
    /* image corners, so the triangles cover the whole picture */
    Point *pts = xmalloc(sizeof(Point) * (size_t) (n + 4));
    if (n > 0)
        memcpy(pts, points, sizeof(Point) * (size_t) n);
    Point bounds[4] = {{0, 0}, {w - 1, h - 1}, {0, h - 1}, {w - 1, 0}};
    memcpy(pts + n, bounds, sizeof bounds);

    int *tris;
    int ntri = delaunay_triangulate(pts, n + 4, &tris);
    Point generator = {0, 0};
    for (int t = 0; t < ntri; t++) {
        Point tp[3] = {pts[tris[3 * t]], pts[tris[3 * t + 1]], pts[tris[3 * t + 2]]};
        rv_push(out, REGION_DELAUNAY, tp, 3, delaunay_base_color(image, tp, fast), generator);
    }
    free(tris);
    free(pts);
}

/* ==== quadtree ============================================================================================== */

#define QUADTREE_MAX_STANDARD_DEVIATION 0.12
#define QUADTREE_MIN_AREA_DIVISOR 10000
#define QUADTREE_STACK_INITIAL_CAPACITY 64     /* rectangles waiting to be checked */

typedef struct {
    Point v[4];    /* NW, NE, SE, SW */
} Rect;

static void quadtree_tessellation(const Point *points, int n, const Image *image, RegionVec *out) {
    if (n < 4)
        return;
    double min_area = (double) image->width * image->height / QUADTREE_MIN_AREA_DIVISOR;
    Point none = {0, 0};

    size_t cap = QUADTREE_STACK_INITIAL_CAPACITY;
    size_t len = 0;
    Rect *stack = xmalloc(sizeof(Rect) * cap);
    memcpy(stack[len].v, points, sizeof(Point) * 4);     /* the whole image */
    len++;

    while (len > 0) {
        len--;
        Rect r = stack[len];
        Point nw = r.v[0];
        Point ne = r.v[1];
        Point se = r.v[2];
        Point sw = r.v[3];

        Color average = get_rectangle_average_color(r.v, 4, image);

        int64_t area = (int64_t) (ne.x - nw.x) * (sw.y - nw.y);
        if (area < min_area) {
            rv_push(out, REGION_QUADTREE, r.v, 4, average, none);     /* final region */
            continue;
        }
        double sd = get_rectangle_color_standard_deviation(r.v, 4, image, average);
        if (sd <= QUADTREE_MAX_STANDARD_DEVIATION) {
            rv_push(out, REGION_QUADTREE, r.v, 4, average, none);     /* final region */
            continue;
        }

        /* split in the middle of both axes (Python's round: half to even) */
        int xd = py_round((ne.x - nw.x) / 2.0) + nw.x;
        int yd = py_round((sw.y - nw.y) / 2.0) + nw.y;
        Rect children[4] = {
            {{nw, {xd, nw.y}, {xd, yd}, {nw.x, yd}}},                  /* top left */
            {{{xd, ne.y}, ne, {ne.x, yd}, {xd, yd}}},                  /* top right */
            {{{xd, yd}, {se.x, yd}, se, {xd, se.y}}},                  /* bottom right */
            {{{sw.x, yd}, {xd, yd}, {xd, sw.y}, sw}},                  /* bottom left */
        };
        if (len + 4 > cap) {
            cap *= 2;
            stack = xrealloc(stack, sizeof(Rect) * cap);
        }
        for (int k = 0; k < 4; k++) {
            stack[len] = children[k];
            len++;
        }
    }
    free(stack);
}

void generate_regions(const Point *points, int n, const Image *image, TessellationType tessellation, RegionVec *out) {
    switch (tessellation) {
        case TESSELLATION_VORONOI:
            voronoi_tessellation(points, n, image, out);
            break;
        case TESSELLATION_DELAUNAY_FAST:
            delaunay_tessellation(points, n, image, true, out);
            break;
        case TESSELLATION_DELAUNAY_BETTER_COLORS:
            delaunay_tessellation(points, n, image, false, out);
            break;
        case TESSELLATION_QUADTREE:
            quadtree_tessellation(points, n, image, out);
            break;
        default:
            break;
    }
}
