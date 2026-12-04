/*
 * Polygon operations the Python program does with the Shapely library:
 *   crop_polygon_by_bounds  - make_valid(polygon) intersected with the bounds, largest part kept
 *   split_polygon           - polygon minus the dividing line buffered by 1 (LineString.buffer(1))
 *
 * Both use one planar-overlay routine: all edges are split at their intersections, an edge piece is kept
 * when the area on its left and the area on its right are classified differently (inside / outside the
 * result), and the kept pieces are joined into rings. A self-intersecting polygon is read with the even-odd
 * rule, which is what Shapely's make_valid produces (a bow-tie becomes two triangles, zero-width spikes
 * disappear).
 */
#ifndef STYLIZE_POLYGON_OPS_H
#define STYLIZE_POLYGON_OPS_H

#include "common.h"

/* crop_polygon_by_bounds(bounds, vertices). The result is the exterior ring of the largest-area part of the
 * intersection, closed (first vertex repeated at the end), or empty if the intersection has no area.
 * If the bounds are not a valid polygon, the vertices are returned unchanged. */
void crop_polygon_by_bounds(const DPoint *bounds, size_t nb, const DPoint *vertices, size_t nv, DPointVec *out);

/* split_polygon(vertices): the polygon split into parts by the line from the centre of its longest side to
 * the centre of the side farthest from it (a 2-pixel-wide strip around the line is cut out).
 * Returns the number of parts (>= 2) with their vertices (rounded, not closed) in parts[i] / counts[i];
 * returns 1 with a copy of the input if the polygon was not split. Free with split_polygon_free. */
int split_polygon(const Point *vertices, int n, Point ***parts, int **counts);
void split_polygon_free(Point **parts, int *counts, int nparts);

#endif
