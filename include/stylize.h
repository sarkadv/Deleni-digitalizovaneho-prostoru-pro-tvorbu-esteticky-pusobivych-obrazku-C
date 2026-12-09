/*
 * libstylize - flat C interface of the image stylization library.
 *
 * Every function mirrors one function or method of the original Python program (named in the comments).
 * Plain data only:
 *   image     - const uint8_t *rgb (row-major RGB, 3 bytes per pixel), int width, int height
 *   points    - int array of x, y pairs and their count
 *   colours   - double array r, g, b with channels 0-1
 * Arrays returned through `**out` parameters are allocated by the library and released with st_free().
 * Enum values are the indices of the Python enum members in declaration order (see st_enum_name).
 *
 * Errors: every function checks its arguments (NULL pointers, negative sizes, unknown enum values) and does
 * not touch its outputs when they are wrong. It then returns
 *   - ST_ERR_ARGUMENT  if it returns a status (ST_OK on success),
 *   - -1               if it returns a count,
 *   - NaN              if it returns a double,
 *   - NULL             if it returns a pointer.
 * A pointer to an array of n elements may be NULL when n == 0.
 */
#ifndef STYLIZE_H
#define STYLIZE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* exported symbols (the library is built with -fvisibility=hidden) */
#if defined(__GNUC__)
#define ST_API __attribute__((visibility("default")))
#else
#define ST_API
#endif

/* Status codes. */
enum {
    ST_OK = 0,
    ST_ERR_OPEN = 1,        /* st_load_image: the file cannot be opened */
    ST_ERR_FORMAT = 2,      /* st_load_image: not a valid JPEG or PNG image */
    ST_ERR_WRITE = 3,       /* st_save_png, st_write_points_to_file: the file cannot be written */
    ST_ERR_ARGUMENT = 4,    /* NULL pointer, negative size (or an empty image where one is needed), unknown enum */
    ST_ERR_DRAW = 5         /* st_create_image: no drawing surface (a side over 32767 px, or out of memory) */
};

/* ---- program level -------------------------------------------------------------------------------------- */

/* Seeds the library's random generator (Python: random.seed + numpy.random.seed). */
ST_API void st_seed(uint64_t seed);

/* Releases memory returned by the library (NULL is ignored). */
ST_API void st_free(void *ptr);

enum { ST_ENUM_TESSELLATION = 0, ST_ENUM_DISTRIBUTION = 1, ST_ENUM_EFFECT = 2 };

/* Members of TessellationType / DistributionType / EffectType (kind = ST_ENUM_*).
 * st_enum_count: number of members (0 for an unknown kind).
 * st_enum_name / st_enum_label: member name ("VORONOI") / GUI label (UTF-8), a static string;
 * NULL for an unknown kind or index. */
ST_API int st_enum_count(int kind);
ST_API const char *st_enum_name(int kind, int index);
ST_API const char *st_enum_label(int kind, int index);

/* Opens an input image like the GUI does (EXIF orientation applied, converted to RGB).
 * On success *rgb holds width * height * 3 bytes (free with st_free).
 * Returns ST_OK, ST_ERR_OPEN, ST_ERR_FORMAT or ST_ERR_ARGUMENT. */
ST_API int st_load_image(const char *path, int *width, int *height, uint8_t **rgb);

/* Saves a generated image (width * height * 4 bytes RGBA) as PNG.
 * Returns ST_OK, ST_ERR_WRITE or ST_ERR_ARGUMENT. */
ST_API int st_save_png(const char *path, const uint8_t *rgba, int width, int height);

/* ---- util/convolution ----------------------------------------------------------------------------------- */

/* convolute(matrix, kernel): matrix rows x cols, kernel 3 x 3 (row-major);
 * out receives (rows - 2) x (cols - 2) values (nothing if rows or cols < 3). Returns ST_OK or ST_ERR_ARGUMENT. */
ST_API int st_convolute(const double *matrix, int rows, int cols, const double *kernel3x3, double *out);

/* create_convolution_padding(matrix): matrix rows x cols; out receives (rows + 2) x (cols + 2) values.
 * Returns ST_OK or ST_ERR_ARGUMENT. */
