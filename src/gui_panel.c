#include "include/gui_panel.h"

#include <stdio.h>
#include <string.h>

#include "include/gui_widgets.h"
#include "include/save_task.h"

#define ROW_HEIGHT 26.0f
#define PREVIEW_HEIGHT 44.0f
#define FOOTER_HEIGHT 131.0f
#define SAVED_MESSAGE_SECONDS 6.0
#define SHORT_PATH_LENGTH 20
#define LENGTH(array) (sizeof(array) / sizeof((array)[0]))

typedef struct speed_preset {
    const char *name;
    speed_palette palette;
} speed_preset;

typedef struct position_preset {
    const char *name;
    position_palette palette;
} position_preset;

/* The colors left out are black. */
static const speed_preset SPEED_PRESETS[] = {
    {"Ocean", {.far = {12, 38, 180}, .near = {255, 220, 48}}},
    {"Fire", {.far = {60, 0, 0}, .near = {255, 210, 60}}},
    {"Forest", {.far = {6, 48, 40}, .near = {214, 255, 120}}},
    {"Ink", {.far = {245, 245, 240}, .near = {20, 20, 30}}}
};

static const position_preset POSITION_PRESETS[] = {
    {"Classic", {.right = {255, 0, 0}, .bottom = {0, 0, 255}, .glow = {0, 160, 0}}},
    {"Sunset", {.left = {50, 10, 70}, .right = {190, 50, 40},
                .bottom = {60, 40, 0}, .glow = {150, 170, 90}}},
    {"Aurora", {.left = {0, 20, 50}, .right = {40, 0, 80},
                .bottom = {0, 50, 60}, .glow = {60, 220, 140}}},
    {"Night", {.left = {6, 10, 28}, .right = {14, 22, 52},
               .bottom = {8, 10, 24}, .glow = {240, 200, 120}}}
};

/* Collapsible section; when it returns true, close it with nk_tree_pop(). */
static bool begin_section(struct nk_context *ctx, const char *title,
                          enum nk_collapse_states initial_state)
{
    return nk_tree_push_hashed(ctx, NK_TREE_TAB, title, initial_state,
                               title, nk_strlen(title), 0);
}

static int available_cpus(void)
{
    int count = SDL_GetCPUCount();
    return SDL_clamp(count, 1, MAX_CPU_THREADS);
}

/* The section functions return true if a setting has been changed. */

static bool cpu_settings(struct nk_context *ctx, fractal_config *config)
{
    size_t cpus = (size_t)available_cpus();
    widget_row(ctx, 2);
    bool changed = widget_count(ctx, "Threads", &config->thread_count, 1, (int)cpus, 1);
    if (widget_button(ctx, "Use all", false) && config->thread_count != cpus) {
        config->thread_count = cpus;
        changed = true;
    }
    widget_help(ctx, "How many parts of the image are computed at the same time. "
                     "Use fewer threads to keep the computer free for other programs.");
    return changed;
}

static bool engine_section(struct nk_context *ctx, fractal_config *config)
{
    char gpu_description[128];
    bool gpu_available = fractal_backend_available(FRACTAL_BACKEND_OPENCL, gpu_description,
                                                   sizeof(gpu_description));
    if (!gpu_available) {
        widget_note(ctx, gpu_description);
        return cpu_settings(ctx, config);
    }

    int backend = config->backend;
    widget_row(ctx, 2);
    bool changed = widget_switch(ctx, "CPU", "GPU", &backend);
    widget_help(ctx, "Where the fractal is computed. The image is practically the same: "
                     "try both and compare the time shown at the bottom.");
    config->backend = (fractal_backend)backend;

    if (config->backend == FRACTAL_BACKEND_CPU)
        changed |= cpu_settings(ctx, config);
    else
        widget_note(ctx, gpu_description);
    return changed;
}

