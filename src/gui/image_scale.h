/*
 * Scaling the generated picture for the result window
 * (Python: PIL Image.resize((width, height), Image.LANCZOS) of an RGBA image).
 */
#ifndef STYLIZE_GUI_IMAGE_SCALE_H
#define STYLIZE_GUI_IMAGE_SCALE_H

#include <stdint.h>

/* Resizes in_w x in_h RGBA pixels to out_w x out_h with a Lanczos (a = 3) filter, the way Pillow does:
 * colours premultiplied by alpha while filtering, separable passes (horizontal, then vertical), 8-bit
 * fixed-point weights. All sizes must be at least 1. Returns a malloc'ed buffer of out_w * out_h * 4 bytes,
 * NULL if out of memory or a size is below 1. */
uint8_t *scale_rgba_lanczos(const uint8_t *in, int in_w, int in_h, int out_w, int out_h);

#endif
