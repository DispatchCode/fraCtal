#include "include/mandelbrot.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "include/cpu_renderer.h"
#include "include/opencl_renderer.h"
#include "lib/lodepng/lodepng.h"

/* Size of the default view, which corresponds to zoom 1. */
#define DEFAULT_X_SPAN 3.0
#define DEFAULT_Y_SPAN 2.0

void fractal_config_defaults(fractal_config *config)
{
    *config = (fractal_config) {
        .backend = FRACTAL_BACKEND_CPU,
        .thread_count = 4,
        .kind = FRACTAL_MANDELBROT,
        .julia_re = -0.8,
        .julia_im = 0.156,
        .width = 1280,
        .height = 720,
        .max_iterations = 1000,
        .escape_radius_squared = 4.0,
        .adaptive_iterations = true,
        .adaptive_resolution = true,
        .colors = {
            .mode = COLOR_BY_POSITION,
            .speed = {.far = {12, 38, 180}, .near = {255, 220, 48}},
            .position = {.right = {255, 0, 0}, .bottom = {0, 0, 255}, .glow = {0, 160, 0}},
            .glow_from_iteration = 32,
            .darken_near_set = true
        }
    };
    fractal_reset_view(config);
}

void fractal_reset_view(fractal_config *config)
{
    config->x_min = -2.0;
    config->x_max = config->x_min + DEFAULT_X_SPAN;
    config->y_min = -1.0;
    config->y_max = config->y_min + DEFAULT_Y_SPAN;
}

/* log2 of the magnification, or 0 when the view is not zoomed in. */
static double zoom_level(const fractal_config *config)
{
    double x_span = config->x_max - config->x_min;
    double y_span = config->y_max - config->y_min;
    if (!(x_span > 0.0) || !(y_span > 0.0))
        return 0.0;

    double zoom = fmax(DEFAULT_X_SPAN / x_span, DEFAULT_Y_SPAN / y_span);
    return zoom > 1.0 && isfinite(zoom) ? log2(zoom) : 0.0;
}

size_t fractal_effective_iterations(const fractal_config *config)
{
    double level = config->adaptive_iterations ? zoom_level(config) : 0.0;
    if (level == 0.0)
        return config->max_iterations;

    /* Add 25% of the base budget for every twofold zoom-in. */
    double base = (double)config->max_iterations;
    return (size_t)fmin(base + base * 0.25 * level, FRACTAL_MAX_ITERATIONS);
}

size_t fractal_resolution_scale(const fractal_config *config)
{
    if (!config->adaptive_resolution)
        return 1;

    size_t largest_side = config->width > config->height ? config->width : config->height;
    size_t largest_scale = FRACTAL_MAX_DIMENSION / largest_side;
    size_t scale = 1 + (size_t)(zoom_level(config) / 4.0);
    if (scale > 4)
        scale = 4;
    if (scale > largest_scale)
        scale = largest_scale;
    return scale > 0 ? scale : 1;
}

/* Returns NULL when the configuration can be rendered. */
static const char *find_config_error(const fractal_config *config)
{
    if (config->width == 0 || config->height == 0)
        return "Width and height must be positive";
    if (config->width > SIZE_MAX / 4 / config->height)
        return "Image too large";
    if (config->max_iterations == 0)
        return "Iterations must be positive";
    if (!isfinite(config->x_min) || !isfinite(config->x_max) ||
        config->x_min >= config->x_max)
        return "Left must be smaller than right";
    if (!isfinite(config->y_min) || !isfinite(config->y_max) ||
        config->y_min >= config->y_max)
        return "Bottom must be smaller than top";
    if (!isfinite(config->escape_radius_squared) || config->escape_radius_squared <= 0.0)
        return "Escape radius must be positive";
    if (config->thread_count == 0)
        return "At least one CPU thread is needed";
    if (config->backend == FRACTAL_BACKEND_OPENCL &&
        (config->width > UINT_MAX || config->height > UINT_MAX ||
         fractal_effective_iterations(config) > UINT_MAX))
        return "Image size or iterations too large for the GPU";
    return NULL;
}

bool fractal_backend_available(fractal_backend backend,
                               char *description, size_t description_size)
{
    if (backend == FRACTAL_BACKEND_OPENCL)
        return fractal_opencl_available(description, description_size);
    snprintf(description, description_size, "CPU");
    return true;
}

bool fractal_compute(const fractal_config *config, escape_map *map,
                     atomic_bool *cancelled, char *error, size_t error_size)
{
    const char *config_error = find_config_error(config);
    if (config_error != NULL) {
        snprintf(error, error_size, "%s", config_error);
        return false;
    }

    *map = (escape_map) {
        .iterations = malloc(config->width * config->height * sizeof(float)),
        .width = config->width,
        .height = config->height,
        .iteration_limit = fractal_effective_iterations(config)
    };
    if (map->iterations == NULL) {
        snprintf(error, error_size, "Out of memory");
        return false;
    }

    if (config->backend == FRACTAL_BACKEND_CPU) {
        fractal_cpu_compute(config, map, cancelled);
        return true;
    }
    if (fractal_opencl_compute(config, map, error, error_size))
        return true;
    free(map->iterations);
    map->iterations = NULL;
    return false;
}

const char *fractal_save_png(const char *filename, const uint8_t *rgba,
                             size_t width, size_t height)
{
    unsigned error = lodepng_encode32_file(filename, rgba,
                                           (unsigned)width, (unsigned)height);
    return error == 0 ? NULL : lodepng_error_text(error);
}
