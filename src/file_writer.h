/*
 * Writing the generated points to a text file (util/file_writer.py).
 */
#ifndef STYLIZE_FILE_WRITER_H
#define STYLIZE_FILE_WRITER_H

#include "common.h"

#define POINTS_OUTPUT_FOLDER "points_output/"
#define POINTS_OUTPUT_EXTENSION ".txt"

/* Writes the points to points_output/DD-MM-YYYY_HH-MM-SS.txt (relative to the current directory) and stores
 * that path in `path` (path_size bytes; 64 are enough). Returns 0 on success, -1 if the path does not fit
 * or the file cannot be written. */
int write_points_to_file(const Point *points, size_t n, char *path, size_t path_size);

#endif
