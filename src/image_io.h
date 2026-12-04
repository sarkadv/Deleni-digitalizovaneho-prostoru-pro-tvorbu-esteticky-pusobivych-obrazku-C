/*
 * Reading input pictures and saving the generated picture
 * (Python: Image.open + ImageOps.exif_transpose + convert("RGB"); Image.save(path, "PNG")).
 */
#ifndef STYLIZE_IMAGE_IO_H
#define STYLIZE_IMAGE_IO_H

#include <stdint.h>

enum {
    IMAGE_OK = 0,
    IMAGE_ERR_OPEN = 1,      /* the file cannot be opened */
    IMAGE_ERR_FORMAT = 2,    /* not a JPEG or PNG file, or the file is damaged */
    IMAGE_ERR_WRITE = 3      /* the file cannot be written */
};

/* Loads a JPEG or PNG file as RGB (EXIF orientation of JPEG files applied).
 * On success *rgb is a malloc'ed buffer of width * height * 3 bytes. */
int image_load_rgb(const char *path, int *width, int *height, uint8_t **rgb);

/* Saves width * height RGBA pixels (4 bytes each, row-major) as an 8-bit RGBA PNG. */
int image_save_png_rgba(const char *path, const uint8_t *rgba, int width, int height);

#endif
