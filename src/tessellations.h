/*
 * Space partitioning (tessellation_generator.py, tessellations/).
 */
#ifndef STYLIZE_TESSELLATIONS_H
#define STYLIZE_TESSELLATIONS_H

#include "common.h"
#include "enums.h"
#include "region.h"

/* TesellationGenerator(points, image, tessellation).generate_regions().
 * The quadtree takes the 4 corners NW, NE, SE, SW of the space to divide as `points`. */
void generate_regions(const Point *points, int n, const Image *image, TessellationType tessellation, RegionVec *out);

#endif
