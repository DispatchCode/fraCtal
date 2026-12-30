#ifndef FRACTAL_APP_STATE_H
#define FRACTAL_APP_STATE_H

#include <SDL.h>
#include <stdatomic.h>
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

typedef enum render_request {
    REQUEST_NONE,
    REQUEST_COLORS, /* color the current map again */
    REQUEST_RENDER  /* compute a new map, then color it */
} render_request;

typedef enum task_outcome {
    TASK_COMPLETED,
    TASK_CANCELLED,
    TASK_FAILED
} task_outcome;

/* Work done in the background. While finished is false the worker thread owns
 * every field, except for thread and cancelled. */
typedef struct render_task {
    SDL_Thread *thread; /* NULL when idle */
    atomic_bool finished;
    atomic_bool cancelled;
    render_request request;
    fractal_config config;
    escape_map map; /* kept after the task, to change colors quickly */
    uint8_t *rgba;
    double seconds;
    task_outcome outcome;
    char error[128];
} render_task;

typedef enum save_state {
    SAVE_IDLE,
    SAVE_RUNNING,
    SAVE_COMPLETED,
    SAVE_FAILED
} save_state;

/* PNG file written in the background. While finished is false the worker
 * thread owns rgba and error; the rest does not change until then. */
typedef struct save_task {
    SDL_Thread *thread;
    atomic_bool finished;
    save_state state;
    Uint32 state_start; /* SDL ticks */
    uint8_t *rgba;
    size_t width, height;
    char path[512];
    const char *error;
} save_task;

/* Text being typed in the panel; it is rebuilt from the configuration
 * whenever the field is not being edited. */
typedef struct panel_fields {
    char x_min[32], x_max[32], y_min[32], y_max[32];
    char julia_re[32], julia_im[32];
    char save_path[512];
} panel_fields;

/* Only the main thread accesses this, except for the two tasks (see above). */
typedef struct app_state {
    fractal_config config;
    rendered_image image;
    render_task task;
    save_task save;
    panel_fields fields;
    char status[640];

    render_request request;
    bool quit_requested; /* the window closes when no file is being saved */
    bool has_unapplied_changes; /* settings edited since the last render */

    SDL_Rect image_rect; /* where the image is drawn in the window */
    bool dragging_image;
} app_state;

#endif
