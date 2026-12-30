#include "include/gui.h"

#include <SDL.h>
#include <nuklear.h>
#include <nuklear_sdl_renderer.h>
#include <stdio.h>
#include <stdlib.h>

#include "include/app_state.h"
#include "include/gui_panel.h"
#include "include/gui_preview.h"
#include "include/gui_widgets.h"
#include "include/opencl_renderer.h"
#include "include/render_task.h"
#include "include/save_task.h"

/* Longest wait for an event before drawing a new frame, in milliseconds. */
#define IDLE_WAIT 100
#define BUSY_WAIT 10

typedef struct gui_window {
    SDL_Window *window;
    SDL_Renderer *renderer;
    struct nk_context *ctx;
    SDL_Cursor *hand_cursor; /* NULL if the system does not provide it */
} gui_window;

static bool report_sdl_error(const char *action)
{
    fprintf(stderr, "%s failed: %s\n", action, SDL_GetError());
    return false;
}

static bool load_font(struct nk_context *ctx)
{
    struct nk_font_atlas *atlas;
    nk_sdl_font_stash_begin(&atlas);
    struct nk_font *font = nk_font_atlas_add_default(atlas, 16.0f, NULL);
    nk_sdl_font_stash_end();
    if (font == NULL)
        return false;
    nk_style_set_font(ctx, &font->handle);
    return true;
}

/* On failure the caller closes what has been opened so far. */
static bool open_window(gui_window *gui)
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0)
        return report_sdl_error("SDL initialization");

    gui->window = SDL_CreateWindow("fraCtal", SDL_WINDOWPOS_CENTERED,
                                   SDL_WINDOWPOS_CENTERED, 1440, 900,
                                   SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (gui->window == NULL)
        return report_sdl_error("Window creation");
    SDL_SetWindowMinimumSize(gui->window, 800, 480);

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    gui->renderer = SDL_CreateRenderer(gui->window, -1,
                                       SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (gui->renderer == NULL)
        gui->renderer = SDL_CreateRenderer(gui->window, -1, SDL_RENDERER_SOFTWARE);
    if (gui->renderer == NULL)
        return report_sdl_error("Renderer creation");

    gui->ctx = nk_sdl_init(gui->window, gui->renderer);
    if (gui->ctx == NULL || !load_font(gui->ctx)) {
        fprintf(stderr, "Nuklear initialization failed\n");
        return false;
    }
    widget_apply_style(gui->ctx);
    gui->hand_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    SDL_StartTextInput();
    return true;
}

static void close_window(gui_window *gui)
{
    if (gui->hand_cursor != NULL)
        SDL_FreeCursor(gui->hand_cursor);
    if (gui->ctx != NULL)
        nk_sdl_shutdown();
    if (gui->renderer != NULL)
        SDL_DestroyRenderer(gui->renderer);
    if (gui->window != NULL)
        SDL_DestroyWindow(gui->window);
    SDL_Quit();
}

static void init_app(app_state *app)
{
    fractal_config_defaults(&app->config);
    app->config.thread_count = (size_t)SDL_clamp(SDL_GetCPUCount(), 1, MAX_CPU_THREADS);
    snprintf(app->fields.save_path, sizeof(app->fields.save_path), "mandelbrot.png");
    app->request = REQUEST_RENDER;
}

static void destroy_app(app_state *app)
{
    render_task_destroy(&app->task);
    if (app->image.texture != NULL)
        SDL_DestroyTexture(app->image.texture);
    free(app->image.rgba);
    fractal_opencl_shutdown();
}

/* Sleeps until there is something to do, instead of redrawing continuously. */
static void wait_for_activity(const app_state *app)
{
    if (app->request != REQUEST_NONE && app->task.thread == NULL)
        return;
    bool busy = app->task.thread != NULL || save_task_is_running(&app->save);
    SDL_WaitEventTimeout(NULL, busy ? BUSY_WAIT : IDLE_WAIT);
}

static void process_events(app_state *app, struct nk_context *ctx)
{
    SDL_Event event;
    nk_input_begin(ctx);
    while (SDL_PollEvent(&event)) {
        nk_sdl_handle_event(&event);
        preview_handle_event(app, &event);
        if (event.type == SDL_QUIT ||
            (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE))
            app->quit_requested = true;
        /* Nuklear misses a click pressed and released in the same frame:
         * leave the release to the next one. */
        if (event.type == SDL_MOUSEBUTTONDOWN)
            break;
    }
    nk_input_end(ctx);
}

static void update_cursor(const app_state *app, SDL_Cursor *hand_cursor)
{
    SDL_Cursor *wanted = hand_cursor != NULL && preview_contains_mouse(app)
                             ? hand_cursor : SDL_GetDefaultCursor();
    if (SDL_GetCursor() != wanted)
        SDL_SetCursor(wanted);
}

static void draw_frame(app_state *app, const gui_window *gui)
{
    int width, height;
    SDL_GetWindowSize(gui->window, &width, &height);
    preview_draw(app, gui->renderer, width, height);
    update_cursor(app, gui->hand_cursor);
    panel_draw(app, gui->ctx, height);
    nk_sdl_render(NK_ANTI_ALIASING_ON);
    SDL_RenderPresent(gui->renderer);
}

int fractal_gui_run(void)
{
    gui_window gui = {0};
    if (!open_window(&gui)) {
        close_window(&gui);
        return EXIT_FAILURE;
    }

    app_state app = {0};
    init_app(&app);
    /* Closing the window never leaves an incomplete file. */
    while (!app.quit_requested || save_task_is_running(&app.save)) {
        process_events(&app, gui.ctx);
        save_task_collect(&app.save);
        render_task_collect(&app, gui.renderer);
        render_task_start_if_requested(&app);
        draw_frame(&app, &gui);
        wait_for_activity(&app);
    }

    destroy_app(&app);
    close_window(&gui);
    return EXIT_SUCCESS;
}
