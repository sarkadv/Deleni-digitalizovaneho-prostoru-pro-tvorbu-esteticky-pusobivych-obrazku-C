/*
 * The flat C interface (include/stylize.h): checks the arguments, converts plain arrays to the library's
 * types and back.
 */
#include "stylize.h"

#include <math.h>
#include <stdbool.h>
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

/* The x, y pairs of the interface are read in place as Point / DPoint arrays. */
_Static_assert(sizeof(Point) == 2 * sizeof(int), "Point must be laid out as two ints");
_Static_assert(sizeof(DPoint) == 2 * sizeof(double), "DPoint must be laid out as two doubles");

/* image_io returns the interface's status codes unchanged */
_Static_assert((int) IMAGE_OK == (int) ST_OK && (int) IMAGE_ERR_OPEN == (int) ST_ERR_OPEN
               && (int) IMAGE_ERR_FORMAT == (int) ST_ERR_FORMAT && (int) IMAGE_ERR_WRITE == (int) ST_ERR_WRITE,
               "image_io status codes must match stylize.h");

/* ---- argument checks ------------------------------------------------------------------------------------ */

static bool valid_image(const uint8_t *rgb, int width, int height) {
    return rgb != NULL && width >= 0 && height >= 0;
}

/* n elements; the array may be NULL only if it is empty */
static bool valid_array(const void *array, int n) {
    return n >= 0 && (array != NULL || n == 0);
}

static bool valid_enum(int value, int count) {
    return value >= 0 && value < count;
}

/* ---- conversions ---------------------------------------------------------------------------------------- */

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

/* int pairs are laid out exactly like Point (checked above) */
static const Point *as_points(const int *xy) {
    return (const Point *) xy;
}

static const DPoint *as_dpoints(const double *xy) {
    return (const DPoint *) xy;
}

static int return_points(const Point *pts, size_t n, int **out) {
    *out = xmalloc(sizeof(int) * 2 * n);
    if (n)
        memcpy(*out, pts, sizeof(Point) * n);
    return (int) n;
}

static int to_st_region_kind(RegionKind kind) {
    switch (kind) {
        case REGION_VORONOI: return ST_REGION_VORONOI;
        case REGION_DELAUNAY: return ST_REGION_DELAUNAY;
        case REGION_QUADTREE: return ST_REGION_QUADTREE;
    }
    return ST_REGION_QUADTREE;
}

/* kind must be a valid ST_REGION_* value */
static RegionKind from_st_region_kind(int kind) {
    switch (kind) {
        case ST_REGION_VORONOI: return REGION_VORONOI;
        case ST_REGION_DELAUNAY: return REGION_DELAUNAY;
        default: return REGION_QUADTREE;
    }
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
    if (!path || !width || !height || !rgb)
        return ST_ERR_ARGUMENT;
    return image_load_rgb(path, width, height, rgb);
}

int st_save_png(const char *path, const uint8_t *rgba, int width, int height) {
    if (!path || !valid_image(rgba, width, height))
        return ST_ERR_ARGUMENT;
    return image_save_png_rgba(path, rgba, width, height);
}

/* ---- convolution ---------------------------------------------------------------------------------------- */

int st_convolute(const double *matrix, int rows, int cols, const double *kernel3x3, double *out) {
    if (!matrix || !kernel3x3 || !out || rows < 0 || cols < 0)
        return ST_ERR_ARGUMENT;
    convolute(matrix, rows, cols, kernel3x3, out);
    return ST_OK;
}

int st_create_convolution_padding(const double *matrix, int rows, int cols, double *out) {
    if (!matrix || !out || rows < 0 || cols < 0)
        return ST_ERR_ARGUMENT;
    create_convolution_padding(matrix, rows, cols, out);
    return ST_OK;
}

int st_separate_color_channels(const uint8_t *rgb, int width, int height, double *r, double *g, double *b) {
    if (!valid_image(rgb, width, height) || !r || !g || !b)
        return ST_ERR_ARGUMENT;
    Image img = make_image(rgb, width, height);
    separate_color_channels(&img, r, g, b);
    return ST_OK;
}

