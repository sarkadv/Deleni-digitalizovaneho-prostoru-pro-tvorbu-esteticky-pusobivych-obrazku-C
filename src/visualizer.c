#include "visualizer.h"

#include <cairo.h>
#include <string.h>

#include "color_utils.h"
#include "image_drawer.h"

#define BORDER_DIVISOR 500    /* border width = image width / BORDER_DIVISOR */

bool create_image(const Image *image, const RegionVec *regions, EffectType effect, uint8_t *rgba) {
    int w = image->width;
    int h = image->height;
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(surface);
        return false;
    }
    cairo_t *cr = cairo_create(surface);

    switch (effect) {
        case EFFECT_BASIC:
            for (size_t i = 0; i < regions->len; i++)
                region_draw_basic(&regions->items[i], cr);
            break;
        case EFFECT_GRID_ONE_COLOR: {
            double border_width = (double) w / BORDER_DIVISOR;
            Color border = find_complementary_color(find_image_mode_color(image));
            for (size_t i = 0; i < regions->len; i++)
                region_draw_grid(&regions->items[i], cr, border_width, border, false);
            break;
        }
        case EFFECT_GRID_COLORFUL: {
            double border_width = py_round((double) w / BORDER_DIVISOR);
            Color black = {0, 0, 0};
            for (size_t i = 0; i < regions->len; i++)
                region_draw_grid(&regions->items[i], cr, border_width, black, true);
            break;
        }
        case EFFECT_MULTIPLE_SHAPES:
            for (size_t i = 0; i < regions->len; i++)
                region_draw_multiple_shapes(&regions->items[i], cr);
            break;
        case EFFECT_RECTANGLE_WITH_OVAL:
            for (size_t i = 0; i < regions->len; i++)
                region_draw_rectangle_with_oval(&regions->items[i], cr, image);
            break;
        case EFFECT_GRADIENTS:
            for (size_t i = 0; i < regions->len; i++)
                region_draw_gradients(&regions->items[i], cr, image);
            break;
        case EFFECT_PAPER:
            for (size_t i = 0; i < regions->len; i++)
                region_draw_paper(&regions->items[i], cr);
            draw_paper_texture(cr, w, h);
            break;
        default:
            break;
    }

    cairo_destroy(cr);
    cairo_surface_flush(surface);
    const uint8_t *data = cairo_image_surface_get_data(surface);
    int stride = cairo_image_surface_get_stride(surface);
    for (int y = 0; y < h; y++) {
        const uint32_t *row = (const uint32_t *) (data + (size_t) y * stride);
        uint8_t *out = rgba + (size_t) y * w * 4;
        for (int x = 0; x < w; x++) {
            uint32_t px = row[x];     /* native-endian premultiplied ARGB */
            out[4 * x] = (uint8_t) (px >> 16);
            out[4 * x + 1] = (uint8_t) (px >> 8);
            out[4 * x + 2] = (uint8_t) px;
            out[4 * x + 3] = (uint8_t) (px >> 24);
        }
    }
    cairo_surface_destroy(surface);
    return true;
}
