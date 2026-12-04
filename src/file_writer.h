/*
 * Writing the generated points to a text file (util/file_writer.py).
 */
#ifndef STYLIZE_FILE_WRITER_H
#define STYLIZE_FILE_WRITER_H

#include "common.h"

#define POINTS_OUTPUT_FOLDER "points_output/"
#define POINTS_OUTPUT_EXTENSION ".txt"

/* Writes the points to points_output/DD-MM-YYYY_HH-MM-SS.txt (relative to the current directory) and stores
 * that path in `path` (at least 64 bytes). Returns 0 on success, -1 if the file cannot be written. */
int write_points_to_file(const Point *points, size_t n, char *path, size_t path_size);

#endif
