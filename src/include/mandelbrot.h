#ifndef FRACTAL_MANDELBROT_H
#define FRACTAL_MANDELBROT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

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

typedef enum fractal_color_mode {
    FRACTAL_COLOR_ITERATION_GRADIENT,
    FRACTAL_COLOR_AXIS_GRADIENT
} fractal_color_mode;

typedef struct rgb_color {
    uint8_t r, g, b;
} rgb_color;

/* FRACTAL_COLOR_ITERATION_GRADIENT: the iteration count picks the color. */
typedef struct iteration_palette {
    rgb_color outer;  /* points that escape immediately */
    rgb_color edge;   /* points that escape at the iteration limit */
    rgb_color inside; /* points that never escape */
} iteration_palette;

/* FRACTAL_COLOR_AXIS_GRADIENT: red follows x, blue follows y, green follows
 * the iteration count. Channel values range from 0 to 255.
 *
 * Green fades in from green_from_iteration, peaks at green_intensity and fades
 * out to green_minimum at the iteration limit. */
typedef struct axis_palette {
    double red_left, red_right;
    double blue_top, blue_bottom;
    size_t green_from_iteration; /* green is 0 up to this count */
    size_t green_intensity;
    size_t green_minimum;
    bool fade_near_set;          /* darken red and blue as iterations grow */
} axis_palette;

typedef struct fractal_config {
    fractal_backend backend;
    size_t thread_count; /* CPU backend only */

    fractal_kind kind;
    double julia_re, julia_im;

    double x_min, x_max;
    double y_min, y_max;

    size_t width, height;
    size_t max_iterations;
    double escape_radius_squared;
    bool adaptive_iterations;
    bool adaptive_resolution;

    fractal_color_mode color_mode;
    iteration_palette gradient;
    axis_palette axis;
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

/* Returns width * height RGBA pixels to be released with free(), or NULL
 * after writing the reason to error. */
uint8_t *fractal_render(const fractal_config *config,
                        char *error, size_t error_size);

/* Returns NULL on success, otherwise a description of the error. */
const char *fractal_save_png(const char *filename, const uint8_t *rgba,
                             size_t width, size_t height);

#endif
