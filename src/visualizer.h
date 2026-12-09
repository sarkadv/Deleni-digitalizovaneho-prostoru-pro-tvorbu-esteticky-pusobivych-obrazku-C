/*
 * Drawing all regions with the chosen effect (visualizer.py).
 */
#ifndef STYLIZE_VISUALIZER_H
#define STYLIZE_VISUALIZER_H

#include "common.h"
#include "enums.h"
#include "region.h"

/* Draws the regions on a transparent ARGB32 cairo surface of the image's size and writes its pixels to
 * `rgba` (width * height * 4 bytes) in the order the Python program saves them: the bytes of cairo's
 * premultiplied B, G, R, A read as R, G, B, A channels - i.e. premultiplied RGBA, not un-premultiplied.
 * Returns false (rgba untouched) if cairo cannot create the surface: a side over 32767 px, or out of memory. */
bool create_image(const Image *image, const RegionVec *regions, EffectType effect, uint8_t *rgba);

#endif
