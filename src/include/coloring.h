#ifndef FRACTAL_COLORING_H
#define FRACTAL_COLORING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "escape_map.h"

typedef enum color_mode {
    COLOR_BY_SPEED,   /* gradient: how fast a point escapes */
    COLOR_BY_POSITION /* where the point is, plus a glow near the set */
} color_mode;

typedef struct rgb_color {
    uint8_t r, g, b;
} rgb_color;

typedef struct speed_palette {
    rgb_color far;  /* points that escape immediately */
    rgb_color near; /* points that escape at the iteration limit */
    rgb_color inside;
} speed_palette;

/* The background is the sum of a horizontal and a vertical gradient. */
typedef struct position_palette {
    rgb_color left, right;
    rgb_color top, bottom;
    rgb_color glow; /* added to the points near the set */
    rgb_color inside;
} position_palette;

typedef struct color_settings {
    color_mode mode;
    speed_palette speed;
    position_palette position;
    size_t glow_from_iteration;
    bool darken_near_set;
} color_settings;

/* Returns width * height RGBA pixels to be released with free(), or NULL. */
uint8_t *fractal_colorize(const color_settings *settings, const escape_map *map,
                          size_t thread_count);

#endif
