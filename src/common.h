/*
 * Basic types shared by the whole library: integer points, colours, images and growable arrays.
 */
#ifndef STYLIZE_COMMON_H
#define STYLIZE_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* Point2D of the Python program (integer coordinates). */
typedef struct {
    int x, y;
} Point;

/* Point with floating-point coordinates (polygon clipping, Voronoi vertices). */
typedef struct {
    double x, y;
} DPoint;

/* RGB colour with channels 0-1. */
typedef struct {
    double r, g, b;
} Color;

/* Input image: row-major RGB, 3 bytes per pixel. */
typedef struct {
    int width, height;
    const uint8_t *rgb;
} Image;

/* Growable array of points. */
typedef struct {
    Point *data;
    size_t len, cap;
} PointVec;

void pv_init(PointVec *v);
void pv_free(PointVec *v);
void pv_push(PointVec *v, Point p);
void pv_reserve(PointVec *v, size_t cap);
void pv_append(PointVec *v, const Point *pts, size_t n);

/* Growable array of double points. */
typedef struct {
    DPoint *data;
    size_t len, cap;
} DPointVec;

void dpv_init(DPointVec *v);
void dpv_free(DPointVec *v);
void dpv_push(DPointVec *v, DPoint p);

/* malloc/realloc that abort on failure (the program cannot continue without memory). */
void *xmalloc(size_t size);
void *xcalloc(size_t count, size_t size);
void *xrealloc(void *ptr, size_t size);

static inline bool point_eq(Point a, Point b) {
    return a.x == b.x && a.y == b.y;
}

/* Python's round() for floats: round half to even (the default floating-point rounding mode). */
int py_round(double v);

/* Set of integer points (open addressing hash set), keeps no order. */
typedef struct {
    uint64_t *keys;     /* packed points */
    uint8_t *used;      /* 1 = slot occupied */
    size_t cap, len;
} PointSet;

void ps_init(PointSet *s, size_t expected);
void ps_free(PointSet *s);
bool ps_contains(const PointSet *s, Point p);
/* Inserts the point; returns true if it was not present before. */
bool ps_add(PointSet *s, Point p);

/* Removes duplicates, keeping the first occurrence of every point (order preserved). */
void pv_unique(PointVec *v);

#endif
