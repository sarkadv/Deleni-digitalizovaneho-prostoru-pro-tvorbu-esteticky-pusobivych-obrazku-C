/*
 * Basic types shared by the whole library: integer points, colours, images and growable arrays.
 */
#ifndef STYLIZE_COMMON_H
#define STYLIZE_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* math.pi (M_PI is not part of ISO C) */
#define PI 3.14159265358979323846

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
    Point *data;         /* owned */
    size_t len, cap;
} PointVec;

/* Makes an empty array (allocates nothing). */
void pv_init(PointVec *v);
/* Releases the array's memory and leaves it empty, ready for reuse. */
void pv_free(PointVec *v);
/* Appends one point, growing the array if needed. */
void pv_push(PointVec *v, Point p);
/* Makes room for at least `cap` points without changing the content. */
void pv_reserve(PointVec *v, size_t cap);
/* Appends a copy of the n points. */
void pv_append(PointVec *v, const Point *pts, size_t n);

/* Growable array of double points. */
typedef struct {
    DPoint *data;        /* owned */
    size_t len, cap;
} DPointVec;

/* Makes an empty array (allocates nothing). */
void dpv_init(DPointVec *v);
/* Releases the array's memory and leaves it empty, ready for reuse. */
void dpv_free(DPointVec *v);
/* Appends one point, growing the array if needed. */
void dpv_push(DPointVec *v, DPoint p);

/* malloc/calloc/realloc that abort on failure (the program cannot continue without memory). A size of 0 is
 * allowed: it allocates 1 byte, so the result is never NULL and can always be passed to free. */
void *xmalloc(size_t size);
void *xcalloc(size_t count, size_t size);
void *xrealloc(void *ptr, size_t size);

static inline bool point_eq(Point a, Point b) {
    return a.x == b.x && a.y == b.y;
}

/* v limited to [low, high] (low <= high). */
static inline int clamp_int(int v, int low, int high) {
    if (v < low)
        return low;
    if (v > high)
        return high;
    return v;
}

/* Python's round() for floats: round half to even (the default floating-point rounding mode). */
int py_round(double v);

/* Set of integer points (open addressing hash set), keeps no order. */
typedef struct {
    uint64_t *keys;     /* owned; packed points */
    uint8_t *used;      /* owned; 1 = slot occupied */
    size_t cap, len;
} PointSet;

/* Makes an empty set sized for about `expected` points (it grows when needed). Free with ps_free. */
void ps_init(PointSet *s, size_t expected);
/* Releases the set's memory; the set must be initialised again before reuse. */
void ps_free(PointSet *s);
/* Is the point in the set? */
bool ps_contains(const PointSet *s, Point p);
/* Inserts the point; returns true if it was not present before. */
bool ps_add(PointSet *s, Point p);

/* Removes duplicates, keeping the first occurrence of every point (order preserved). */
void pv_unique(PointVec *v);

#endif
