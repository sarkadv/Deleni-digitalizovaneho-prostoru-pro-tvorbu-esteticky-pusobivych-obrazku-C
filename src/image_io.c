#include "image_io.h"

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <jpeglib.h>
#include <png.h>

#include "common.h"

/* ---- EXIF orientation ------------------------------------------------------------------------------ */

static unsigned rd16(const uint8_t *p, int big_endian) {
    return big_endian ? (unsigned) (p[0] << 8 | p[1]) : (unsigned) (p[1] << 8 | p[0]);
}

static uint32_t rd32(const uint8_t *p, int big_endian) {
    return big_endian ? (uint32_t) p[0] << 24 | (uint32_t) p[1] << 16 | (uint32_t) p[2] << 8 | p[3]
                      : (uint32_t) p[3] << 24 | (uint32_t) p[2] << 16 | (uint32_t) p[1] << 8 | p[0];
}

/* Orientation tag (0x0112) of IFD0 in an APP1 "Exif\0\0" segment; 0 if missing. */
static int exif_orientation(const uint8_t *data, size_t len) {
    if (len < 6 + 8 || memcmp(data, "Exif\0\0", 6) != 0)
        return 0;
    const uint8_t *tiff = data + 6;
    size_t tlen = len - 6;
    int be;
    if (tiff[0] == 'I' && tiff[1] == 'I')
        be = 0;
    else if (tiff[0] == 'M' && tiff[1] == 'M')
        be = 1;
    else
        return 0;
    if (rd16(tiff + 2, be) != 42)
        return 0;
    uint32_t ifd = rd32(tiff + 4, be);
    if ((size_t) ifd + 2 > tlen)
        return 0;
    unsigned count = rd16(tiff + ifd, be);
    for (unsigned i = 0; i < count; i++) {
        size_t e = (size_t) ifd + 2 + (size_t) i * 12;
        if (e + 12 > tlen)
            return 0;
        if (rd16(tiff + e, be) == 0x0112) {
            unsigned type = rd16(tiff + e + 2, be);
            if (type == 3)                       /* SHORT */
                return (int) rd16(tiff + e + 8, be);
            if (type == 4)                       /* LONG */
                return (int) rd32(tiff + e + 8, be);
            return 0;
        }
    }
    return 0;
}

/* ImageOps.exif_transpose for an RGB buffer. Returns a new buffer (or the same one for orientation 1). */
static uint8_t *apply_orientation(uint8_t *src, int *width, int *height, int orientation) {
    int w = *width;
    int h = *height;
    if (orientation < 2 || orientation > 8)
        return src;
    int swap = orientation >= 5;
    int ow = swap ? h : w;
    int oh = swap ? w : h;
    uint8_t *dst = xmalloc((size_t) w * h * 3);
    for (int y = 0; y < oh; y++) {
        for (int x = 0; x < ow; x++) {
            int sx;
            int sy;
            switch (orientation) {
                case 2: sx = w - 1 - x; sy = y; break;              /* FLIP_LEFT_RIGHT */
                case 3: sx = w - 1 - x; sy = h - 1 - y; break;      /* ROTATE_180 */
                case 4: sx = x; sy = h - 1 - y; break;              /* FLIP_TOP_BOTTOM */
                case 5: sx = y; sy = x; break;                      /* TRANSPOSE */
                case 6: sx = y; sy = h - 1 - x; break;              /* ROTATE_270 (90 degrees clockwise) */
                case 7: sx = w - 1 - y; sy = h - 1 - x; break;      /* TRANSVERSE */
                default: sx = w - 1 - y; sy = x; break;             /* 8: ROTATE_90 (counter-clockwise) */
            }
            memcpy(dst + ((size_t) y * ow + x) * 3, src + ((size_t) sy * w + sx) * 3, 3);
        }
    }
    free(src);
    *width = ow;
    *height = oh;
    return dst;
}

/* ---- JPEG ------------------------------------------------------------------------------------------ */

typedef struct {
    struct jpeg_error_mgr pub;
    jmp_buf jump;
} JpegError;