static bool fractal_section(struct nk_context *ctx, fractal_config *config,
                            panel_fields *fields)
{
    int kind = config->kind;
    widget_row(ctx, 2);
    bool changed = widget_switch(ctx, "Mandelbrot", "Julia", &kind);
    widget_help(ctx, "Both repeat z = z*z + c. In Mandelbrot c is the point of the image; "
                     "in Julia c is fixed, and every value draws a different shape.");
    config->kind = (fractal_kind)kind;

    if (config->kind == FRACTAL_JULIA) {
        widget_labeled_row(ctx, 110.0f, 1);
        changed |= widget_coordinate(ctx, "c, real", fields->julia_re,
                                     sizeof(fields->julia_re), &config->julia_re);
        widget_help(ctx, "Real part of c. Small changes can transform the shape: "
                         "try -0.4 with imaginary part 0.6.");
        widget_labeled_row(ctx, 110.0f, 1);
        changed |= widget_coordinate(ctx, "c, imaginary", fields->julia_im,
                                     sizeof(fields->julia_im), &config->julia_im);
        widget_help(ctx, "Imaginary part of c. The most interesting shapes have c near "
                         "the border of the Mandelbrot set.");
    }
    return changed;
}

static bool speed_colors(struct nk_context *ctx, speed_palette *palette)
{
    bool changed = false;
    widget_row(ctx, (int)LENGTH(SPEED_PRESETS));
    for (size_t i = 0; i < LENGTH(SPEED_PRESETS); ++i) {
        if (widget_button(ctx, SPEED_PRESETS[i].name, false)) {
            *palette = SPEED_PRESETS[i].palette;
            changed = true;
        }
    }
    widget_help(ctx, "Ready-made colors. Pick one, then adjust it below.");

    widget_color_preview(ctx, PREVIEW_HEIGHT / 2.0f, palette->far, palette->near,
                         palette->near, palette->far);
    widget_labeled_row(ctx, 56.0f, 2);
    changed |= widget_color(ctx, "Far", &palette->far);
    changed |= widget_color(ctx, "Near", &palette->near);
    widget_help(ctx, "Far: points that escape at once, away from the set. Near: points that "
                     "take long to escape, close to its border. If you only see the first "
                     "color, lower Iterations.");
    widget_labeled_row(ctx, 56.0f, 1);
    changed |= widget_color(ctx, "Inside", &palette->inside);
    widget_help(ctx, "Points that never escape: the set itself.");
    return changed;
}

static rgb_color add_colors(rgb_color a, rgb_color b)
{
    return (rgb_color) {
        (uint8_t)SDL_min(a.r + b.r, 255),
        (uint8_t)SDL_min(a.g + b.g, 255),
        (uint8_t)SDL_min(a.b + b.b, 255)
    };
}

static bool position_colors(struct nk_context *ctx, color_settings *colors)
{
    position_palette *palette = &colors->position;
    bool changed = false;
    widget_row(ctx, (int)LENGTH(POSITION_PRESETS));
    for (size_t i = 0; i < LENGTH(POSITION_PRESETS); ++i) {
        if (widget_button(ctx, POSITION_PRESETS[i].name, false)) {
            *palette = POSITION_PRESETS[i].palette;
            changed = true;
        }
    }
    widget_help(ctx, "Ready-made colors. Pick one, then adjust it below.");

    widget_color_preview(ctx, PREVIEW_HEIGHT,
                         add_colors(palette->left, palette->top),
                         add_colors(palette->right, palette->top),
                         add_colors(palette->right, palette->bottom),
                         add_colors(palette->left, palette->bottom));
    widget_labeled_row(ctx, 56.0f, 2);
    changed |= widget_color(ctx, "Left", &palette->left);
    changed |= widget_color(ctx, "Right", &palette->right);
    widget_help(ctx, "Background colors at the left and right sides. They are added to Top "
                     "and Bottom: the box above shows the result.");
    widget_labeled_row(ctx, 56.0f, 2);
    changed |= widget_color(ctx, "Top", &palette->top);
    changed |= widget_color(ctx, "Bottom", &palette->bottom);
    widget_help(ctx, "Background colors at the top and bottom sides. Choose black to use "
                     "only Left and Right.");
    widget_labeled_row(ctx, 56.0f, 2);
    changed |= widget_color(ctx, "Glow", &palette->glow);
    changed |= widget_color(ctx, "Inside", &palette->inside);
    widget_help(ctx, "Glow: light added to the filaments around the set; a darker color makes "
                     "it weaker, black turns it off. Inside: the set itself.");

    widget_row(ctx, 1);
    changed |= widget_count(ctx, "Glow from iteration", &colors->glow_from_iteration,
                            1, FRACTAL_MAX_ITERATIONS, 1);
    widget_help(ctx, "Where the glow begins. Higher values keep it closer to the set; "
                     "raise it if the glow covers too much of a zoomed image.");
    widget_row(ctx, 1);
    changed |= nk_checkbox_label(ctx, "Darken near the set", &colors->darken_near_set);
    widget_help(ctx, "Fades the background to black where points take long to escape, "
                     "so that the border stands out.");
    return changed;
}

