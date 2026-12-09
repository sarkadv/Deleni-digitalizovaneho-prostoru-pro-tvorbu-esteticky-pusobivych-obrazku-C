/*
 * Delaunay triangulation and Voronoi diagram of integer points (the Python program uses scipy.spatial
 * Delaunay / Voronoi, i.e. Qhull). Incremental Bowyer-Watson insertion with exact predicates
 * (128-bit integer arithmetic), so degenerate inputs (duplicates, collinear and cocircular points) are safe.
 */
#ifndef STYLIZE_DELAUNAY_H
#define STYLIZE_DELAUNAY_H

#include "common.h"

/* Triangulates the points (duplicate points are used once). Returns the number of triangles;
 * *triangles (malloc'ed) holds 3 indices into `points` per triangle, counter-clockwise.
 * All points collinear (or fewer than 3 distinct points) -> no triangles. */
int delaunay_triangulate(const Point *points, int n, int **triangles);

enum {
    VORONOI_FINITE = 0,      /* bounded region */
    VORONOI_INFINITE = 1,    /* unbounded region (point on the convex hull) */
    VORONOI_EMPTY = 2        /* no region (repeated point, or all points collinear) */
};

typedef struct {
    int n;               /* number of input points */
    int8_t *status;      /* owned; per point, VORONOI_* */
    int *start, *count;  /* owned; bounded region of point i: vertices[start[i] .. start[i] + count[i]) */
    DPoint *vertices;    /* owned; region vertices (circumcentres of the Delaunay triangles), counter-clockwise */
} Voronoi;

/* Voronoi diagram of the n points (scipy.spatial.Voronoi). Fills *vd, which owns all its arrays afterwards:
 * release them with voronoi_free. */
void voronoi_build(const Point *points, int n, Voronoi *vd);

/* Releases the arrays of a diagram made by voronoi_build and clears *vd. */
void voronoi_free(Voronoi *vd);

/* The four far points the Python program adds before building a Voronoi diagram, so that no region inside
 * the image is unbounded: (+-d, +-d) with d = 4 * the longer image side, in the order (-d, -d), (d, -d),
 * (d, d), (-d, d) (voronoi_tessellation.py, error_distribution.py). */
void voronoi_far_points(int width, int height, Point far[4]);

#endif