static void jpeg_error_exit(j_common_ptr cinfo) {
    JpegError *err = (JpegError *) cinfo->err;
    longjmp(err->jump, 1);
}

static void jpeg_silent(j_common_ptr cinfo, int level) {
    (void) cinfo;
    (void) level;
}

static int load_jpeg(FILE *f, int *width, int *height, uint8_t **out) {
    struct jpeg_decompress_struct cinfo;
    JpegError jerr;
    uint8_t *volatile pixels = NULL;
    JSAMPLE *volatile row = NULL;

    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = jpeg_error_exit;
    jerr.pub.emit_message = jpeg_silent;
    if (setjmp(jerr.jump)) {
        jpeg_destroy_decompress(&cinfo);
        free(pixels);
        free(row);
        return IMAGE_ERR_FORMAT;
    }
    jpeg_create_decompress(&cinfo);
    jpeg_stdio_src(&cinfo, f);
    jpeg_save_markers(&cinfo, JPEG_APP0 + 1, 0xFFFF);
    jpeg_read_header(&cinfo, TRUE);

    /* Pillow: mode L for 1 component, RGB for 3, CMYK (Adobe-inverted) for 4; libjpeg defaults otherwise */
    int comps = cinfo.num_components;
    if (comps == 1)
        cinfo.out_color_space = JCS_GRAYSCALE;
    else if (comps == 4)
        cinfo.out_color_space = JCS_CMYK;
    else
        cinfo.out_color_space = JCS_RGB;

    int orientation = 0;
    for (jpeg_saved_marker_ptr m = cinfo.marker_list; m; m = m->next) {
        if (m->marker == JPEG_APP0 + 1 && m->data_length >= 6 && memcmp(m->data, "Exif\0\0", 6) == 0) {
            orientation = exif_orientation(m->data, m->data_length);
            break;  /* Pillow keeps the first Exif segment */
        }
    }

    jpeg_start_decompress(&cinfo);
    int w = (int) cinfo.output_width;
    int h = (int) cinfo.output_height;
    int nc = cinfo.output_components;
    pixels = xmalloc((size_t) w * h * 3);
    row = xmalloc((size_t) w * nc);
    while (cinfo.output_scanline < cinfo.output_height) {
        int y = (int) cinfo.output_scanline;
        JSAMPROW rp = row;
        jpeg_read_scanlines(&cinfo, &rp, 1);
        uint8_t *dst = pixels + (size_t) y * w * 3;
        for (int x = 0; x < w; x++) {
            if (nc == 1) {
                dst[3 * x] = row[x];
                dst[3 * x + 1] = row[x];
                dst[3 * x + 2] = row[x];
            } else if (nc == 3) {
                memcpy(dst + 3 * x, row + 3 * x, 3);
            } else {
                /* Pillow: CMYK;I raw mode (inverted), then cmyk2rgb */
                int c = 255 - row[4 * x];
                int m = 255 - row[4 * x + 1];
                int ye = 255 - row[4 * x + 2];
                int k = 255 - row[4 * x + 3];
                int nk = 255 - k;
                int v[3] = {c, m, ye};
                for (int i = 0; i < 3; i++) {
                    int tmp = v[i] * nk + 128;
                    int r = nk - (((tmp >> 8) + tmp) >> 8);
                    dst[3 * x + i] = (uint8_t) clamp_int(r, 0, 255);
                }
            }
        }
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    free(row);

    uint8_t *result = apply_orientation(pixels, &w, &h, orientation);
    *width = w;
    *height = h;
    *out = result;
    return IMAGE_OK;
}

/* ---- PNG ------------------------------------------------------------------------------------------- */

static void png_error_fn(png_structp png, png_const_charp msg) {
    (void) msg;
    longjmp(png_jmpbuf(png), 1);
}

static void png_warning_fn(png_structp png, png_const_charp msg) {
    (void) png;
    (void) msg;
}

static int load_png(FILE *f, int *width, int *height, uint8_t **out) {
    png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, png_error_fn, png_warning_fn);
    if (!png)
        return IMAGE_ERR_FORMAT;
    png_infop info = png_create_info_struct(png);
    uint8_t *volatile pixels = NULL;
    png_bytep *volatile rows = NULL;
    if (!info || setjmp(png_jmpbuf(png))) {
        png_destroy_read_struct(&png, &info, NULL);
        free(pixels);
        free(rows);
        return IMAGE_ERR_FORMAT;
    }
    png_init_io(png, f);
    png_read_info(png, info);
    int color_type = png_get_color_type(png, info);
    int bit_depth = png_get_bit_depth(png, info);
    /* convert("RGB"): palette expanded, grey replicated, alpha dropped, 16-bit reduced to 8-bit */
    if (color_type == PNG_COLOR_TYPE_PALETTE)
        png_set_palette_to_rgb(png);
    if (color_type == PNG_COLOR_TYPE_GRAY && bit_depth < 8)
        png_set_expand_gray_1_2_4_to_8(png);
    if (bit_depth == 16)
        png_set_strip_16(png);
    if (color_type == PNG_COLOR_TYPE_GRAY || color_type == PNG_COLOR_TYPE_GRAY_ALPHA)
        png_set_gray_to_rgb(png);
    /* palette expansion also turns a tRNS chunk into an alpha channel, so drop that too */
    if ((color_type & PNG_COLOR_MASK_ALPHA) ||
        (color_type == PNG_COLOR_TYPE_PALETTE && png_get_valid(png, info, PNG_INFO_tRNS)))
        png_set_strip_alpha(png);
    png_set_interlace_handling(png);
    png_read_update_info(png, info);

    int w = (int) png_get_image_width(png, info);
    int h = (int) png_get_image_height(png, info);
    if (png_get_rowbytes(png, info) != (size_t) w * 3)
        png_error(png, "unexpected row size");
    pixels = xmalloc((size_t) w * h * 3);
    rows = xmalloc(sizeof(png_bytep) * (size_t) h);
    for (int y = 0; y < h; y++)
        rows[y] = pixels + (size_t) y * w * 3;
    png_read_image(png, rows);
    png_read_end(png, NULL);
    png_destroy_read_struct(&png, &info, NULL);
    free(rows);
    *width = w;
    *height = h;
    *out = pixels;
    return IMAGE_OK;
}

