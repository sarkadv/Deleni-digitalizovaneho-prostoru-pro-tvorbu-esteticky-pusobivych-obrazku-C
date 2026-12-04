/*
 * The flat C interface (include/stylize.h): converts plain arrays to the library's types and back.
 */
#include "stylize.h"

#include <stdlib.h>
#include <string.h>

#include "color_utils.h"
#include "common.h"
#include "convolution.h"
#include "distributions.h"
#include "enums.h"
#include "file_writer.h"
#include "geometry_utils.h"
#include "image_io.h"
#include "polygon_ops.h"
#include "rng.h"
#include "tessellations.h"
#include "visualizer.h"

static Image make_image(const uint8_t *rgb, int width, int height) {
    Image img = {width, height, rgb};
    return img;
}

static Color to_color(const double *c) {
    Color col = {c[0], c[1], c[2]};
    return col;
}

static void from_color(Color c, double *out) {
    out[0] = c.r;
    out[1] = c.g;
    out[2] = c.b;
}

/* int pairs are laid out exactly like Point */
static const Point *as_points(const int *xy) {
    return (const Point *) xy;
}

static const DPoint *as_dpoints(const double *xy) {
    return (const DPoint *) xy;
}

static int return_points(const Point *pts, size_t n, int **out) {
    *out = xmalloc(sizeof(int) * 2 * (n ? n : 1));
    if (n)
        memcpy(*out, pts, sizeof(Point) * n);
    return (int) n;
}

/* ---- program level -------------------------------------------------------------------------------------- */

void st_seed(uint64_t seed) {
    rng_seed(seed);
}

void st_free(void *ptr) {
    free(ptr);
}

int st_enum_count(int kind) {
    return enum_count((EnumKind) kind);
}

const char *st_enum_name(int kind, int index) {
    return enum_name((EnumKind) kind, index);
}

const char *st_enum_label(int kind, int index) {
    return enum_label((EnumKind) kind, index);
}

int st_load_image(const char *path, int *width, int *height, uint8_t **rgb) {
    return image_load_rgb(path, width, height, rgb);
}

int st_save_png(const char *path, const uint8_t *rgba, int width, int height) {
    return image_save_png_rgba(path, rgba, width, height);
}

/* ---- convolution ---------------------------------------------------------------------------------------- */

void st_convolute(const double *matrix, int rows, int cols, const double *kernel3x3, double *out) {
    convolute(matrix, rows, cols, kernel3x3, out);
}

void st_create_convolution_padding(const double *matrix, int rows, int cols, double *out) {
    create_convolution_padding(matrix, rows, cols, out);
}

void st_separate_color_channels(const uint8_t *rgb, int width, int height, double *r, double *g, double *b) {
    Image img = make_image(rgb, width, height);
    separate_color_channels(&img, r, g, b);
}

void st_convolution_kernel(int which, double *out9) {
    memcpy(out9, which == ST_KERNEL_GAUSSIAN ? GAUSSIAN_CONVOLUTION_MATRIX : LAPLACE_CONVOLUTION_MATRIX,
           9 * sizeof(double));
}

/* ---- colour --------------------------------------------------------------------------------------------- */

void st_color_int_to_float(const int *channels, int n, double *out) {
    for (int i = 0; i < n; i++)
        out[i] = channels[i] / 255.0;
}

void st_find_complementary_color(const double *color, double *out) {
    from_color(find_complementary_color(to_color(color)), out);
}

void st_get_point_color(const uint8_t *rgb, int width, int height, int x, int y, double *out) {
    Image img = make_image(rgb, width, height);
    Point p = {x, y};
    from_color(get_point_color(&img, p), out);
}

void st_find_image_mode_color(const uint8_t *rgb, int width, int height, double *out) {
    Image img = make_image(rgb, width, height);
    from_color(find_image_mode_color(&img), out);
}

void st_find_points_average_color(const uint8_t *rgb, int width, int height, const int *points, int n,
                                  double *out) {
    Image img = make_image(rgb, width, height);
    from_color(find_points_average_color(&img, as_points(points), (size_t) n), out);
}

int st_find_points_most_common_colors(const uint8_t *rgb, int width, int height, const int *points, int n,
                                      int count, double *out) {
    Image img = make_image(rgb, width, height);
    int cap = count > 1 ? count : 1;
    Color *colors = xmalloc(sizeof(Color) * (size_t) cap);
    int written = find_points_most_common_colors(&img, as_points(points), (size_t) n, count, colors);
    for (int i = 0; i < written; i++)
        from_color(colors[i], out + 3 * i);
    free(colors);
    return written;
}