int st_convolution_kernel(int which, double *out9) {
    if (!out9)
        return ST_ERR_ARGUMENT;
    switch (which) {
        case ST_KERNEL_LAPLACE:
            memcpy(out9, LAPLACE_CONVOLUTION_MATRIX, sizeof LAPLACE_CONVOLUTION_MATRIX);
            return ST_OK;
        case ST_KERNEL_GAUSSIAN:
            memcpy(out9, GAUSSIAN_CONVOLUTION_MATRIX, sizeof GAUSSIAN_CONVOLUTION_MATRIX);
            return ST_OK;
        default:
            return ST_ERR_ARGUMENT;
    }
}

/* ---- colour --------------------------------------------------------------------------------------------- */

int st_color_int_to_float(const int *channels, int n, double *out) {
    if (!valid_array(channels, n) || !valid_array(out, n))
        return ST_ERR_ARGUMENT;
    for (int i = 0; i < n; i++)
        out[i] = channels[i] / 255.0;
    return ST_OK;
}

int st_find_complementary_color(const double *color, double *out) {
    if (!color || !out)
        return ST_ERR_ARGUMENT;
    from_color(find_complementary_color(to_color(color)), out);
    return ST_OK;
}

int st_get_point_color(const uint8_t *rgb, int width, int height, int x, int y, double *out) {
    if (!valid_image(rgb, width, height) || !out)
        return ST_ERR_ARGUMENT;
    Image img = make_image(rgb, width, height);
    Point p = {x, y};
    from_color(get_point_color(&img, p), out);
    return ST_OK;
}

int st_find_image_mode_color(const uint8_t *rgb, int width, int height, double *out) {
    if (!valid_image(rgb, width, height) || !out)
        return ST_ERR_ARGUMENT;
    Image img = make_image(rgb, width, height);
    from_color(find_image_mode_color(&img), out);
    return ST_OK;
}

int st_find_points_average_color(const uint8_t *rgb, int width, int height, const int *points, int n,
                                 double *out) {
    if (!valid_image(rgb, width, height) || !valid_array(points, n) || !out)
        return ST_ERR_ARGUMENT;
    Image img = make_image(rgb, width, height);
    from_color(find_points_average_color(&img, as_points(points), (size_t) n), out);
    return ST_OK;
}

int st_find_points_most_common_colors(const uint8_t *rgb, int width, int height, const int *points, int n,
                                      int count, double *out) {
    if (!valid_image(rgb, width, height) || !valid_array(points, n) || !out)
        return -1;
    Image img = make_image(rgb, width, height);
    int cap = count > 1 ? count : 1;
    Color *colors = xmalloc(sizeof(Color) * (size_t) cap);
    int written = find_points_most_common_colors(&img, as_points(points), (size_t) n, count, colors);
    for (int i = 0; i < written; i++)
        from_color(colors[i], out + 3 * i);
    free(colors);
    return written;
}

int st_get_rectangle_average_color(const int *vertices, int n, const uint8_t *rgb, int width, int height,
                                   double *out) {
    if (!valid_array(vertices, n) || n < 1 || !valid_image(rgb, width, height) || !out)
        return ST_ERR_ARGUMENT;
    Image img = make_image(rgb, width, height);
    from_color(get_rectangle_average_color(as_points(vertices), n, &img), out);
    return ST_OK;
}

double st_get_rectangle_color_standard_deviation(const int *vertices, int n, const uint8_t *rgb, int width,
                                                 int height, const double *average) {
    if (!valid_array(vertices, n) || !valid_image(rgb, width, height) || !average)
        return NAN;
    Image img = make_image(rgb, width, height);
    return get_rectangle_color_standard_deviation(as_points(vertices), n, &img, to_color(average));
}

double st_get_colors_difference(const double *color1, const double *color2) {
    if (!color1 || !color2)
        return NAN;
    return get_colors_difference(to_color(color1), to_color(color2));
}

double st_get_colors_ratio(const uint8_t *rgb, int width, int height, const int *points, int n,
                           const double *color1, const double *color2) {
    if (!valid_image(rgb, width, height) || !valid_array(points, n) || !color1 || !color2)
        return NAN;
    Image img = make_image(rgb, width, height);
    return get_colors_ratio(&img, as_points(points), (size_t) n, to_color(color1), to_color(color2));
}

/* ---- geometry ------------------------------------------------------------------------------------------- */

int st_is_point_in_image(int width, int height, int x, int y) {
    Image img = make_image(NULL, width, height);
    Point p = {x, y};
    return is_point_in_image(&img, p);
}

