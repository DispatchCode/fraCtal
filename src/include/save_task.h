#ifndef FRACTAL_SAVE_TASK_H
#define FRACTAL_SAVE_TASK_H

#include "app_state.h"

bool save_task_is_running(const save_task *task);

/* Starts writing the image to a PNG file, unless a save is already running. It
 * works on a copy, so the image can change in the meantime. */
void save_task_start(save_task *task, const rendered_image *image, const char *path);

/* Updates the state when the file is complete; call it once per frame. */
void save_task_collect(save_task *task);

/* Seconds since the current state began. */
double save_task_seconds(const save_task *task);

#endif
