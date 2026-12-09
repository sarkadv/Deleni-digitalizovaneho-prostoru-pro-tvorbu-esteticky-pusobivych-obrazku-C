/* localtime_r is POSIX, not ISO C (the build uses -std=c11) */
#define _POSIX_C_SOURCE 200809L

#include "file_writer.h"

#include <stdio.h>
#include <time.h>

int write_points_to_file(const Point *points, size_t n, char *path, size_t path_size) {
    time_t now = time(NULL);
    struct tm local;
    localtime_r(&now, &local);
    char stamp[32];
    strftime(stamp, sizeof stamp, "%d-%m-%Y_%H-%M-%S", &local);
    int length = snprintf(path, path_size, "%s%s%s", POINTS_OUTPUT_FOLDER, stamp, POINTS_OUTPUT_EXTENSION);
    if (length < 0 || (size_t) length >= path_size)
        return -1;      /* the path does not fit */

    FILE *f = fopen(path, "w");
    if (!f)
        return -1;
    fprintf(f, "# počet bodů\n");
    fprintf(f, "%zu\n", n);
    fprintf(f, "# souřadnice x;souřadnice y\n");
    for (size_t i = 0; i < n; i++)
        fprintf(f, "%d;%d\n", points[i].x, points[i].y);
    return fclose(f) == 0 ? 0 : -1;
}