int image_load_rgb(const char *path, int *width, int *height, uint8_t **rgb) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return IMAGE_ERR_OPEN;
    uint8_t magic[8] = {0};
    size_t n = fread(magic, 1, sizeof magic, f);
    rewind(f);
    int res;
    if (n >= 3 && magic[0] == 0xFF && magic[1] == 0xD8 && magic[2] == 0xFF)
        res = load_jpeg(f, width, height, rgb);
    else if (n == 8 && png_sig_cmp(magic, 0, 8) == 0)
        res = load_png(f, width, height, rgb);
    else
        res = IMAGE_ERR_FORMAT;
    fclose(f);
    return res;
}

int image_save_png_rgba(const char *path, const uint8_t *rgba, int width, int height) {
    FILE *f = fopen(path, "wb");
    if (!f)
        return IMAGE_ERR_WRITE;
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, png_error_fn, png_warning_fn);
    png_infop info = png ? png_create_info_struct(png) : NULL;
    if (!png || !info || setjmp(png_jmpbuf(png))) {
        png_destroy_write_struct(&png, &info);
        fclose(f);
        return IMAGE_ERR_WRITE;
    }
    png_init_io(png, f);
    png_set_IHDR(png, info, (png_uint_32) width, (png_uint_32) height, 8, PNG_COLOR_TYPE_RGB_ALPHA,
                 PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);
    for (int y = 0; y < height; y++)
        png_write_row(png, (png_const_bytep) (rgba + (size_t) y * width * 4));
    png_write_end(png, NULL);
    png_destroy_write_struct(&png, &info);
    if (fclose(f) != 0)
        return IMAGE_ERR_WRITE;
    return IMAGE_OK;
}
