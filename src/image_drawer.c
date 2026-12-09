#include "image_drawer.h"

#include <math.h>
#include <stdlib.h>

#include "convolution.h"
#include "rng.h"

/* range of the random darkness of one paper particle (image_drawer.py: random.uniform(0.05, 0.1)) */
#define MIN_NOISE_INTENSITY 0.05
#define MAX_NOISE_INTENSITY 0.1

void draw_polygon(cairo_t *cr, const Point *v, int n, Color color, Color border_color, double border_width) {
    if (n < 3)
        return;     /* not a polygon */

    cairo_set_source_rgb(cr, color.r, color.g, color.b);
    cairo_move_to(cr, v[0].x, v[0].y);
    for (int i = 1; i < n; i++)
        cairo_line_to(cr, v[i].x, v[i].y);
    cairo_close_path(cr);
    cairo_fill_preserve(cr);

    cairo_set_source_rgb(cr, border_color.r, border_color.g, border_color.b);
    cairo_set_line_width(cr, border_width);
    cairo_stroke(cr);
}

void draw_oval(cairo_t *cr, Point center, double radius_x, double radius_y, Color color) {
    if (radius_x == 0 || radius_y == 0)
        return;     /* oval without area (e.g. a region of zero width or height) */

    cairo_save(cr);
    cairo_translate(cr, center.x, center.y);
    cairo_scale(cr, 1, radius_y / radius_x);
    cairo_arc(cr, 0, 0, radius_x, 0, 2 * PI);
    cairo_restore(cr);

    cairo_set_source_rgb(cr, color.r, color.g, color.b);
    cairo_fill_preserve(cr);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
}

void draw_polygon_with_gradient(cairo_t *cr, const Point *v, int n, Point start, Point end,
                                Color start_color, Color end_color) {
    if (n < 3)
        return;

    cairo_pattern_t *gradient = cairo_pattern_create_linear(start.x, start.y, end.x, end.y);
    cairo_pattern_add_color_stop_rgb(gradient, 0, start_color.r, start_color.g, start_color.b);
    cairo_pattern_add_color_stop_rgb(gradient, 1, end_color.r, end_color.g, end_color.b);

    cairo_set_source(cr, gradient);
    cairo_move_to(cr, v[0].x, v[0].y);
    for (int i = 1; i < n; i++)
        cairo_line_to(cr, v[i].x, v[i].y);
    cairo_close_path(cr);
    cairo_fill_preserve(cr);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    cairo_pattern_destroy(gradient);
}

void draw_paper_texture(cairo_t *cr, int width, int height) {
    /* particle size from the image size (at least 1 px, also for images under 100 pixels) */
    int size = (int) (log((double) width * height) / log(100.0));
    if (size < 1)
        size = 1;
    int particles_x = width / size;
    int particles_y = height / size;
    if (particles_x == 0 || particles_y == 0)
        return;     /* the image is narrower than one particle */

    size_t n = (size_t) particles_x * particles_y;
    double *noise = xmalloc(n * sizeof(double));
    double *padded = xmalloc((size_t) (particles_x + 2) * (particles_y + 2) * sizeof(double));
    double *blurred = xmalloc(n * sizeof(double));
    /* random intensity of every particle, row by row */
    for (size_t k = 0; k < n; k++)
        noise[k] = rng_uniform(MIN_NOISE_INTENSITY, MAX_NOISE_INTENSITY);
    /* Gaussian blur of the intensity */
    create_convolution_padding(noise, particles_y, particles_x, padded);
    convolute(padded, particles_y + 2, particles_x + 2, GAUSSIAN_CONVOLUTION_MATRIX, blurred);

    for (int i = 0; i < particles_y; i++) {
        for (int j = 0; j < particles_x; j++) {
            size_t k = (size_t) i * particles_x + j;
            double alpha = noise[k] + blurred[k];
            cairo_set_source_rgba(cr, 0, 0, 0, alpha);
            cairo_rectangle(cr, (double) j * size, (double) i * size, size, size);
            cairo_fill(cr);
        }
    }
    free(noise);
    free(padded);
    free(blurred);
}