ST_API int st_create_convolution_padding(const double *matrix, int rows, int cols, double *out);

/* separate_color_channels(image): r, g and b each receive (height + 2) x (width + 2) values.
 * Returns ST_OK or ST_ERR_ARGUMENT. */
ST_API int st_separate_color_channels(const uint8_t *rgb, int width, int height, double *r, double *g, double *b);

enum { ST_KERNEL_LAPLACE = 0, ST_KERNEL_GAUSSIAN = 1 };

/* LAPLACE_CONVOLUTION_MATRIX or GAUSSIAN_CONVOLUTION_MATRIX (which = ST_KERNEL_*); out9 receives 9 values.
 * Returns ST_OK or ST_ERR_ARGUMENT. */
ST_API int st_convolution_kernel(int which, double *out9);

/* ---- util/color_utils ----------------------------------------------------------------------------------- */

/* Each of the n channels (0-255) divided by 255; out receives n values. Returns ST_OK or ST_ERR_ARGUMENT. */
ST_API int st_color_int_to_float(const int *channels, int n, double *out);

/* 1 - each channel of the colour (3 values); out receives 3 values. Returns ST_OK or ST_ERR_ARGUMENT. */
ST_API int st_find_complementary_color(const double *color, double *out);

/* Colour of pixel (x, y), black outside the image; out receives 3 values. Returns ST_OK or ST_ERR_ARGUMENT. */
ST_API int st_get_point_color(const uint8_t *rgb, int width, int height, int x, int y, double *out);

/* Most frequent colour of the image; out receives 3 values. Returns ST_OK or ST_ERR_ARGUMENT. */
ST_API int st_find_image_mode_color(const uint8_t *rgb, int width, int height, double *out);

/* Average colour of the n points (divided by n, points outside the image count as black);
 * out receives 3 values. Returns ST_OK or ST_ERR_ARGUMENT. */
ST_API int st_find_points_average_color(const uint8_t *rgb, int width, int height, const int *points, int n,
                                        double *out);

/* Up to `count` most common colours of the points, most common first; out must hold 3 * max(count, 1) values.
 * Returns how many colours were written (at least 1), or -1. */
ST_API int st_find_points_most_common_colors(const uint8_t *rgb, int width, int height, const int *points, int n,
                                             int count, double *out);

/* Average colour of the rectangle given by n >= 1 vertices; out receives 3 values.
 * Returns ST_OK or ST_ERR_ARGUMENT. */
ST_API int st_get_rectangle_average_color(const int *vertices, int n, const uint8_t *rgb, int width, int height,
                                          double *out);

/* Sum of the standard deviations of the three channels in the rectangle (average = 3 values). */
ST_API double st_get_rectangle_color_standard_deviation(const int *vertices, int n, const uint8_t *rgb, int width,
                                                        int height, const double *average);

/* Sum of the absolute differences of the channels of two colours (3 values each). */
ST_API double st_get_colors_difference(const double *color1, const double *color2);

/* (points closer to color2 + 1) / (points closer to color1 + 1); colours of 3 values each. */
ST_API double st_get_colors_ratio(const uint8_t *rgb, int width, int height, const int *points, int n,
                                  const double *color1, const double *color2);

/* ---- util/geometry_utils, geometry/point_2d ------------------------------------------------------------- */

/* 1 if (x, y) is a pixel of a width x height image, 0 otherwise. */
ST_API int st_is_point_in_image(int width, int height, int x, int y);

/* find_rectangle_points(vertices): *xs = x coordinates (*nx of them), *ys = y coordinates (*ny of them);
 * free both with st_free. Returns ST_OK or ST_ERR_ARGUMENT. */
ST_API int st_find_rectangle_points(const int *vertices, int n, int **xs, int *nx, int **ys, int *ny);

/* find_points_in_polygon(vertices, limit, image), limit -1 = no limit; *out = the points (free with st_free).
 * Returns the number of points, or -1. */
ST_API int st_find_points_in_polygon(const int *vertices, int n, int limit, const uint8_t *rgb, int width,
                                     int height, int **out);

