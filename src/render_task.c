#include "include/render_task.h"

#include <stdio.h>
#include <stdlib.h>

static task_outcome execute(render_task *task)
{
    if (task->request == REQUEST_RENDER) {
        free(task->map.iterations);
        task->map.iterations = NULL;
        if (!fractal_compute(&task->config, &task->map, &task->cancelled,
                             task->error, sizeof(task->error)))
            return TASK_FAILED;
        if (atomic_load(&task->cancelled)) {
            free(task->map.iterations);
            task->map.iterations = NULL;
            return TASK_CANCELLED;
        }
    }
    task->rgba = fractal_colorize(&task->config.colors, &task->map,
                                  task->config.thread_count);
    if (task->rgba != NULL)
        return TASK_COMPLETED;
    snprintf(task->error, sizeof(task->error), "Out of memory");
    return TASK_FAILED;
}

static int run_task(void *opaque)
{
    render_task *task = opaque;
    Uint64 start = SDL_GetPerformanceCounter();
    task->outcome = execute(task);
    task->seconds = (double)(SDL_GetPerformanceCounter() - start) /
                    (double)SDL_GetPerformanceFrequency();
    atomic_store(&task->finished, true);
    return 0;
}

static void prepare_render(app_state *app)
{
    size_t scale = fractal_resolution_scale(&app->config);
    app->task.config = app->config;
    app->task.config.width *= scale;
    app->task.config.height *= scale;
    app->has_unapplied_changes = false;
    snprintf(app->status, sizeof(app->status), "Rendering...");
}

void render_task_start_if_requested(app_state *app)
{
    render_task *task = &app->task;
    if (app->request == REQUEST_NONE)
        return;
    if (task->thread != NULL) {
        if (app->request == REQUEST_RENDER)
            atomic_store(&task->cancelled, true);
        return;
    }

    /* Without a map there is nothing to color: compute it first. */
    task->request = task->map.iterations != NULL ? app->request : REQUEST_RENDER;
    app->request = REQUEST_NONE;
    if (task->request == REQUEST_RENDER)
        prepare_render(app);
    else
        task->config.colors = app->config.colors;

    atomic_store(&task->finished, false);
    atomic_store(&task->cancelled, false);
    task->thread = SDL_CreateThread(run_task, "fractal-render", task);
    if (task->thread == NULL)
        snprintf(app->status, sizeof(app->status),
                 "Could not start the render thread: %s", SDL_GetError());
}

static bool resize_texture(rendered_image *image, SDL_Renderer *renderer,
                           size_t width, size_t height)
{
    if (image->texture != NULL && image->width == width && image->height == height)
        return true;
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                             SDL_TEXTUREACCESS_STATIC,
                                             (int)width, (int)height);
    if (texture == NULL)
        return false;
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
    if (image->texture != NULL)
        SDL_DestroyTexture(image->texture);
    image->texture = texture;
    return true;
}

/* Takes ownership of rgba. The previous image stays if there is an error. */
static bool replace_image(rendered_image *image, SDL_Renderer *renderer,
                          uint8_t *rgba, size_t width, size_t height)
{
    if (!resize_texture(image, renderer, width, height)) {
        free(rgba);
        return false;
    }
    SDL_UpdateTexture(image->texture, NULL, rgba, (int)(width * 4));
    free(image->rgba);
    image->rgba = rgba;
    image->width = width;
    image->height = height;
    return true;
}

static void show_result(app_state *app, SDL_Renderer *renderer)
{
    render_task *task = &app->task;
    const fractal_config *config = &task->config;
    uint8_t *rgba = task->rgba;
    task->rgba = NULL;

    if (!replace_image(&app->image, renderer, rgba, task->map.width, task->map.height))
        snprintf(app->status, sizeof(app->status),
                 "Could not display the image: %s", SDL_GetError());
    else if (task->request == REQUEST_RENDER)
        snprintf(app->status, sizeof(app->status), "Rendered %zu x %zu on %s in %.2f s",
                 config->width, config->height,
                 config->backend == FRACTAL_BACKEND_OPENCL ? "GPU" : "CPU",
                 task->seconds);
}

void render_task_collect(app_state *app, SDL_Renderer *renderer)
{
    render_task *task = &app->task;
    if (task->thread == NULL || !atomic_load(&task->finished))
        return;
    SDL_WaitThread(task->thread, NULL);
    task->thread = NULL;

    if (task->outcome == TASK_COMPLETED)
        show_result(app, renderer);
    else if (task->outcome == TASK_FAILED)
        snprintf(app->status, sizeof(app->status), "Render failed: %s", task->error);
}

void render_task_destroy(render_task *task)
{
    if (task->thread != NULL) {
        atomic_store(&task->cancelled, true);
        SDL_WaitThread(task->thread, NULL);
        task->thread = NULL;
    }
    free(task->rgba);
    free(task->map.iterations);
    task->rgba = NULL;
    task->map.iterations = NULL;
}
