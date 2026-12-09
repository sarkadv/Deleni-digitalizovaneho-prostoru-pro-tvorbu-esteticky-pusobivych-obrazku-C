/*
 * Geometry helpers (util/geometry_utils.py, geometry/point_2d.py).
 * Polygon clipping and splitting are in polygon_ops.h.
 */
#ifndef STYLIZE_GEOMETRY_UTILS_H
#define STYLIZE_GEOMETRY_UTILS_H

#include "common.h"

/* Is p a pixel of the image? */
static inline bool is_point_in_image(const Image *image, Point p) {
    return !(p.x < 0 || p.x >= image->width || p.y < 0 || p.y >= image->height);
}

/* Integer points of a rectangle are x in [min_x, max_x) and y in [min_y, max_y) (find_rectangle_points). */
void find_rectangle_bounds(const Point *vertices, int n, int *min_x, int *max_x, int *min_y, int *max_y);

/* The same points as x in [*min_x, *min_x + *nx) and y in [*min_y, *min_y + *ny); *nx, *ny >= 0. */
void find_rectangle_size(const Point *vertices, int n, int *min_x, int *min_y, int *nx, int *ny);

/* The polygon's vertices followed by the integer points strictly inside the convex hull of the vertices,
 * in random order; stops when `limit` points are collected (-1 = no limit). Empty if no vertex lies in the
 * image; points outside the image are skipped (vertices are always kept). */
void find_points_in_polygon(const Point *vertices, int n, int limit, const Image *image, PointVec *out);

/* Area of the polygon given by the vertices (absolute value of the shoelace formula). */
double polygon_area(const DPoint *vertices, size_t n);
/* The same for integer vertices (exact sum). */
double polygon_area_int(const Point *vertices, size_t n);

/* Point strictly inside the polygon (even-odd rule; points on an edge are not inside). */
bool polygon_contains(const DPoint *vertices, size_t n, double x, double y);

/* Random integer point strictly inside the polygon and different from `excluded` (may be NULL).
 * Returns false if there is no such point. */
bool random_point_in_polygon(const DPoint *vertices, size_t n, const Point *excluded, Point *out);

/* Average of the vertices truncated toward zero; (-1, -1) for no vertices. */
Point find_polygon_centroid(const Point *vertices, int n);

/* Index i of the longest side (vertices[i], vertices[(i + 1) % n]), the first one on ties; -1 if n == 0. */
int find_polygon_longest_side(const Point *vertices, int n);

/* Points in input order, without those closer than or exactly `min_distance` to an earlier kept point. */
void remove_similar_points(const Point *points, size_t n, int min_distance, PointVec *out);

/* Distance of two points. */
double euclidean_distance(Point a, Point b);

/* Centre of the line, coordinates truncated toward zero. */
Point line_center(Point a, Point b);

#endif
