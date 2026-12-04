/*
 * Initial point sets of the tessellations (point_generator.py, distributions/).
 */
#ifndef STYLIZE_DISTRIBUTIONS_H
#define STYLIZE_DISTRIBUTIONS_H

#include "common.h"
#include "enums.h"

/* PointGenerator(image, distribution, x_min, x_max, y_min, y_max).generate_points() */
void generate_points(const Image *image, DistributionType distribution, int x_min, int x_max, int y_min, int y_max,
                     PointVec *out);

/* Number of points of the uniform, normal and Mitchell distributions: round(log((w*h*100000)^2, 1.05)) * 2 */
int distribution_point_count(int width, int height);

#endif