int st_find_rectangle_points(const int *vertices, int n, int **xs, int *nx, int **ys, int *ny) {
    if (!valid_array(vertices, n) || !xs || !nx || !ys || !ny)
        return ST_ERR_ARGUMENT;
    int min_x;
    int min_y;
    find_rectangle_size(as_points(vertices), n, &min_x, &min_y, nx, ny);
    *xs = xmalloc(sizeof(int) * (size_t) *nx);
    *ys = xmalloc(sizeof(int) * (size_t) *ny);
    for (int i = 0; i < *nx; i++)
        (*xs)[i] = min_x + i;
    for (int i = 0; i < *ny; i++)
        (*ys)[i] = min_y + i;
    return ST_OK;
}

int st_find_points_in_polygon(const int *vertices, int n, int limit, const uint8_t *rgb, int width, int height,
                              int **out) {
    if (!valid_array(vertices, n) || limit < -1 || !valid_image(rgb, width, height) || !out)
        return -1;
    Image img = make_image(rgb, width, height);
    PointVec pts;
    pv_init(&pts);
    find_points_in_polygon(as_points(vertices), n, limit, &img, &pts);
    int count = return_points(pts.data, pts.len, out);
    pv_free(&pts);
    return count;
}

int st_crop_polygon_by_bounds(const double *bounds, int nb, const double *vertices, int nv, double **out) {
    if (!valid_array(bounds, nb) || !valid_array(vertices, nv) || !out)
        return -1;
    DPointVec res;
    dpv_init(&res);
    crop_polygon_by_bounds(as_dpoints(bounds), (size_t) nb, as_dpoints(vertices), (size_t) nv, &res);
    *out = xmalloc(sizeof(double) * 2 * res.len);
    if (res.len)
        memcpy(*out, res.data, sizeof(DPoint) * res.len);
    int count = (int) res.len;
    dpv_free(&res);
    return count;
}

double st_polygon_area(const double *points, int n) {
    if (!valid_array(points, n))
        return NAN;
    return polygon_area(as_dpoints(points), (size_t) n);
}

int st_random_point_in_polygon(const double *vertices, int n, int has_excluded, int excluded_x, int excluded_y,
                               int *x, int *y) {
    if (!valid_array(vertices, n) || !x || !y)
        return -1;
    Point excluded = {excluded_x, excluded_y};
    Point p;
    if (!random_point_in_polygon(as_dpoints(vertices), (size_t) n, has_excluded ? &excluded : NULL, &p))
        return 0;
    *x = p.x;
    *y = p.y;
    return 1;
}

int st_find_polygon_centroid(const int *vertices, int n, int *x, int *y) {
    if (!valid_array(vertices, n) || !x || !y)
        return ST_ERR_ARGUMENT;
    Point c = find_polygon_centroid(as_points(vertices), n);
    *x = c.x;
    *y = c.y;
    return ST_OK;
}

int st_find_polygon_longest_side(const int *vertices, int n) {
    if (!valid_array(vertices, n))
        return -1;
    return find_polygon_longest_side(as_points(vertices), n);
}

int st_split_polygon(const int *vertices, int n, int **coords, int **counts) {
    if (!valid_array(vertices, n) || !coords || !counts)
        return -1;
    Point **parts;
    int *part_counts;
    int nparts = split_polygon(as_points(vertices), n, &parts, &part_counts);
    size_t total = 0;
    for (int i = 0; i < nparts; i++)
        total += (size_t) part_counts[i];
    *coords = xmalloc(sizeof(int) * 2 * total);
    *counts = xmalloc(sizeof(int) * (size_t) nparts);
    size_t pos = 0;
    for (int i = 0; i < nparts; i++) {
        memcpy(*coords + 2 * pos, parts[i], sizeof(Point) * (size_t) part_counts[i]);
        pos += (size_t) part_counts[i];
        (*counts)[i] = part_counts[i];
    }
    split_polygon_free(parts, part_counts, nparts);
    return nparts;
}

int st_remove_similar_points(const int *points, int n, int min_distance, int **out) {
    if (!valid_array(points, n) || !out)
        return -1;
    PointVec res;
    pv_init(&res);
    remove_similar_points(as_points(points), (size_t) n, min_distance, &res);
    int count = return_points(res.data, res.len, out);
    pv_free(&res);
    return count;
}

double st_euclidean_distance(int x1, int y1, int x2, int y2) {
    Point a = {x1, y1};
    Point b = {x2, y2};
    return euclidean_distance(a, b);
}

