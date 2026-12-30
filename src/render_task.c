#include "include/render_task.h"

#include <stdio.h>
#include <stdlib.h>

static int run_task(void *opaque)
{
    render_task *task = opaque;
    Uint64 start = SDL_GetPerformanceCounter();
    task->rgba = fractal_render(&task->config, task->error, sizeof(task->error));
    task->seconds = (double)(SDL_GetPerformanceCounter() - start) /
                    (double)SDL_GetPerformanceFrequency();
    SDL_AtomicSet(&task->finished, 1);
    return 0;
}

void render_task_start_if_requested(app_state *app)
{
    render_task *task = &app->task;
    if (!app->render_requested || task->thread != NULL)
        return;
    app->render_requested = false;
    app->has_unapplied_changes = false;

    size_t scale = fractal_resolution_scale(&app->config);
    task->config = app->config;
    task->config.width *= scale;
    task->config.height *= scale;
    task->rgba = NULL;
    SDL_AtomicSet(&task->finished, 0);

    snprintf(app->status, sizeof(app->status), "Rendering...");
    task->thread = SDL_CreateThread(run_task, "fractal-render", task);
    if (task->thread == NULL)
        snprintf(app->status, sizeof(app->status),
                 "Could not start the render thread: %s", SDL_GetError());
}

/* The previous image stays on screen if the texture cannot be created. */
static bool replace_image(rendered_image *image, SDL_Renderer *renderer,
                          uint8_t *rgba, size_t width, size_t height)
{
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                             SDL_TEXTUREACCESS_STATIC,
                                             (int)width, (int)height);
    if (texture == NULL)
        return false;
    SDL_UpdateTexture(texture, NULL, rgba, (int)(width * 4));
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);

    if (image->texture != NULL)
        SDL_DestroyTexture(image->texture);
    free(image->rgba);
    *image = (rendered_image) {
        .rgba = rgba, .width = width, .height = height, .texture = texture
    };
    return true;
}

void render_task_collect(app_state *app, SDL_Renderer *renderer)
{
    render_task *task = &app->task;
    if (task->thread == NULL || !SDL_AtomicGet(&task->finished))
        return;
    SDL_WaitThread(task->thread, NULL);
    task->thread = NULL;

    const fractal_config *config = &task->config;
    if (task->rgba == NULL) {
        snprintf(app->status, sizeof(app->status), "Render failed: %s", task->error);
    } else if (!replace_image(&app->image, renderer, task->rgba,
                              config->width, config->height)) {
        snprintf(app->status, sizeof(app->status),
                 "Could not display the image: %s", SDL_GetError());
        free(task->rgba);
    } else {
        snprintf(app->status, sizeof(app->status),
                 "Rendered %zu x %zu on %s in %.2f s",
                 config->width, config->height,
                 config->backend == FRACTAL_BACKEND_OPENCL ? "GPU" : "CPU",
                 task->seconds);
    }
    task->rgba = NULL;
}

void render_task_abandon(render_task *task)
{
    if (task->thread == NULL)
        return;
    SDL_WaitThread(task->thread, NULL);
    task->thread = NULL;
    free(task->rgba);
    task->rgba = NULL;
}