/* crop_polygon_by_bounds(bounds, vertices), all as x, y doubles; *out = the result (free with st_free).
 * Returns the number of points, or -1. */
ST_API int st_crop_polygon_by_bounds(const double *bounds, int nb, const double *vertices, int nv, double **out);

/* Area of the polygon given by the points (get_polygon_from_points(...).area). */
ST_API double st_polygon_area(const double *points, int n);

/* A random integer point strictly inside the polygon, not equal to (excluded_x, excluded_y) if has_excluded.
 * Returns 1 and the point, 0 if there is no suitable point, or -1. */
ST_API int st_random_point_in_polygon(const double *vertices, int n, int has_excluded, int excluded_x,
                                      int excluded_y, int *x, int *y);

/* Average of the vertices, truncated; (-1, -1) for no vertices. Returns ST_OK or ST_ERR_ARGUMENT. */
ST_API int st_find_polygon_centroid(const int *vertices, int n, int *x, int *y);

/* Index i of the longest side (vertex i, vertex (i + 1) % n); -1 for no vertices or wrong arguments. */
ST_API int st_find_polygon_longest_side(const int *vertices, int n);

/* split_polygon(vertices): *coords = x, y of all parts concatenated, *counts = vertices per part
 * (free both with st_free). Returns the number of parts, or -1. */
ST_API int st_split_polygon(const int *vertices, int n, int **coords, int **counts);

/* remove_similar_points(points, min_distance); *out = the kept points (free with st_free).
 * Returns the number of points, or -1. */
ST_API int st_remove_similar_points(const int *points, int n, int min_distance, int **out);

/* Euclidean distance of two points. */
ST_API double st_euclidean_distance(int x1, int y1, int x2, int y2);

/* Centre of a line, coordinates truncated. Returns ST_OK or ST_ERR_ARGUMENT. */
ST_API int st_line_center(int x1, int y1, int x2, int y2, int *x, int *y);

/* ---- point_generator, tessellation_generator, visualizer, file_writer ------------------------------------ */

/* PointGenerator(...).generate_points() for distribution = a DistributionType index; the image must not be
 * empty. *out = the points (free with st_free). Returns the number of points, or -1. */
ST_API int st_generate_points(const uint8_t *rgb, int width, int height, int distribution, int x_min, int x_max,
                              int y_min, int y_max, int **out);

enum { ST_REGION_VORONOI = 0, ST_REGION_DELAUNAY = 1, ST_REGION_QUADTREE = 2 };

/* Regions in flat arrays. */
typedef struct {
    int count;              /* number of regions */
    int *kinds;             /* ST_REGION_* */
    int *vertex_counts;     /* vertices of each region */
    int *vertices;          /* x, y of the vertices of all regions, concatenated */
    double *colors;         /* r, g, b base colour of each region */
    int *generators;        /* x, y of each region's generator (Voronoi; 0, 0 otherwise) */
} st_regions;

/* TesellationGenerator(points, image, tessellation).generate_regions() for tessellation = a TessellationType
 * index. Returns the regions (free with st_regions_free), or NULL. */
ST_API st_regions *st_generate_regions(const int *points, int n, const uint8_t *rgb, int width, int height,
                                       int tessellation);

/* Releases regions returned by st_generate_regions (NULL is ignored). */
ST_API void st_regions_free(st_regions *regions);

/* Visualizer(image, regions, effect).create_image() for effect = an EffectType index; the regions are given
 * like the fields of st_regions. rgba receives width * height * 4 bytes.
 * Returns ST_OK, ST_ERR_DRAW or ST_ERR_ARGUMENT. */
ST_API int st_create_image(const uint8_t *rgb, int width, int height, int count, const int *kinds,
                           const int *vertex_counts, const int *vertices, const double *colors,
                           const int *generators, int effect, uint8_t *rgba);

/* write_points_to_file(points): the path of the new file (relative to the current directory) is written to
 * `path` (path_size bytes, at least 64). Returns ST_OK, ST_ERR_WRITE or ST_ERR_ARGUMENT. */
ST_API int st_write_points_to_file(const int *points, int n, char *path, int path_size);

#ifdef __cplusplus
}
#endif

#endif
