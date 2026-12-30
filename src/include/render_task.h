#ifndef FRACTAL_RENDER_TASK_H
#define FRACTAL_RENDER_TASK_H

#include "app_state.h"

/* Starts the requested render, unless another one is still running. */
void render_task_start_if_requested(app_state *app);

/* Shows the image of a completed render; does nothing while it is running. */
void render_task_collect(app_state *app, SDL_Renderer *renderer);

/* Waits for the running render, if any, and discards its image. */
void render_task_abandon(render_task *task);

#endif
