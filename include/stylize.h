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
 */
#ifndef STYLIZE_H
#define STYLIZE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ST_API __attribute__((visibility("default")))

/* ---- program level -------------------------------------------------------------------------------------- */

/* Seeds the library's random generator (Python: random.seed + numpy.random.seed). */
ST_API void st_seed(uint64_t seed);

/* Releases memory returned by the library. */
ST_API void st_free(void *ptr);

enum { ST_ENUM_TESSELLATION = 0, ST_ENUM_DISTRIBUTION = 1, ST_ENUM_EFFECT = 2 };

/* Members of TessellationType / DistributionType / EffectType: count, name ("VORONOI") and GUI label (UTF-8). */
ST_API int st_enum_count(int kind);
ST_API const char *st_enum_name(int kind, int index);
ST_API const char *st_enum_label(int kind, int index);

/* Opens an input image like the GUI does (EXIF orientation applied, converted to RGB).
 * Returns 0 on success, 1 if the file cannot be opened, 2 if it is not a valid JPEG or PNG image. */
ST_API int st_load_image(const char *path, int *width, int *height, uint8_t **rgb);

/* Saves a generated image (width * height * 4 bytes RGBA) as PNG. Returns 0 on success, 3 on failure. */
ST_API int st_save_png(const char *path, const uint8_t *rgba, int width, int height);

/* ---- util/convolution ----------------------------------------------------------------------------------- */

/* matrix rows x cols -> out (rows - 2) x (cols - 2) */
ST_API void st_convolute(const double *matrix, int rows, int cols, const double *kernel3x3, double *out);
/* matrix rows x cols -> out (rows + 2) x (cols + 2) */
ST_API void st_create_convolution_padding(const double *matrix, int rows, int cols, double *out);
/* each channel (height + 2) x (width + 2) */
ST_API void st_separate_color_channels(const uint8_t *rgb, int width, int height, double *r, double *g, double *b);
enum { ST_KERNEL_LAPLACE = 0, ST_KERNEL_GAUSSIAN = 1 };
ST_API void st_convolution_kernel(int which, double *out9);

/* ---- util/color_utils ----------------------------------------------------------------------------------- */

ST_API void st_color_int_to_float(const int *channels, int n, double *out);
ST_API void st_find_complementary_color(const double *color, double *out);
ST_API void st_get_point_color(const uint8_t *rgb, int width, int height, int x, int y, double *out);
ST_API void st_find_image_mode_color(const uint8_t *rgb, int width, int height, double *out);
ST_API void st_find_points_average_color(const uint8_t *rgb, int width, int height, const int *points, int n,
                                         double *out);
/* writes up to max(count, 1) colours to out (3 doubles each); returns how many */
ST_API int st_find_points_most_common_colors(const uint8_t *rgb, int width, int height, const int *points, int n,
                                             int count, double *out);
ST_API void st_get_rectangle_average_color(const int *vertices, int n, const uint8_t *rgb, int width, int height,
                                           double *out);
ST_API double st_get_rectangle_color_standard_deviation(const int *vertices, int n, const uint8_t *rgb, int width,
                                                        int height, const double *average);
ST_API double st_get_colors_difference(const double *color1, const double *color2);
ST_API double st_get_colors_ratio(const uint8_t *rgb, int width, int height, const int *points, int n,
                                  const double *color1, const double *color2);

/* ---- util/geometry_utils, geometry/point_2d ------------------------------------------------------------- */

ST_API int st_is_point_in_image(int width, int height, int x, int y);
ST_API void st_find_rectangle_points(const int *vertices, int n, int **xs, int *nx, int **ys, int *ny);
/* returns the number of points written to *out */
ST_API int st_find_points_in_polygon(const int *vertices, int n, int limit, const uint8_t *rgb, int width,
                                     int height, int **out);
/* bounds and vertices as x, y doubles; returns the number of points written to *out */
ST_API int st_crop_polygon_by_bounds(const double *bounds, int nb, const double *vertices, int nv, double **out);
/* area of the polygon given by the points (get_polygon_from_points(...).area) */
ST_API double st_polygon_area(const double *points, int n);
/* returns 1 and the point, or 0 if there is no suitable point */
ST_API int st_random_point_in_polygon(const double *vertices, int n, int has_excluded, int excluded_x,
                                      int excluded_y, int *x, int *y);
ST_API void st_find_polygon_centroid(const int *vertices, int n, int *x, int *y);
/* index i of the longest side (vertex i, vertex (i + 1) % n), -1 for no vertices */
ST_API int st_find_polygon_longest_side(const int *vertices, int n);
/* returns the number of parts; *coords = x, y of all parts concatenated, *counts = vertices per part */
ST_API int st_split_polygon(const int *vertices, int n, int **coords, int **counts);
/* returns the number of points written to *out */
ST_API int st_remove_similar_points(const int *points, int n, int min_distance, int **out);
ST_API double st_euclidean_distance(int x1, int y1, int x2, int y2);
ST_API void st_line_center(int x1, int y1, int x2, int y2, int *x, int *y);

/* ---- point_generator, tessellation_generator, visualizer, file_writer ------------------------------------ */

/* PointGenerator(...).generate_points(); returns the number of points written to *out */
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

/* TesellationGenerator(points, image, tessellation).generate_regions(); free with st_regions_free */
ST_API st_regions *st_generate_regions(const int *points, int n, const uint8_t *rgb, int width, int height,
                                       int tessellation);
ST_API void st_regions_free(st_regions *regions);

/* Visualizer(image, regions, effect).create_image(): rgba receives width * height * 4 bytes */
ST_API void st_create_image(const uint8_t *rgb, int width, int height, int count, const int *kinds,
                            const int *vertex_counts, const int *vertices, const double *colors,
                            const int *generators, int effect, uint8_t *rgba);

/* write_points_to_file(points): path (relative to the current directory) written to `path`;
 * returns 0 on success, -1 if the file cannot be written */
ST_API int st_write_points_to_file(const int *points, int n, char *path, int path_size);

#ifdef __cplusplus
}
#endif

#endif
