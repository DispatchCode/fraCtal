#ifndef FRACTAL_ESCAPE_MAP_H
#define FRACTAL_ESCAPE_MAP_H

#include <math.h>
#include <stddef.h>

/* Stored for the points that never escape. */
#define ESCAPE_MAP_INSIDE INFINITY

/* How many iterations each point needs to escape: everything the coloring has
 * to know about the fractal. The counts have a fractional part, which avoids
 * visible bands of color. */
typedef struct escape_map {
    float *iterations; /* width * height values, row by row */
    size_t width, height;
    size_t iteration_limit;
} escape_map;

#endif
