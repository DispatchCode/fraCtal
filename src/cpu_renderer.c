#include "include/cpu_renderer.h"

#include <math.h>

#include "include/escape_time.h"
#include "include/parallel_rows.h"

typedef struct compute_job {
    const fractal_config *config;
    const escape_map *map;
} compute_job;

/* Same function as in render_fractal.cl. */
static double smooth_iterations(double iterations, double magnitude_squared)
{
    if (!isfinite(magnitude_squared) || magnitude_squared <= 1.0)
        return iterations;
    double correction = log2(0.5 * log2(magnitude_squared));
    return isfinite(correction) ? iterations + 1.0 - correction : iterations;
}

/* Lanes past the right border are computed too, and then ignored. */
static void compute_batch(const compute_job *job, escape_batch *batch,
                          size_t first_x, double point_im)
{
    const fractal_config *config = job->config;
    const double x_span = config->x_max - config->x_min;
    const double x_steps = config->width > 1 ? (double)(config->width - 1) : 1.0;
    const double limit = (double)job->map->iteration_limit;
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

static void compute_row(void *context, size_t y)
{
    const compute_job *job = context;
    const fractal_config *config = job->config;
    const double y_span = config->y_max - config->y_min;
    const double y_steps = config->height > 1 ? (double)(config->height - 1) : 1.0;
    const double point_im = config->y_max - y_span * (double)y / y_steps;
    float *row = job->map->iterations + y * config->width;

    escape_batch batch;
    for (size_t x = 0; x < config->width; ++x) {
        size_t lane = x % ESCAPE_BATCH_SIZE;
        if (lane == 0)
            compute_batch(job, &batch, x, point_im);

        double magnitude_squared = batch.magnitude_squared[lane];
        row[x] = magnitude_squared < config->escape_radius_squared
                     ? ESCAPE_MAP_INSIDE
                     : (float)smooth_iterations(batch.iterations[lane], magnitude_squared);
    }
}

void fractal_cpu_compute(const fractal_config *config, const escape_map *map,
                         atomic_bool *cancelled)
{
    compute_job job = {.config = config, .map = map};
    parallel_rows(config->height, config->thread_count, compute_row, &job, cancelled);
}
