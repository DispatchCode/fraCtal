#include "include/save_task.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int run_save(void *opaque)
{
    save_task *task = opaque;
    task->error = fractal_save_png(task->path, task->rgba, task->width, task->height);
    atomic_store(&task->finished, true);
    return 0;
}

static void set_state(save_task *task, save_state state)
{
    task->state = state;
    task->state_start = SDL_GetTicks();
}

static void fail(save_task *task, const char *error)
{
    free(task->rgba);
    task->rgba = NULL;
    task->error = error;
    set_state(task, SAVE_FAILED);
}

bool save_task_is_running(const save_task *task)
{
    return task->state == SAVE_RUNNING;
}

void save_task_start(save_task *task, const rendered_image *image, const char *path)
{
    if (save_task_is_running(task))
        return;
    if (image->rgba == NULL) {
        fail(task, "there is no image yet");
        return;
    }

    size_t size = image->width * image->height * 4;
    task->rgba = malloc(size);
    if (task->rgba == NULL) {
        fail(task, "out of memory");
        return;
    }
    memcpy(task->rgba, image->rgba, size);
    task->width = image->width;
    task->height = image->height;
    snprintf(task->path, sizeof(task->path), "%s", path);

    atomic_store(&task->finished, false);
    task->thread = SDL_CreateThread(run_save, "fractal-save", task);
    if (task->thread == NULL)
        fail(task, SDL_GetError());
    else
        set_state(task, SAVE_RUNNING);
}

void save_task_collect(save_task *task)
{
    if (!save_task_is_running(task) || !atomic_load(&task->finished))
        return;
    SDL_WaitThread(task->thread, NULL);
    task->thread = NULL;
    if (task->error != NULL) {
        fail(task, task->error);
        return;
    }
    free(task->rgba);
    task->rgba = NULL;
    set_state(task, SAVE_COMPLETED);
}

double save_task_seconds(const save_task *task)
{
    return (SDL_GetTicks() - task->state_start) / 1000.0;
}
