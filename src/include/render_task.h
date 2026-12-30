#ifndef FRACTAL_RENDER_TASK_H
#define FRACTAL_RENDER_TASK_H

#include "app_state.h"

/* Starts the pending request, if any. While another task is running it waits,
 * after cancelling the task if its image is going to be replaced. */
void render_task_start_if_requested(app_state *app);

/* Shows the image of a completed task; does nothing while it is running. */
void render_task_collect(app_state *app, SDL_Renderer *renderer);

/* Stops the running task, if any, and releases its memory. */
void render_task_destroy(render_task *task);

#endif