static bool color_section(struct nk_context *ctx, color_settings *colors)
{
    int mode = colors->mode;
    widget_row(ctx, 2);
    bool changed = widget_switch(ctx, "By speed", "By position", &mode);
    widget_help(ctx, "By speed: the color tells how fast a point escapes. By position: a "
                     "background that changes across the image, with a glow near the set.");
    colors->mode = (color_mode)mode;

    changed |= colors->mode == COLOR_BY_SPEED ? speed_colors(ctx, &colors->speed)
                                              : position_colors(ctx, colors);
    return changed;
}

static bool quality_section(struct nk_context *ctx, fractal_config *config)
{
    bool changed = false;
    widget_row(ctx, 2);
    changed |= widget_count(ctx, "Width", &config->width, 64, FRACTAL_MAX_DIMENSION, 64);
    changed |= widget_count(ctx, "Height", &config->height, 64, FRACTAL_MAX_DIMENSION, 64);
    widget_help(ctx, "Size of the image in pixels, also when it is saved. "
                     "Twice the size takes about four times as long.");

    widget_row(ctx, 1);
    changed |= widget_count(ctx, "Iterations", &config->max_iterations,
                            1, FRACTAL_MAX_ITERATIONS, 100);
    widget_help(ctx, "Attempts before deciding that a point never escapes. Raise it if "
                     "details look like black blobs; higher values are slower.");

    widget_row(ctx, 1);
    double previous_radius = config->escape_radius_squared;
    nk_property_double(ctx, "Escape radius squared", 0.0001,
                       &config->escape_radius_squared, 1.0e12, 0.1, 1.0f);
    changed |= config->escape_radius_squared != previous_radius;
    widget_help(ctx, "A point escapes when its squared distance from the center reaches this "
                     "value. 4 is the exact minimum; 100 gives smoother colors at almost no "
                     "cost.");

    widget_row(ctx, 1);
    changed |= nk_checkbox_label(ctx, "More iterations when zooming",
                                 &config->adaptive_iterations);
    widget_help(ctx, "Adds a quarter of the iterations every time the zoom doubles, "
                     "because small details need more of them.");
    widget_row(ctx, 1);
    changed |= nk_checkbox_label(ctx, "Higher resolution when zooming",
                                 &config->adaptive_resolution);
    widget_help(ctx, "Multiplies width and height by 2, 3 and at most 4 while zooming in. "
                     "Turn it off for a faster preview.");

    char summary[96];
    size_t scale = fractal_resolution_scale(config);
    snprintf(summary, sizeof(summary), "Now: %zu x %zu, %zu iterations",
             config->width * scale, config->height * scale,
             fractal_effective_iterations(config));
    widget_note(ctx, summary);
    return changed;
}

static bool view_section(struct nk_context *ctx, fractal_config *config,
                         panel_fields *fields)
{
    const struct {
        const char *label;
        char *text;
        double *value;
        const char *help;
    } bounds[] = {
        {"Left", fields->x_min, &config->x_min, "Real part at the left side. "
         "Zooming and dragging the image update these four values."},
        {"Right", fields->x_max, &config->x_max, "Real part at the right side."},
        {"Bottom", fields->y_min, &config->y_min, "Imaginary part at the bottom side."},
        {"Top", fields->y_max, &config->y_max, "Imaginary part at the top side. To avoid a "
         "stretched image, keep the proportions of width and height."}
    };

    bool changed = false;
    for (size_t i = 0; i < LENGTH(bounds); ++i) {
        widget_labeled_row(ctx, 56.0f, 1);
        changed |= widget_coordinate(ctx, bounds[i].label, bounds[i].text,
                                     sizeof(fields->x_min), bounds[i].value);
        widget_help(ctx, bounds[i].help);
    }
    return changed;
}

