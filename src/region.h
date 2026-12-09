/*
 * One region of a tessellation and how it is drawn with each effect
 * (geometry/a_region.py, voronoi_region.py, delaunay_region.py, quadtree_region.py).
 */
#ifndef STYLIZE_REGION_H
#define STYLIZE_REGION_H

#include <cairo.h>

#include "common.h"

/* Which tessellation made the region (some effects draw only quadtree regions). */
typedef enum {
    REGION_VORONOI,
    REGION_DELAUNAY,
    REGION_QUADTREE
} RegionKind;

/* One region: a polygon with its base colour. */
typedef struct {
    RegionKind kind;
    Point *vertices;     /* owned */
    int n;
    Color color;         /* base colour */
    Point generator;     /* Voronoi regions only */
} Region;

/* Growable array of regions; it owns the regions and their vertex arrays. */
typedef struct {
    Region *items;       /* owned */
    size_t len, cap;
} RegionVec;

/* Makes an empty array (allocates nothing). */
void rv_init(RegionVec *rv);
/* Appends a region; the n vertices are copied. */
void rv_push(RegionVec *rv, RegionKind kind, const Point *vertices, int n, Color color, Point generator);
/* Releases all regions and their vertices and leaves the array empty, ready for reuse. */
void rv_free(RegionVec *rv);

/* Effect BASIC (draw_basic): the polygon filled with its colour, 1 px border in the same colour. */
void region_draw_basic(const Region *r, cairo_t *cr);
/* Effects GRID_ONE_COLOR / GRID_COLORFUL (draw_grid): the polygon with a border of border_width, in
 * border_color, or (colorful) in the complementary colour of the region. */
void region_draw_grid(const Region *r, cairo_t *cr, double border_width, Color border_color, bool colorful);
/* Effect GRADIENTS (draw_gradients): the polygon split in two, filled with a linear gradient between the most
 * common colours of the parts in `image`; plain fill if it cannot be split. Uses the random generator. */
void region_draw_gradients(const Region *r, cairo_t *cr, const Image *image);
/* Effect PAPER (draw_paper): the polygon in a lighter, yellowish colour (the texture is drawn afterwards). */
void region_draw_paper(const Region *r, cairo_t *cr);
/* Effect MULTIPLE_SHAPES (draw_multiple_shapes): a random shape (rectangle, oval, triangle, rhombus) inside
 * the region. Quadtree regions only, nothing for the others; a quadtree region needs r->n >= 2.
 * Uses the random generator. */
void region_draw_multiple_shapes(const Region *r, cairo_t *cr);
/* Effect RECTANGLE_WITH_OVAL (draw_rectangle_with_oval): the rectangle in its most common colour in `image`
 * with an oval in the second most common one. Quadtree regions only, nothing for the others. */
void region_draw_rectangle_with_oval(const Region *r, cairo_t *cr, const Image *image);

#endif