int st_line_center(int x1, int y1, int x2, int y2, int *x, int *y) {
    if (!x || !y)
        return ST_ERR_ARGUMENT;
    Point a = {x1, y1};
    Point b = {x2, y2};
    Point c = line_center(a, b);
    *x = c.x;
    *y = c.y;
    return ST_OK;
}

/* ---- pipeline ------------------------------------------------------------------------------------------- */

int st_generate_points(const uint8_t *rgb, int width, int height, int distribution, int x_min, int x_max,
                       int y_min, int y_max, int **out) {
    /* an empty image has no point count (Python: math.log(0) raises ValueError) */
    if (!valid_image(rgb, width, height) || width < 1 || height < 1
        || !valid_enum(distribution, DISTRIBUTION_COUNT) || !out)
        return -1;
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
    if (!valid_array(points, n) || !valid_image(rgb, width, height) || !valid_enum(tessellation, TESSELLATION_COUNT))
        return NULL;
    Image img = make_image(rgb, width, height);
    RegionVec rv;
    rv_init(&rv);
    generate_regions(as_points(points), n, &img, (TessellationType) tessellation, &rv);

    st_regions *res = xmalloc(sizeof(st_regions));
    size_t m = rv.len ? rv.len : 1;
    size_t total = 0;
    for (size_t i = 0; i < rv.len; i++)
        total += (size_t) rv.items[i].n;
    res->count = (int) rv.len;
    res->kinds = xmalloc(sizeof(int) * m);
    res->vertex_counts = xmalloc(sizeof(int) * m);
    res->vertices = xmalloc(sizeof(int) * 2 * total);
    res->colors = xmalloc(sizeof(double) * 3 * m);
    res->generators = xmalloc(sizeof(int) * 2 * m);
    size_t pos = 0;
    for (size_t i = 0; i < rv.len; i++) {
        const Region *r = &rv.items[i];
        res->kinds[i] = to_st_region_kind(r->kind);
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

/* The region arrays of st_create_image: count regions with known kinds and non-negative vertex counts.
 * The multiple-shapes effect removes one vertex of a quadtree region (not the first one), so there it needs
 * at least 2 vertices (Python: random.randint(1, n - 1) raises ValueError). */
static bool valid_regions(int count, const int *kinds, const int *vertex_counts, const int *vertices,
                          const double *colors, const int *generators, int effect) {
    if (!valid_array(kinds, count) || !valid_array(vertex_counts, count) || !valid_array(colors, count)
        || !valid_array(generators, count))
        return false;
    int64_t total = 0;
    for (int i = 0; i < count; i++) {
        if (!valid_enum(kinds[i], ST_REGION_QUADTREE + 1) || vertex_counts[i] < 0)
            return false;
        if (effect == EFFECT_MULTIPLE_SHAPES && kinds[i] == ST_REGION_QUADTREE && vertex_counts[i] < 2)
            return false;
        total += vertex_counts[i];
    }
    return vertices != NULL || total == 0;
}

int st_create_image(const uint8_t *rgb, int width, int height, int count, const int *kinds,
                    const int *vertex_counts, const int *vertices, const double *colors, const int *generators,
                    int effect, uint8_t *rgba) {
    if (!valid_image(rgb, width, height) || !valid_enum(effect, EFFECT_COUNT)
        || !valid_regions(count, kinds, vertex_counts, vertices, colors, generators, effect) || !rgba)
        return ST_ERR_ARGUMENT;
    Image img = make_image(rgb, width, height);
    RegionVec rv;
    rv_init(&rv);
    size_t pos = 0;
    for (int i = 0; i < count; i++) {
        Point generator = {generators[2 * i], generators[2 * i + 1]};
        rv_push(&rv, from_st_region_kind(kinds[i]), as_points(vertices + 2 * pos), vertex_counts[i],
                to_color(colors + 3 * i), generator);
        pos += (size_t) vertex_counts[i];
    }
    bool drawn = create_image(&img, &rv, (EffectType) effect, rgba);
    rv_free(&rv);
    return drawn ? ST_OK : ST_ERR_DRAW;
}

int st_write_points_to_file(const int *points, int n, char *path, int path_size) {
    if (!valid_array(points, n) || !path || path_size < 1)
        return ST_ERR_ARGUMENT;
    if (write_points_to_file(as_points(points), (size_t) n, path, (size_t) path_size) != 0)
        return ST_ERR_WRITE;
    return ST_OK;
}
