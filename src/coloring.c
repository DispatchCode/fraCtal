#include "include/coloring.h"

#include <math.h>
#include <stdlib.h>

#include "include/parallel_rows.h"

typedef struct color3 {
    float r, g, b;
} color3;

typedef struct coloring_job {
    const color_settings *settings;
    const escape_map *map;
    uint8_t *rgba;
} coloring_job;

static color3 to_color3(rgb_color color)
{
    return (color3) {color.r, color.g, color.b};
}

static color3 blend(rgb_color from, rgb_color to, float amount)
{
    return (color3) {
        (float)from.r + (float)(to.r - from.r) * amount,
        (float)from.g + (float)(to.g - from.g) * amount,
        (float)from.b + (float)(to.b - from.b) * amount
    };
}

/* Returns color + other * amount. */
static color3 add_scaled(color3 color, color3 other, float amount)
{
    return (color3) {
        color.r + other.r * amount,
        color.g + other.g * amount,
        color.b + other.b * amount
    };
}

static uint8_t clamp_channel(float value)
{
    return (uint8_t)fminf(fmaxf(value, 0.0f), 255.0f);
}

static void write_pixel(uint8_t *pixel, color3 color)
{
    pixel[0] = clamp_channel(color.r);
    pixel[1] = clamp_channel(color.g);
    pixel[2] = clamp_channel(color.b);
    pixel[3] = 255;
}

static void color_row_by_speed(const coloring_job *job, const float *iterations,
                               uint8_t *pixels)
{
    const speed_palette *palette = &job->settings->speed;
    const float limit = (float)job->map->iteration_limit;

    for (size_t x = 0; x < job->map->width; ++x) {
        bool inside = iterations[x] == ESCAPE_MAP_INSIDE;
        write_pixel(pixels + 4 * x,
                    inside ? to_color3(palette->inside)
                           : blend(palette->far, palette->near, iterations[x] / limit));
    }
}

/* The glow fades in from the first iteration, peaks halfway and fades out at
 * the limit. Iterations span orders of magnitude: "halfway" is logarithmic. */
static float glow_strength(float iterations, float first, float inverse_log_range)
{
    if (iterations <= first)
        return 0.0f;
    float progress = fminf(logf(iterations / first) * inverse_log_range, 1.0f);
    return 4.0f * progress * (1.0f - progress);
}

static void color_row_by_position(const coloring_job *job, const float *iterations,
                                  uint8_t *pixels, size_t y)
{
    const position_palette *palette = &job->settings->position;
    const escape_map *map = job->map;
    const float limit = (float)map->iteration_limit;
    const float first = fmaxf((float)job->settings->glow_from_iteration, 1.0f);
    const float inverse_log_range = first < limit ? 1.0f / logf(limit / first) : 0.0f;
    const color3 inside = to_color3(palette->inside);
    const color3 glow = to_color3(palette->glow);
    const color3 vertical = blend(palette->top, palette->bottom,
                                  (float)y / (float)map->height);

    for (size_t x = 0; x < map->width; ++x) {
        if (iterations[x] == ESCAPE_MAP_INSIDE) {
            write_pixel(pixels + 4 * x, inside);
            continue;
        }
        color3 horizontal = blend(palette->left, palette->right,
                                  (float)x / (float)map->width);
        color3 background = add_scaled(horizontal, vertical, 1.0f);

        float fraction = iterations[x] / limit;
        float light = job->settings->darken_near_set ? 1.0f - fraction * fraction : 1.0f;
        color3 color = add_scaled((color3) {0}, background, light);
        write_pixel(pixels + 4 * x,
                    add_scaled(color, glow,
                               glow_strength(iterations[x], first, inverse_log_range)));
    }
}

static void color_row(void *context, size_t y)
{
    const coloring_job *job = context;
    const float *iterations = job->map->iterations + y * job->map->width;
    uint8_t *pixels = job->rgba + 4 * y * job->map->width;

    if (job->settings->mode == COLOR_BY_SPEED)
        color_row_by_speed(job, iterations, pixels);
    else
        color_row_by_position(job, iterations, pixels, y);
}

uint8_t *fractal_colorize(const color_settings *settings, const escape_map *map,
                          size_t thread_count)
{
    uint8_t *rgba = malloc(map->width * map->height * 4);
    if (rgba != NULL) {
        coloring_job job = {.settings = settings, .map = map, .rgba = rgba};
        parallel_rows(map->height, thread_count, color_row, &job, NULL);
    }
    return rgba;
}
