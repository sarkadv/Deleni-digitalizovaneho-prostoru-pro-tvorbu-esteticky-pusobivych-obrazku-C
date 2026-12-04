/*
 * One region of a tessellation and how it is drawn with each effect
 * (geometry/a_region.py, voronoi_region.py, delaunay_region.py, quadtree_region.py).
 */
#ifndef STYLIZE_REGION_H
#define STYLIZE_REGION_H

#include <cairo.h>

#include "common.h"

typedef enum {
    REGION_VORONOI,
    REGION_DELAUNAY,
    REGION_QUADTREE
} RegionKind;

typedef struct {
    RegionKind kind;
    Point *vertices;     /* owned */
    int n;
    Color color;         /* base colour */
    Point generator;     /* Voronoi regions only */
} Region;

typedef struct {
    Region *items;
    size_t len, cap;
} RegionVec;

void rv_init(RegionVec *rv);
/* appends a region; the vertices are copied */
void rv_push(RegionVec *rv, RegionKind kind, const Point *vertices, int n, Color color, Point generator);
void rv_free(RegionVec *rv);

void region_draw_basic(const Region *r, cairo_t *cr);
void region_draw_grid(const Region *r, cairo_t *cr, double border_width, Color border_color, bool colorful);
void region_draw_gradients(const Region *r, cairo_t *cr, const Image *image);
void region_draw_paper(const Region *r, cairo_t *cr);
/* quadtree regions only (nothing for the others) */
void region_draw_multiple_shapes(const Region *r, cairo_t *cr);
void region_draw_rectangle_with_oval(const Region *r, cairo_t *cr, const Image *image);

#endif
