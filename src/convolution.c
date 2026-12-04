#include "convolution.h"

#include <stdlib.h>

/* kernel for the Gaussian blur */
const double GAUSSIAN_CONVOLUTION_MATRIX[9] = {1.0 / 16, 1.0 / 8, 1.0 / 16,
                                               1.0 / 8, 1.0 / 4, 1.0 / 8,
                                               1.0 / 16, 1.0 / 8, 1.0 / 16};

/* kernel of the Laplace operator */
const double LAPLACE_CONVOLUTION_MATRIX[9] = {0, 1, 0,
                                              1, -4, 1,
                                              0, 1, 0};

void convolute(const double *matrix, int rows, int cols, const double *kernel, double *result) {
    int result_height = rows - 2;
    int result_width = cols - 2;
    if (result_height <= 0 || result_width <= 0)
        return;

    for (int i = 1; i <= result_height; i++) {
        for (int j = 1; j <= result_width; j++) {
            double sum = 0;
            /* same summation order as the Python program */
            for (int ic = -1; ic <= 1; ic++)
                for (int jc = -1; jc <= 1; jc++)
                    sum += kernel[(ic + 1) * 3 + (jc + 1)] * matrix[(size_t) (i + ic) * cols + (j + jc)];
            result[(size_t) (i - 1) * result_width + (j - 1)] = sum;
        }
    }
}

void create_convolution_padding(const double *matrix, int rows, int cols, double *padded) {
    int pw = cols + 2;
    for (size_t k = 0; k < (size_t) (rows + 2) * pw; k++)
        padded[k] = 0;

    for (int i = 0; i < rows; i++) {
        for (int j = 0; j < cols; j++) {
            double v = matrix[(size_t) i * cols + j];
            padded[(size_t) (i + 1) * pw + j + 1] = v;
            if (j == 0)                 /* leftmost pixel */
                padded[(size_t) (i + 1) * pw + j] = v;
            if (j == cols - 1)          /* rightmost pixel (in a one-column matrix also the leftmost) */
                padded[(size_t) (i + 1) * pw + j + 2] = v;
        }
    }
    /* first row copied above, last row copied below */
    for (int j = 0; j < pw; j++)
        padded[j] = padded[(size_t) pw + j];
    for (int j = 0; j < pw; j++)
        padded[(size_t) (rows + 1) * pw + j] = padded[(size_t) rows * pw + j];
}

void separate_color_channels(const Image *image, double *r, double *g, double *b) {
    size_t n = (size_t) image->width * image->height;
    double *cr = xmalloc(n * sizeof(double));
    double *cg = xmalloc(n * sizeof(double));
    double *cb = xmalloc(n * sizeof(double));
    for (size_t k = 0; k < n; k++) {
        cr[k] = image->rgb[3 * k];
        cg[k] = image->rgb[3 * k + 1];
        cb[k] = image->rgb[3 * k + 2];
    }
    create_convolution_padding(cr, image->height, image->width, r);
    create_convolution_padding(cg, image->height, image->width, g);
    create_convolution_padding(cb, image->height, image->width, b);
    free(cr);
    free(cg);
    free(cb);
}
