#ifndef FRACTAL_MANDELBROT_H
#define FRACTAL_MANDELBROT_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "coloring.h"
#include "escape_map.h"

#define FRACTAL_MAX_DIMENSION 8192
#define FRACTAL_MAX_ITERATIONS 1000000

typedef enum fractal_kind {
    FRACTAL_MANDELBROT,
    FRACTAL_JULIA
} fractal_kind;

typedef enum fractal_backend {
    FRACTAL_BACKEND_CPU,
    FRACTAL_BACKEND_OPENCL
} fractal_backend;

typedef struct fractal_config {
    fractal_backend backend;
    size_t thread_count; /* the coloring uses them with every backend */

    fractal_kind kind;
    double julia_re, julia_im;

    double x_min, x_max;
    double y_min, y_max;

    size_t width, height;
    size_t max_iterations;
    double escape_radius_squared;
    bool adaptive_iterations;
    bool adaptive_resolution;

    color_settings colors;
} fractal_config;

void fractal_config_defaults(fractal_config *config);
void fractal_reset_view(fractal_config *config);

/* Iteration limit after the optional increase with zoom. */
size_t fractal_effective_iterations(const fractal_config *config);

/* Factor (1 to 4) applied to width and height by adaptive_resolution. */
size_t fractal_resolution_scale(const fractal_config *config);

/* Writes the device name, or the reason why the backend is unavailable. */
bool fractal_backend_available(fractal_backend backend,
                               char *description, size_t description_size);

/* First half of a render: iterates every point. On success the caller releases
 * map->iterations with free(). Setting cancelled from another thread makes the
 * CPU backend return early, leaving the map incomplete. */
bool fractal_compute(const fractal_config *config, escape_map *map,
                     atomic_bool *cancelled, char *error, size_t error_size);

/* Returns NULL on success, otherwise a description of the error. */
const char *fractal_save_png(const char *filename, const uint8_t *rgba,
                             size_t width, size_t height);

#endif