void st_get_rectangle_average_color(const int *vertices, int n, const uint8_t *rgb, int width, int height,
                                    double *out) {
    Image img = make_image(rgb, width, height);
    from_color(get_rectangle_average_color(as_points(vertices), n, &img), out);
}

double st_get_rectangle_color_standard_deviation(const int *vertices, int n, const uint8_t *rgb, int width,
                                                 int height, const double *average) {
    Image img = make_image(rgb, width, height);
    return get_rectangle_color_standard_deviation(as_points(vertices), n, &img, to_color(average));
}

double st_get_colors_difference(const double *color1, const double *color2) {
    return get_colors_difference(to_color(color1), to_color(color2));
}

double st_get_colors_ratio(const uint8_t *rgb, int width, int height, const int *points, int n,
                           const double *color1, const double *color2) {
    Image img = make_image(rgb, width, height);
    return get_colors_ratio(&img, as_points(points), (size_t) n, to_color(color1), to_color(color2));
}

/* ---- geometry ------------------------------------------------------------------------------------------- */

int st_is_point_in_image(int width, int height, int x, int y) {
    Image img = make_image(NULL, width, height);
    Point p = {x, y};
    return is_point_in_image(&img, p);
}

void st_find_rectangle_points(const int *vertices, int n, int **xs, int *nx, int **ys, int *ny) {
    int min_x, max_x, min_y, max_y;
    find_rectangle_bounds(as_points(vertices), n, &min_x, &max_x, &min_y, &max_y);
    *nx = max_x > min_x ? max_x - min_x : 0;
    *ny = max_y > min_y ? max_y - min_y : 0;
    *xs = xmalloc(sizeof(int) * (size_t) (*nx ? *nx : 1));
    *ys = xmalloc(sizeof(int) * (size_t) (*ny ? *ny : 1));
    for (int i = 0; i < *nx; i++)
        (*xs)[i] = min_x + i;
    for (int i = 0; i < *ny; i++)
        (*ys)[i] = min_y + i;
}

int st_find_points_in_polygon(const int *vertices, int n, int limit, const uint8_t *rgb, int width, int height,
                              int **out) {
    Image img = make_image(rgb, width, height);
    PointVec pts;
    pv_init(&pts);
    find_points_in_polygon(as_points(vertices), n, limit, &img, &pts);
    int count = return_points(pts.data, pts.len, out);
    pv_free(&pts);
    return count;
}

int st_crop_polygon_by_bounds(const double *bounds, int nb, const double *vertices, int nv, double **out) {
    DPointVec res;
    dpv_init(&res);
    crop_polygon_by_bounds(as_dpoints(bounds), (size_t) nb, as_dpoints(vertices), (size_t) nv, &res);
    *out = xmalloc(sizeof(double) * 2 * (res.len ? res.len : 1));
    if (res.len)
        memcpy(*out, res.data, sizeof(DPoint) * res.len);
    int count = (int) res.len;
    dpv_free(&res);
    return count;
}

double st_polygon_area(const double *points, int n) {
    return polygon_area(as_dpoints(points), (size_t) n);
}

int st_random_point_in_polygon(const double *vertices, int n, int has_excluded, int excluded_x, int excluded_y,
                               int *x, int *y) {
    Point excluded = {excluded_x, excluded_y}, p;
    if (!random_point_in_polygon(as_dpoints(vertices), (size_t) n, has_excluded ? &excluded : NULL, &p))
        return 0;
    *x = p.x;
    *y = p.y;
    return 1;
}

void st_find_polygon_centroid(const int *vertices, int n, int *x, int *y) {
    Point c = find_polygon_centroid(as_points(vertices), n);
    *x = c.x;
    *y = c.y;
}

int st_find_polygon_longest_side(const int *vertices, int n) {
    return find_polygon_longest_side(as_points(vertices), n);
}

int st_split_polygon(const int *vertices, int n, int **coords, int **counts) {
    Point **parts;
    int *pc;
    int np = split_polygon(as_points(vertices), n, &parts, &pc);
    size_t total = 0;
    for (int i = 0; i < np; i++)
        total += (size_t) pc[i];
    *coords = xmalloc(sizeof(int) * 2 * (total ? total : 1));
    *counts = xmalloc(sizeof(int) * (size_t) (np ? np : 1));
    size_t pos = 0;
    for (int i = 0; i < np; i++) {
        memcpy(*coords + 2 * pos, parts[i], sizeof(Point) * (size_t) pc[i]);
        pos += (size_t) pc[i];
        (*counts)[i] = pc[i];
    }
    split_polygon_free(parts, pc, np);
    return np;
}

