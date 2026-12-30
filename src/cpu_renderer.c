#include "include/cpu_renderer.h"

#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

#include "include/escape_time.h"

#define ROWS_PER_TASK 8

typedef struct render_job {
    const fractal_config *config;
    uint8_t *rgba;
    size_t iteration_limit;
    atomic_size_t next_row;
} render_job;

static uint8_t clamp_channel(double value)
{
    if (!(value > 0.0))
        return 0;
    return value >= 255.0 ? 255 : (uint8_t)value;
}

static double interpolate(double start, double end, double amount)
{
    return start + (end - start) * amount;
}

static void write_pixel(uint8_t *pixel, double r, double g, double b)
{
    pixel[0] = clamp_channel(r);
    pixel[1] = clamp_channel(g);
    pixel[2] = clamp_channel(b);
    pixel[3] = 255;
}

/* Fractional iteration count, which removes the visible color bands. */
static double smooth_iterations(double iterations, double magnitude_squared)
{
    if (!isfinite(magnitude_squared) || magnitude_squared <= 1.0)
        return iterations;
    double log_magnitude = 0.5 * log(magnitude_squared);
    double correction = log(log_magnitude / log(2.0)) / log(2.0);
    return isfinite(correction) ? iterations + 1.0 - correction : iterations;
}

static void color_by_iterations(const render_job *job, uint8_t *pixel,
                                double iterations, double magnitude_squared)
{
    const iteration_palette *palette = &job->config->gradient;
    if (magnitude_squared < job->config->escape_radius_squared) {
        write_pixel(pixel, palette->inside.r, palette->inside.g, palette->inside.b);
        return;
    }

    double amount = smooth_iterations(iterations, magnitude_squared) /
                    (double)job->iteration_limit;
    write_pixel(pixel,
                interpolate(palette->outer.r, palette->edge.r, amount),
                interpolate(palette->outer.g, palette->edge.g, amount),
                interpolate(palette->outer.b, palette->edge.b, amount));
}

/* Iterations span orders of magnitude, so the curve works on their logarithm:
 * progress goes from 0 at the first green iteration to 1 at the limit. */
static double green_channel(const axis_palette *palette, double iterations, double limit)
{
    double first = fmax((double)palette->green_from_iteration, 1.0);
    if (iterations <= first)
        return 0.0;
    double progress = iterations < limit ? log(iterations / first) / log(limit / first) : 1.0;
    double peak = 4.0 * progress * (1.0 - progress);
    return (double)palette->green_intensity * peak +
           (double)palette->green_minimum * progress;
}

static void color_by_position(const render_job *job, uint8_t *pixel, size_t x, size_t y,
                              double iterations, double magnitude_squared)
{
    const fractal_config *config = job->config;
    const axis_palette *palette = &config->axis;
    double limit = (double)job->iteration_limit;
    bool escaped = magnitude_squared >= config->escape_radius_squared;
    double smoothed = escaped ? smooth_iterations(iterations, magnitude_squared) : limit;

    double red = palette->red_left + (palette->red_right - palette->red_left) *
                 (double)x / (double)config->width;
    double blue = palette->blue_top + (palette->blue_bottom - palette->blue_top) *
                  (double)y / (double)config->height;
    double green = green_channel(palette, smoothed, limit);

    double fade = 1.0;
    if (palette->fade_near_set) {
        double fraction = iterations / limit;
        fade = 1.0 - fraction * fraction;
    }
    write_pixel(pixel, red * fade, green, blue * fade);
}

/* Lanes past the right border are computed too, and then ignored. */
static void compute_batch(const render_job *job, escape_batch *batch,
                          size_t first_x, double point_im)
{
    const fractal_config *config = job->config;
    const double x_span = config->x_max - config->x_min;
    const double x_steps = config->width > 1 ? (double)(config->width - 1) : 1.0;
    const double limit = (double)job->iteration_limit;
    const bool is_julia = config->kind == FRACTAL_JULIA;

    for (size_t i = 0; i < ESCAPE_BATCH_SIZE; ++i) {
        double point_re = config->x_min + x_span * (double)(first_x + i) / x_steps;
        batch->z_re[i] = is_julia ? point_re : 0.0;
        batch->z_im[i] = is_julia ? point_im : 0.0;
        batch->c_re[i] = is_julia ? config->julia_re : point_re;
        batch->c_im[i] = is_julia ? config->julia_im : point_im;
    }
    if (is_julia)
        escape_time_julia(batch, limit, config->escape_radius_squared);
    else
        escape_time_mandelbrot(batch, limit, config->escape_radius_squared);
}

static void render_row(const render_job *job, size_t y)
{
    const fractal_config *config = job->config;
    const double y_span = config->y_max - config->y_min;
    const double y_steps = config->height > 1 ? (double)(config->height - 1) : 1.0;
    const double point_im = config->y_max - y_span * (double)y / y_steps;
    uint8_t *row = job->rgba + 4 * y * config->width;

    escape_batch batch;
    for (size_t x = 0; x < config->width; ++x) {
        size_t lane = x % ESCAPE_BATCH_SIZE;
        if (lane == 0)
            compute_batch(job, &batch, x, point_im);

        if (config->color_mode == FRACTAL_COLOR_AXIS_GRADIENT)
            color_by_position(job, row + 4 * x, x, y, batch.iterations[lane],
                              batch.magnitude_squared[lane]);
        else
            color_by_iterations(job, row + 4 * x, batch.iterations[lane],
                                batch.magnitude_squared[lane]);
    }
}

/* Every thread takes the next free block of rows until none is left. */
static void *render_rows(void *opaque)
{
    render_job *job = opaque;
    const size_t height = job->config->height;

    for (;;) {
        size_t first = atomic_fetch_add_explicit(&job->next_row, ROWS_PER_TASK,
                                                 memory_order_relaxed);
        if (first >= height)
            return NULL;
        size_t end = height - first < ROWS_PER_TASK ? height : first + ROWS_PER_TASK;
        for (size_t y = first; y < end; ++y)
            render_row(job, y);
    }
}

uint8_t *fractal_cpu_render(const fractal_config *config,
                            char *error, size_t error_size)
{
    /* The calling thread renders too, so it needs one helper less. */
    const size_t helper_count = config->thread_count - 1;
    uint8_t *rgba = malloc(config->width * config->height * 4);
    pthread_t *helpers = malloc((helper_count + 1) * sizeof(*helpers));
    if (rgba == NULL || helpers == NULL) {
        snprintf(error, error_size, "Out of memory");
        free(helpers);
        free(rgba);
        return NULL;
    }

    render_job job = {
        .config = config,
        .rgba = rgba,
        .iteration_limit = fractal_effective_iterations(config)
    };
    atomic_init(&job.next_row, 0);

    size_t started = 0;
    while (started < helper_count &&
           pthread_create(&helpers[started], NULL, render_rows, &job) == 0)
        ++started;
    render_rows(&job);
    for (size_t i = 0; i < started; ++i)
        pthread_join(helpers[i], NULL);

    free(helpers);
    return rgba;
}