static void draw_settings(app_state *app, struct nk_context *ctx)
{
    fractal_config *config = &app->config;
    bool changed = false;

    if (begin_section(ctx, "Compute on", NK_MAXIMIZED)) {
        changed |= engine_section(ctx, config);
        nk_tree_pop(ctx);
    }
    if (begin_section(ctx, "Fractal", NK_MAXIMIZED)) {
        changed |= fractal_section(ctx, config, &app->fields);
        nk_tree_pop(ctx);
    }
    if (begin_section(ctx, "Colors", NK_MAXIMIZED)) {
        /* Colors are chosen by eye and quick to apply: show them immediately. */
        if (color_section(ctx, &config->colors) && app->request == REQUEST_NONE)
            app->request = REQUEST_COLORS;
        nk_tree_pop(ctx);
    }
    if (begin_section(ctx, "Quality", NK_MAXIMIZED)) {
        changed |= quality_section(ctx, config);
        nk_tree_pop(ctx);
    }
    if (begin_section(ctx, "View", NK_MINIMIZED)) {
        changed |= view_section(ctx, config, &app->fields);
        nk_tree_pop(ctx);
    }
    app->has_unapplied_changes |= changed;
}

/* Last part of a path that is too long for the panel. */
static const char *short_path(const char *path)
{
    size_t length = strlen(path);
    return length > SHORT_PATH_LENGTH ? path + length - SHORT_PATH_LENGTH : path;
}

/* One row for the save in progress, then for its result. */
static void draw_save_status(const app_state *app, struct nk_context *ctx)
{
    const save_task *save = &app->save;
    double seconds = save_task_seconds(save);
    char text[128];

    if (save_task_is_running(save)) {
        if (app->quit_requested)
            snprintf(text, sizeof(text), "Saving, then closing... %.1f s", seconds);
        else
            snprintf(text, sizeof(text), "Saving %.*s... %.1f s", SHORT_PATH_LENGTH,
                     short_path(save->path), seconds);
        widget_activity(ctx, text, seconds);
    } else if (save->state == SAVE_COMPLETED && seconds < SAVED_MESSAGE_SECONDS) {
        snprintf(text, sizeof(text), "Saved %.*s", SHORT_PATH_LENGTH,
                 short_path(save->path));
        widget_result(ctx, text, true);
    } else if (save->state == SAVE_FAILED) {
        snprintf(text, sizeof(text), "Not saved: %s", save->error);
        widget_result(ctx, text, false);
    } else {
        widget_note(ctx, "On the image: wheel to zoom, drag to pan");
    }
}

/* Actions and status: always visible, below the scrolling settings. */
static void draw_footer(app_state *app, struct nk_context *ctx)
{
    nk_layout_row(ctx, NK_DYNAMIC, 30.0f, 2, (float[]) {0.7f, 0.3f});
    if (widget_button(ctx, app->has_unapplied_changes ? "Render changes" : "Render",
                      app->has_unapplied_changes))
        app->request = REQUEST_RENDER;
    if (widget_button(ctx, "Reset view", false)) {
        fractal_reset_view(&app->config);
        app->request = REQUEST_RENDER;
    }

    nk_layout_row(ctx, NK_DYNAMIC, ROW_HEIGHT, 2, (float[]) {0.7f, 0.3f});
    nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, app->fields.save_path,
                                   (int)sizeof(app->fields.save_path), nk_filter_default);
    bool saving = save_task_is_running(&app->save);
    if (widget_button(ctx, saving ? "Saving..." : "Save PNG", saving))
        save_task_start(&app->save, &app->image, app->fields.save_path);

    widget_note(ctx, app->status);
    draw_save_status(app, ctx);
}

void panel_draw(app_state *app, struct nk_context *ctx, int window_height)
{
    struct nk_rect bounds = nk_rect(PANEL_MARGIN, PANEL_MARGIN, PANEL_WIDTH,
                                    (float)(window_height - 2 * PANEL_MARGIN));
    if (nk_begin(ctx, "fraCtal", bounds, NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR)) {
        float content_height = nk_window_get_content_region_size(ctx).y;
        nk_layout_row_dynamic(ctx, content_height - FOOTER_HEIGHT, 1);
        if (nk_group_begin(ctx, "settings", 0)) {
            draw_settings(app, ctx);
            nk_group_end(ctx);
        }
        draw_footer(app, ctx);
    }
    nk_end(ctx);
    widget_draw_help(ctx, PANEL_MARGIN + PANEL_WIDTH + 6.0f, (float)window_height);
}
