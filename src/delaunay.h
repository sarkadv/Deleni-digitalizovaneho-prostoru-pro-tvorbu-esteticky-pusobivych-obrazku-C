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
    int8_t *status;      /* per point, VORONOI_* */
    int *start, *count;  /* bounded region of point i: vertices[start[i] .. start[i] + count[i]) */
    DPoint *vertices;    /* region vertices (circumcentres of the Delaunay triangles), counter-clockwise */
} Voronoi;

void voronoi_build(const Point *points, int n, Voronoi *vd);
void voronoi_free(Voronoi *vd);

#endif
