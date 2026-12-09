/*
 * Colour helpers (util/color_utils.py). Colours have channels 0-1.
 */
#ifndef STYLIZE_COLOR_UTILS_H
#define STYLIZE_COLOR_UTILS_H

#include "common.h"

/* Colour from channels 0-255 (each divided by 255). */
Color color_int_to_float(int r, int g, int b);

/* 1 - each channel. */
Color find_complementary_color(Color c);

/* Colour of the pixel, (0, 0, 0) outside the image. */
Color get_point_color(const Image *image, Point p);

/* Most frequent colour of the image; ties: the colour seen first in row-major order. */
Color find_image_mode_color(const Image *image);

/* Average colour of the points inside the image, divided by the number of ALL points (as the Python program). */
Color find_points_average_color(const Image *image, const Point *points, size_t n);

/* Up to `count` most common colours of the points inside the image, most common first, ties in the order the
 * colours were first seen (collections.Counter.most_common). Writes at least one colour ((0, 0, 0) if there
 * is none) to `out`, which must hold max(count, 1) colours. Returns the number of colours written. */
int find_points_most_common_colors(const Image *image, const Point *points, size_t n, int count, Color *out);

/* Average colour of the pixels of the rectangle given by n >= 1 vertices (x in [min_x, max_x),
 * y in [min_y, max_y)); the colour of vertices[0] if the rectangle has no pixels. */
Color get_rectangle_average_color(const Point *vertices, int n, const Image *image);

/* Sum of the sample standard deviations of the three channels of the rectangle's pixels around `average`;
 * 0 for at most one pixel. */
double get_rectangle_color_standard_deviation(const Point *vertices, int n, const Image *image, Color average);

/* Sum of the absolute differences of the three channels. */
double get_colors_difference(Color a, Color b);

/* (points closer to color2 + 1) / (points closer to color1 + 1); ties count for color2. */
double get_colors_ratio(const Image *image, const Point *points, size_t n, Color color1, Color color2);

#endif
