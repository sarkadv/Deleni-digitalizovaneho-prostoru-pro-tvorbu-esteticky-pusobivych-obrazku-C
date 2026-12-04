/*
 * Drawing primitives on a cairo context (util/image_drawer.py).
 */
#ifndef STYLIZE_IMAGE_DRAWER_H
#define STYLIZE_IMAGE_DRAWER_H

#include <cairo.h>

#include "common.h"

/* Filled polygon with a border; nothing for fewer than 3 vertices. */
void draw_polygon(cairo_t *cr, const Point *vertices, int n, Color color, Color border_color, double border_width);

/* Filled oval with a 1 px border; nothing if a radius is 0. */
void draw_oval(cairo_t *cr, Point center, double radius_x, double radius_y, Color color);

/* Polygon filled (and bordered) with a linear gradient from start (start_color) to end (end_color). */
void draw_polygon_with_gradient(cairo_t *cr, const Point *vertices, int n, Point start, Point end,
                                Color start_color, Color end_color);

/* Dark noise over the whole context (paper effect). */
void draw_paper_texture(cairo_t *cr, int width, int height);

#endif