int st_remove_similar_points(const int *points, int n, int min_distance, int **out) {
    PointVec res;
    pv_init(&res);
    remove_similar_points(as_points(points), (size_t) n, min_distance, &res);
    int count = return_points(res.data, res.len, out);
    pv_free(&res);
    return count;
}

double st_euclidean_distance(int x1, int y1, int x2, int y2) {
    Point a = {x1, y1}, b = {x2, y2};
    return euclidean_distance(a, b);
}

void st_line_center(int x1, int y1, int x2, int y2, int *x, int *y) {
    Point a = {x1, y1}, b = {x2, y2};
    Point c = line_center(a, b);
    *x = c.x;
    *y = c.y;
}

/* ---- pipeline ------------------------------------------------------------------------------------------- */

int st_generate_points(const uint8_t *rgb, int width, int height, int distribution, int x_min, int x_max,
                       int y_min, int y_max, int **out) {
    Image img = make_image(rgb, width, height);
    PointVec pts;
    pv_init(&pts);
    generate_points(&img, (DistributionType) distribution, x_min, x_max, y_min, y_max, &pts);
    int count = return_points(pts.data, pts.len, out);
    pv_free(&pts);
    return count;
}

st_regions *st_generate_regions(const int *points, int n, const uint8_t *rgb, int width, int height,
                                int tessellation) {
    Image img = make_image(rgb, width, height);
    RegionVec rv;
    rv_init(&rv);
    generate_regions(as_points(points), n, &img, (TessellationType) tessellation, &rv);

    st_regions *res = xmalloc(sizeof(st_regions));
    size_t m = rv.len ? rv.len : 1, total = 0;
    for (size_t i = 0; i < rv.len; i++)
        total += (size_t) rv.items[i].n;
    res->count = (int) rv.len;
    res->kinds = xmalloc(sizeof(int) * m);
    res->vertex_counts = xmalloc(sizeof(int) * m);
    res->vertices = xmalloc(sizeof(int) * 2 * (total ? total : 1));
    res->colors = xmalloc(sizeof(double) * 3 * m);
    res->generators = xmalloc(sizeof(int) * 2 * m);
    size_t pos = 0;
    for (size_t i = 0; i < rv.len; i++) {
        const Region *r = &rv.items[i];
        res->kinds[i] = r->kind == REGION_VORONOI ? ST_REGION_VORONOI
                        : r->kind == REGION_DELAUNAY ? ST_REGION_DELAUNAY : ST_REGION_QUADTREE;
        res->vertex_counts[i] = r->n;
        memcpy(res->vertices + 2 * pos, r->vertices, sizeof(Point) * (size_t) r->n);
        pos += (size_t) r->n;
        from_color(r->color, res->colors + 3 * i);
        res->generators[2 * i] = r->generator.x;
        res->generators[2 * i + 1] = r->generator.y;
    }
    rv_free(&rv);
    return res;
}

void st_regions_free(st_regions *regions) {
    if (!regions)
        return;
    free(regions->kinds);
    free(regions->vertex_counts);
    free(regions->vertices);
    free(regions->colors);
    free(regions->generators);
    free(regions);
}

void st_create_image(const uint8_t *rgb, int width, int height, int count, const int *kinds,
                     const int *vertex_counts, const int *vertices, const double *colors, const int *generators,
                     int effect, uint8_t *rgba) {
    Image img = make_image(rgb, width, height);
    RegionVec rv;
    rv_init(&rv);
    size_t pos = 0;
    for (int i = 0; i < count; i++) {
        RegionKind kind = kinds[i] == ST_REGION_VORONOI ? REGION_VORONOI
                          : kinds[i] == ST_REGION_DELAUNAY ? REGION_DELAUNAY : REGION_QUADTREE;
        Point generator = {generators[2 * i], generators[2 * i + 1]};
        rv_push(&rv, kind, as_points(vertices + 2 * pos), vertex_counts[i], to_color(colors + 3 * i), generator);
        pos += (size_t) vertex_counts[i];
    }
    create_image(&img, &rv, (EffectType) effect, rgba);
    rv_free(&rv);
}

int st_write_points_to_file(const int *points, int n, char *path, int path_size) {
    return write_points_to_file(as_points(points), (size_t) n, path, (size_t) path_size);
}
