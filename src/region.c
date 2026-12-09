#include "region.h"

#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "color_utils.h"
#include "geometry_utils.h"
#include "image_drawer.h"
#include "polygon_ops.h"
#include "rng.h"

#define PAPER_CHANNEL_ADDITION 0.15    /* lightening of the colours for the paper effect */
/* blue is lightened less, so the paper looks yellowish; same operation order as a_region.py
 * (PAPER_CHANNEL_ADDITION * 5/6), which rounds differently from 0.15 * (5.0 / 6) */
#define PAPER_BLUE_ADDITION (PAPER_CHANNEL_ADDITION * 5 / 6)

/* multiple-shapes effect: random_number = randint(1, SHAPE_RANDOM_MAX) picks the shape
 * (quadtree_region.py: <= 25 rectangle, <= 50 oval, <= 75 triangle, otherwise rhombus) */
#define SHAPE_RANDOM_MAX 100
#define SHAPE_RECTANGLE_MAX 25
#define SHAPE_OVAL_MAX 50
#define SHAPE_TRIANGLE_MAX 75

#define REGIONS_INITIAL_CAPACITY 64     /* first allocation of a RegionVec */

/* limits of the oval size for the rectangle-with-oval effect */
#define MIN_RATIO 0.25
#define MAX_RATIO 2.0

void rv_init(RegionVec *rv) {
    rv->items = NULL;
    rv->len = 0;
    rv->cap = 0;
}

void rv_push(RegionVec *rv, RegionKind kind, const Point *vertices, int n, Color color, Point generator) {
    if (rv->len == rv->cap) {
        rv->cap = rv->cap ? rv->cap * 2 : REGIONS_INITIAL_CAPACITY;
        rv->items = xrealloc(rv->items, rv->cap * sizeof(Region));
    }
    Region *r = &rv->items[rv->len];
    rv->len++;
    r->kind = kind;
    r->n = n;
    r->vertices = xmalloc(sizeof(Point) * (size_t) n);
    if (n)
        memcpy(r->vertices, vertices, sizeof(Point) * (size_t) n);
    r->color = color;
    r->generator = generator;
}

void rv_free(RegionVec *rv) {
    for (size_t i = 0; i < rv->len; i++)
        free(rv->items[i].vertices);
    free(rv->items);
    rv_init(rv);
}

static int x_axis_length(const Region *r) {
    int min_x;
    int min_y;
    int nx;
    int ny;
    find_rectangle_size(r->vertices, r->n, &min_x, &min_y, &nx, &ny);
    return nx;
}

static int y_axis_length(const Region *r) {
    int min_x;
    int min_y;
    int nx;
    int ny;
    find_rectangle_size(r->vertices, r->n, &min_x, &min_y, &nx, &ny);
    return ny;
}

void region_draw_basic(const Region *r, cairo_t *cr) {
    draw_polygon(cr, r->vertices, r->n, r->color, r->color, 1);
}

void region_draw_grid(const Region *r, cairo_t *cr, double border_width, Color border_color, bool colorful) {
    if (r->n == 0)
        return;
    /* all borders in one colour, or every border in the complementary colour of its region */
    Color border = colorful ? find_complementary_color(r->color) : border_color;
    draw_polygon(cr, r->vertices, r->n, r->color, border, border_width);
}

static bool is_vertex_of(const Region *r, Point p) {
    for (int i = 0; i < r->n; i++)
        if (point_eq(r->vertices[i], p))
            return true;
    return false;
}

void region_draw_gradients(const Region *r, cairo_t *cr, const Image *image) {
    /* the region is split in two */
    Point **parts;
    int *counts;
    int nparts = split_polygon(r->vertices, r->n, &parts, &counts);

    if (nparts < 2) {
        /* not split (e.g. too small) */
        split_polygon_free(parts, counts, nparts);
        draw_polygon(cr, r->vertices, r->n, r->color, r->color, 1);
        return;
    }

    /* all points of both parts - fewer points make disturbing holes in the gradients */
    PointVec points1;
    PointVec points2;
    pv_init(&points1);
    pv_init(&points2);
    find_points_in_polygon(parts[0], counts[0], -1, image, &points1);
    find_points_in_polygon(parts[1], counts[1], -1, image, &points2);

    if (points1.len == 0 || points2.len == 0) {
        pv_free(&points1);
        pv_free(&points2);
        split_polygon_free(parts, counts, nparts);
        draw_polygon(cr, r->vertices, r->n, r->color, r->color, 1);
        return;
    }

    /* the most common colour of each part */
    Color start_color;
    Color end_color;
    find_points_most_common_colors(image, points1.data, points1.len, 1, &start_color);
    find_points_most_common_colors(image, points2.data, points2.len, 1, &end_color);

    /* the most distant pair of original vertices, one from each part */
    double max_distance = -INFINITY;
    Point start = {0, 0};
    Point end = {0, 0};
    bool found = false;
    for (int i = 0; i < counts[0]; i++) {
        Point v1 = parts[0][i];
        if (!is_vertex_of(r, v1))
            continue;
        for (int j = 0; j < counts[1]; j++) {
            Point v2 = parts[1][j];
            if (!is_vertex_of(r, v2))
                continue;
            double d = euclidean_distance(v1, v2);
            if (d > max_distance) {
                max_distance = d;
                start = v1;
                end = v2;
                found = true;
            }
        }
    }

    if (found)
        draw_polygon_with_gradient(cr, r->vertices, r->n, start, end, start_color, end_color);
    else
        draw_polygon(cr, r->vertices, r->n, r->color, r->color, 1);   /* see findings: Python fails here */

    pv_free(&points1);
    pv_free(&points2);
    split_polygon_free(parts, counts, nparts);
}

