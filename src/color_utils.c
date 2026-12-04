#include "color_utils.h"

#include <math.h>
#include <stdlib.h>

#include "geometry_utils.h"

Color color_int_to_float(int r, int g, int b) {
    Color c = {r / 255.0, g / 255.0, b / 255.0};
    return c;
}

Color find_complementary_color(Color c) {
    Color res = {1 - c.r, 1 - c.g, 1 - c.b};
    return res;
}

static inline uint32_t pixel_key(const Image *image, Point p) {
    const uint8_t *px = image->rgb + ((size_t) p.y * image->width + p.x) * 3;
    return (uint32_t) px[0] << 16 | (uint32_t) px[1] << 8 | px[2];
}

static inline Color key_color(uint32_t key) {
    return color_int_to_float((int) (key >> 16), (int) (key >> 8 & 0xFF), (int) (key & 0xFF));
}

Color get_point_color(const Image *image, Point p) {
    if (is_point_in_image(image, p))
        return key_color(pixel_key(image, p));
    Color black = {0, 0, 0};
    return black;
}

Color find_image_mode_color(const Image *image) {
    size_t n = (size_t) image->width * image->height;
    if (n == 0) {
        Color black = {0, 0, 0};
        return black;
    }
    uint32_t *counts = xcalloc((size_t) 1 << 24, sizeof(uint32_t));
    uint32_t best = 0;
    for (size_t i = 0; i < n; i++) {
        const uint8_t *px = image->rgb + 3 * i;
        uint32_t k = (uint32_t) px[0] << 16 | (uint32_t) px[1] << 8 | px[2];
        if (++counts[k] > best)
            best = counts[k];
    }
    /* first colour (in pixel order) that reaches the maximum count */
    uint32_t mode = 0;
    for (size_t i = 0; i < n; i++) {
        const uint8_t *px = image->rgb + 3 * i;
        uint32_t k = (uint32_t) px[0] << 16 | (uint32_t) px[1] << 8 | px[2];
        if (counts[k] == best) {
            mode = k;
            break;
        }
    }
    free(counts);
    return key_color(mode);
}

Color find_points_average_color(const Image *image, const Point *points, size_t n) {
    Color sum = {0, 0, 0};
    if (n < 1)
        return sum;
    for (size_t i = 0; i < n; i++) {
        if (!is_point_in_image(image, points[i]))
            continue;
        Color c = get_point_color(image, points[i]);
        sum.r += c.r;
        sum.g += c.g;
        sum.b += c.b;
    }
    sum.r = sum.r / (double) n;
    sum.g = sum.g / (double) n;
    sum.b = sum.b / (double) n;
    return sum;
}

/* ---- colour counter (collections.Counter of pixel colours) ------------------------------------------------ */

typedef struct {
    uint32_t key;
    uint32_t count;
} ColorEntry;

