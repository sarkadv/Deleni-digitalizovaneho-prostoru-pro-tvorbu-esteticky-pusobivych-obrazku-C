/*
 * Discrete convolution (util/convolution.py). Matrices are row-major arrays of doubles.
 */
#ifndef STYLIZE_CONVOLUTION_H
#define STYLIZE_CONVOLUTION_H

#include "common.h"

extern const double GAUSSIAN_CONVOLUTION_MATRIX[9];
extern const double LAPLACE_CONVOLUTION_MATRIX[9];

/* Convolution of a rows x cols matrix with a 3x3 kernel; the result has (rows - 2) x (cols - 2)
 * elements (none if rows or cols < 3). `result` must hold that many values. */
void convolute(const double *matrix, int rows, int cols, const double *kernel, double *result);

/* The matrix extended by a copy of its first/last row and first/last column;
 * `padded` must hold (rows + 2) * (cols + 2) values. */
void create_convolution_padding(const double *matrix, int rows, int cols, double *padded);

/* Padded colour channels of the image, each (height + 2) * (width + 2) values. */
void separate_color_channels(const Image *image, double *r, double *g, double *b);

#endif