void region_draw_paper(const Region *r, cairo_t *cr) {
    /* lighter colour; blue lightened less, so the picture is more yellow */
    Color c = {fmin(r->color.r + PAPER_CHANNEL_ADDITION, 1),
               fmin(r->color.g + PAPER_CHANNEL_ADDITION, 1),
               fmin(r->color.b + PAPER_BLUE_ADDITION, 1)};
    draw_polygon(cr, r->vertices, r->n, c, c, 1);
}

void region_draw_multiple_shapes(const Region *r, cairo_t *cr) {
    if (r->kind != REGION_QUADTREE)
        return;
    int random_number = rng_randint(1, SHAPE_RANDOM_MAX);

    if (random_number <= SHAPE_RECTANGLE_MAX) {
        /* rectangle */
        draw_polygon(cr, r->vertices, r->n, r->color, r->color, 1);
    } else if (random_number <= SHAPE_OVAL_MAX) {
        /* oval */
        Point center = find_polygon_centroid(r->vertices, r->n);
        double radius_x = x_axis_length(r) / 2.0;
        double radius_y = y_axis_length(r) / 2.0;
        draw_oval(cr, center, radius_x, radius_y, r->color);
    } else if (random_number <= SHAPE_TRIANGLE_MAX) {
        /* triangle: one of the vertices (not the first one) removed */
        assert(r->n >= 2);      /* otherwise there is no vertex to remove */
        Point *v = xmalloc(sizeof(Point) * (size_t) r->n);
        memcpy(v, r->vertices, sizeof(Point) * (size_t) r->n);
        int random_index = rng_randint(1, r->n - 1);
        memmove(v + random_index, v + random_index + 1, sizeof(Point) * (size_t) (r->n - random_index - 1));
        draw_polygon(cr, v, r->n - 1, r->color, r->color, 1);
        free(v);
    } else {
        /* rhombus from the centres of the sides */
        Point *v = xmalloc(sizeof(Point) * (size_t) r->n);
        for (int i = 0; i < r->n; i++)
            v[i] = line_center(r->vertices[i], r->vertices[(i + 1) % r->n]);
        draw_polygon(cr, v, r->n, r->color, r->color, 1);
        free(v);
    }
}

void region_draw_rectangle_with_oval(const Region *r, cairo_t *cr, const Image *image) {
    if (r->kind != REGION_QUADTREE)
        return;
    int min_x;
    int min_y;
    int nx;
    int ny;
    find_rectangle_size(r->vertices, r->n, &min_x, &min_y, &nx, &ny);
    /* all integer points of the rectangle, x in the outer loop */
    PointVec pts;
    pv_init(&pts);
    for (int x = min_x; x < min_x + nx; x++)
        for (int y = min_y; y < min_y + ny; y++) {
            Point p = {x, y};
            pv_push(&pts, p);
        }

    Color colors[2];
    int ncolors = find_points_most_common_colors(image, pts.data, pts.len, 2, colors);
    Color rectangle_color = colors[0];

    if (ncolors < 2) {
        /* one colour only: rectangle without an oval */
        draw_polygon(cr, r->vertices, r->n, rectangle_color, rectangle_color, 1);
        pv_free(&pts);
        return;
    }
    Color oval_color = colors[1];

    /* share of pixels closer to the second colour, limited so the oval is neither too small nor too big */
    double ratio = get_colors_ratio(image, pts.data, pts.len, rectangle_color, oval_color);
    ratio = fmax(ratio, MIN_RATIO);
    ratio = fmin(ratio, MAX_RATIO);

    draw_polygon(cr, r->vertices, r->n, rectangle_color, rectangle_color, 1);

    Point center = find_polygon_centroid(r->vertices, r->n);
    double radius_x = (x_axis_length(r) / 4.0) * ratio;
    double radius_y = (y_axis_length(r) / 4.0) * ratio;
    draw_oval(cr, center, radius_x, radius_y, oval_color);
    pv_free(&pts);
}