int find_points_most_common_colors(const Image *image, const Point *points, size_t n, int count, Color *out) {
    Color black = {0, 0, 0};
    if (n < 1 || count < 1) {
        out[0] = black;
        return 1;
    }

    size_t cap = 16;
    while (cap < 2 * n && cap < ((size_t) 1 << 25))
        cap *= 2;
    int32_t *slots = xmalloc(cap * sizeof(int32_t));       /* index into entries, -1 = empty */
    for (size_t i = 0; i < cap; i++)
        slots[i] = -1;
    ColorEntry *entries = xmalloc((n < ((size_t) 1 << 24) ? n : ((size_t) 1 << 24)) * sizeof(ColorEntry));
    size_t used = 0;

    for (size_t i = 0; i < n; i++) {
        if (!is_point_in_image(image, points[i]))
            continue;
        uint32_t key = pixel_key(image, points[i]);
        size_t h = (key * 2654435761u) & (cap - 1);
        while (slots[h] >= 0 && entries[slots[h]].key != key)
            h = (h + 1) & (cap - 1);
        if (slots[h] < 0) {
            slots[h] = (int32_t) used;
            entries[used].key = key;
            entries[used].count = 0;
            used++;
        }
        entries[slots[h]].count++;
    }
    free(slots);

    if (used == 0) {
        free(entries);
        out[0] = black;
        return 1;
    }

    int written;
    if (count == 1) {
        size_t best = 0;
        for (size_t i = 1; i < used; i++)
            if (entries[i].count > entries[best].count)
                best = i;
        out[0] = key_color(entries[best].key);
        written = 1;
    } else {
        /* stable sort by count (entries are in first-seen order): insertion sort for few colours,
         * merge sort otherwise */
        if (used <= 64) {
            for (size_t i = 1; i < used; i++) {
                ColorEntry e = entries[i];
                size_t j = i;
                while (j > 0 && entries[j - 1].count < e.count) {
                    entries[j] = entries[j - 1];
                    j--;
                }
                entries[j] = e;
            }
        } else {
            /* make the sort stable by sorting a copy that carries the original index in the key */
            typedef struct { uint32_t key, count; size_t index; } Indexed;
            Indexed *tmp = xmalloc(used * sizeof(Indexed));
            for (size_t i = 0; i < used; i++) {
                tmp[i].key = entries[i].key;
                tmp[i].count = entries[i].count;
                tmp[i].index = i;
            }
            /* simple bottom-up merge sort (stable) */
            Indexed *buf = xmalloc(used * sizeof(Indexed));
            for (size_t width = 1; width < used; width *= 2) {
                for (size_t lo = 0; lo < used; lo += 2 * width) {
                    size_t mid = lo + width < used ? lo + width : used;
                    size_t hi = lo + 2 * width < used ? lo + 2 * width : used;
                    size_t a = lo, b = mid, k = lo;
                    while (a < mid && b < hi)
                        buf[k++] = tmp[b].count > tmp[a].count ? tmp[b++] : tmp[a++];
                    while (a < mid)
                        buf[k++] = tmp[a++];
                    while (b < hi)
                        buf[k++] = tmp[b++];
                }
                Indexed *t = tmp;
                tmp = buf;
                buf = t;
            }
            for (size_t i = 0; i < used; i++) {
                entries[i].key = tmp[i].key;
                entries[i].count = tmp[i].count;
            }
            free(tmp);
            free(buf);
        }
        written = (size_t) count < used ? count : (int) used;
        for (int i = 0; i < written; i++)
            out[i] = key_color(entries[i].key);
    }
    free(entries);
    return written;
}

/* ---- rectangles ---------------------------------------------------------------------------------------- */

Color get_rectangle_average_color(const Point *vertices, int n, const Image *image) {
    int min_x, max_x, min_y, max_y;
    find_rectangle_bounds(vertices, n, &min_x, &max_x, &min_y, &max_y);
    int nx = max_x - min_x, ny = max_y - min_y;

    if (nx <= 0 || ny <= 0)     /* rectangle too small */
        return get_point_color(image, vertices[0]);

    Color sum = {0, 0, 0};
    for (int x = min_x; x < max_x; x++) {
        for (int y = min_y; y < max_y; y++) {
            Point p = {x, y};
            Color c = get_point_color(image, p);
            sum.r += c.r;
            sum.g += c.g;
            sum.b += c.b;
        }
    }
    double count = (double) nx * ny;
    sum.r = sum.r / count;
    sum.g = sum.g / count;
    sum.b = sum.b / count;
    return sum;
}

double get_rectangle_color_standard_deviation(const Point *vertices, int n, const Image *image, Color average) {
    int min_x, max_x, min_y, max_y;
    find_rectangle_bounds(vertices, n, &min_x, &max_x, &min_y, &max_y);
    int nx = max_x > min_x ? max_x - min_x : 0, ny = max_y > min_y ? max_y - min_y : 0;

    if ((long long) nx * ny <= 1)
        return 0;

    double sd_r = 0, sd_g = 0, sd_b = 0;
    for (int x = min_x; x < max_x; x++) {
        for (int y = min_y; y < max_y; y++) {
            Point p = {x, y};
            Color c = get_point_color(image, p);
            double dr = c.r - average.r, dg = c.g - average.g, db = c.b - average.b;
            sd_r += dr * dr;
            sd_g += dg * dg;
            sd_b += db * db;
        }
    }
    double factor = 1.0 / ((double) nx * ny - 1);
    sd_r = sd_r * factor;
    sd_g = sd_g * factor;
    sd_b = sd_b * factor;
    return sqrt(sd_r) + sqrt(sd_g) + sqrt(sd_b);
}

double get_colors_difference(Color a, Color b) {
    double difference = 0;
    difference += fabs(a.r - b.r);
    difference += fabs(a.g - b.g);
    difference += fabs(a.b - b.b);
    return difference;
}

double get_colors_ratio(const Image *image, const Point *points, size_t n, Color color1, Color color2) {
    long long count1 = 1, count2 = 1;
    for (size_t i = 0; i < n; i++) {
        Color c = get_point_color(image, points[i]);
        double d1 = get_colors_difference(color1, c);
        double d2 = get_colors_difference(color2, c);
        if (d1 < d2)
            count1++;
        else
            count2++;
    }
    return (double) count2 / (double) count1;
}
