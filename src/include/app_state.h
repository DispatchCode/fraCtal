#ifndef FRACTAL_APP_STATE_H
#define FRACTAL_APP_STATE_H

#include <SDL.h>
#include <stdbool.h>
#include <stdint.h>

#include "mandelbrot.h"

#define PANEL_WIDTH 390
#define PANEL_MARGIN 10
#define MAX_CPU_THREADS 256

/* The image on screen: the pixels are kept to export them as PNG. */
typedef struct rendered_image {
    uint8_t *rgba;
    size_t width, height;
    SDL_Texture *texture;
} rendered_image;

/* Render running in the background. The worker thread owns every field but
 * thread until it sets finished. */
typedef struct render_task {
    SDL_Thread *thread; /* NULL when idle */
    SDL_atomic_t finished;
    fractal_config config;
    uint8_t *rgba; /* NULL if the render failed */
    double seconds;
    char error[128];
} render_task;

/* Text being typed in the panel; it is rebuilt from the configuration
 * whenever the field is not being edited. */
typedef struct panel_fields {
    char outer_hex[7], edge_hex[7], inside_hex[7];
    char x_min[32], x_max[32], y_min[32], y_max[32];
    char julia_re[32], julia_im[32];
    char save_path[512];
} panel_fields;

/* Only the main thread accesses this, except for task (see above). */
typedef struct app_state {
    fractal_config config;
    rendered_image image;
    render_task task;
    panel_fields fields;
    char status[640];

    bool render_requested;
    bool has_unapplied_changes; /* settings edited since the last render */

    SDL_Rect image_rect; /* where the image is drawn in the window */
    bool dragging_image;
} app_state;

#endif
