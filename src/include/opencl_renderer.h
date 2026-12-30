#ifndef FRACTAL_OPENCL_RENDERER_H
#define FRACTAL_OPENCL_RENDERER_H

#include <stdbool.h>
#include <stddef.h>

#include "mandelbrot.h"

/* Same contract as fractal_backend_available(). */
bool fractal_opencl_available(char *description, size_t description_size);

/* Fills map, already allocated, from a valid config. On failure writes the
 * reason to error. Not thread safe: only one render at a time. */
bool fractal_opencl_compute(const fractal_config *config, const escape_map *map,
                            char *error, size_t error_size);
void fractal_opencl_shutdown(void);

#endif
