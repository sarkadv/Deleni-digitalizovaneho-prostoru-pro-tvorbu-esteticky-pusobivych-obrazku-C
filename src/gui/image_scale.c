#include "image_scale.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Pillow (libImaging/Resample.c): fixed-point precision of the weights for 8-bit images */
#define PRECISION_BITS (32 - 8 - 2)
#define LANCZOS_SUPPORT 3.0
/* M_PI of Pillow's Resample.c (M_PI itself is not ISO C; the GUI does not include the library's common.h) */
#define PI 3.14159265358979323846

static double sinc(double x) {
    if (x == 0.0)
        return 1.0;
    x *= PI;
    return sin(x) / x;
}

static double lanczos(double x) {
    /* truncated sinc: -3 <= x < 3 */
    if (-LANCZOS_SUPPORT <= x && x < LANCZOS_SUPPORT)
        return sinc(x) * sinc(x / LANCZOS_SUPPORT);
    return 0.0;
}

/* Weights of each output pixel (precompute_coeffs + normalize_coeffs_8bpc in Pillow).
 * bounds[2 * i] = first input pixel, bounds[2 * i + 1] = number of input pixels; weights ksize per pixel. */
typedef struct {
    int ksize;
    int *bounds;
    int *weights;
} Coeffs;

/* Returns 0, or -1 for sizes below 1 or if out of memory. */
static int precompute(int in_size, int out_size, Coeffs *c) {
    if (in_size < 1 || out_size < 1)
        return -1;
    double scale = (double) in_size / out_size;
    double filterscale = scale < 1.0 ? 1.0 : scale;
    double support = LANCZOS_SUPPORT * filterscale;
    int ksize = (int) ceil(support) * 2 + 1;

    double *kk = malloc(sizeof(double) * (size_t) out_size * (size_t) ksize);
    c->bounds = malloc(sizeof(int) * 2 * (size_t) out_size);
    c->weights = malloc(sizeof(int) * (size_t) out_size * (size_t) ksize);
    c->ksize = ksize;
    if (!kk || !c->bounds || !c->weights) {
        free(kk);
        free(c->bounds);
        free(c->weights);
        return -1;
    }

    double ss = 1.0 / filterscale;
    for (int xx = 0; xx < out_size; xx++) {
        double center = (xx + 0.5) * scale;
        int xmin = (int) (center - support + 0.5);
        if (xmin < 0)
            xmin = 0;
        int xmax = (int) (center + support + 0.5);
        if (xmax > in_size)
            xmax = in_size;
        xmax -= xmin;
        double *k = kk + (size_t) xx * (size_t) ksize;
        double ww = 0.0;
        int x;
        for (x = 0; x < xmax; x++) {
            double w = lanczos((x + xmin - center + 0.5) * ss);
            k[x] = w;
            ww += w;
        }
        for (x = 0; x < xmax; x++)
            if (ww != 0.0)
                k[x] /= ww;
        for (; x < ksize; x++)
            k[x] = 0.0;
        c->bounds[2 * xx] = xmin;
        c->bounds[2 * xx + 1] = xmax;
    }
    for (size_t i = 0; i < (size_t) out_size * (size_t) ksize; i++) {
        double w = kk[i] * (1 << PRECISION_BITS);
        c->weights[i] = (int) (w < 0 ? w - 0.5 : w + 0.5);
    }
    free(kk);
    return 0;
}

static uint8_t clip8(int64_t v) {
    v >>= PRECISION_BITS;
    if (v < 0)
        return 0;
    if (v > 255)
        return 255;
    return (uint8_t) v;
}

/* One pass along x (horizontal) or y (vertical) of a 4-channel image. */
static void pass(const uint8_t *in, int in_w, uint8_t *out, int out_w, int out_h, const Coeffs *c, int horizontal) {
    for (int y = 0; y < out_h; y++) {
        for (int x = 0; x < out_w; x++) {
            int i = horizontal ? x : y;
            int first = c->bounds[2 * i];
            int n = c->bounds[2 * i + 1];
            const int *k = c->weights + (size_t) i * (size_t) c->ksize;
            for (int ch = 0; ch < 4; ch++) {
                int64_t acc = 1 << (PRECISION_BITS - 1);
                for (int j = 0; j < n; j++) {
                    const uint8_t *p = horizontal ? in + ((size_t) y * in_w + (size_t) (first + j)) * 4
                                                  : in + ((size_t) (first + j) * in_w + (size_t) x) * 4;
                    acc += (int64_t) p[ch] * k[j];
                }
                out[((size_t) y * out_w + (size_t) x) * 4 + ch] = clip8(acc);
            }
        }
    }
}

/* Pillow's MULDIV255: a * b / 255 rounded */
static uint8_t muldiv255(unsigned a, unsigned b) {
    unsigned tmp = a * b + 128;
    return (uint8_t) (((tmp >> 8) + tmp) >> 8);
}

uint8_t *scale_rgba_lanczos(const uint8_t *in, int in_w, int in_h, int out_w, int out_h) {
    size_t in_px = (size_t) in_w * (size_t) in_h;
    uint8_t *premul = malloc(in_px * 4);
    uint8_t *tmp = malloc((size_t) out_w * (size_t) in_h * 4);
    uint8_t *out = malloc((size_t) out_w * (size_t) out_h * 4);
    Coeffs cx = {0};
    Coeffs cy = {0};
    if (!premul || !tmp || !out || precompute(in_w, out_w, &cx) != 0) {
        free(premul);
        free(tmp);
        free(out);
        return NULL;
    }
    if (precompute(in_h, out_h, &cy) != 0) {
        free(cx.bounds);
        free(cx.weights);
        free(premul);
        free(tmp);
        free(out);
        return NULL;
    }

    /* RGBA -> RGBa (Image.convert("RGBa")) */
    for (size_t i = 0; i < in_px; i++) {
        unsigned a = in[4 * i + 3];
        for (int ch = 0; ch < 3; ch++)
            premul[4 * i + ch] = muldiv255(in[4 * i + ch], a);
        premul[4 * i + 3] = (uint8_t) a;
    }

    pass(premul, in_w, tmp, out_w, in_h, &cx, 1);
    pass(tmp, out_w, out, out_w, out_h, &cy, 0);

    /* RGBa -> RGBA (Image.convert("RGBA")) */
    for (size_t i = 0; i < (size_t) out_w * (size_t) out_h; i++) {
        unsigned a = out[4 * i + 3];
        if (a != 0 && a != 255)
            for (int ch = 0; ch < 3; ch++) {
                unsigned v = 255u * out[4 * i + ch] / a;
                out[4 * i + ch] = (uint8_t) (v > 255 ? 255 : v);
            }
    }

    free(cx.bounds);
    free(cx.weights);
    free(cy.bounds);
    free(cy.weights);
    free(premul);
    free(tmp);
    return out;
}
