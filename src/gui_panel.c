#include "include/gui_panel.h"

#include <stdio.h>

#include "include/gui_widgets.h"

#define ROW_HEIGHT 26.0f
#define FOOTER_HEIGHT 126.0f
#define LENGTH(array) (sizeof(array) / sizeof((array)[0]))

typedef struct gradient_preset {
    const char *name;
    iteration_palette palette;
} gradient_preset;

static const gradient_preset PRESETS[] = {
    {"Ocean", {.outer = {12, 38, 180}, .edge = {255, 220, 48}, .inside = {0, 0, 0}}},
    {"Fire", {.outer = {60, 0, 0}, .edge = {255, 210, 60}, .inside = {0, 0, 0}}},
    {"Forest", {.outer = {6, 48, 40}, .edge = {214, 255, 120}, .inside = {0, 0, 0}}},
    {"Ink", {.outer = {245, 245, 240}, .edge = {20, 20, 30}, .inside = {0, 0, 0}}}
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
    nk_layout_row(ctx, NK_DYNAMIC, ROW_HEIGHT, 2, (float[]) {0.7f, 0.3f});
    bool changed = widget_count(ctx, "Threads", &config->thread_count, 1, (int)cpus, 1);
    if (widget_button(ctx, "Use all", false) && config->thread_count != cpus) {
        config->thread_count = cpus;
        changed = true;
    }
    return changed;
}

static bool engine_section(struct nk_context *ctx, fractal_config *config)
{
    char gpu_description[128];
    bool gpu_available = fractal_backend_available(FRACTAL_BACKEND_OPENCL, gpu_description,
                                                   sizeof(gpu_description));
    if (!gpu_available) {
        widget_note(ctx, gpu_description, 1);
        return cpu_settings(ctx, config);
    }

    int backend = config->backend;
    bool changed = widget_switch(ctx, "CPU", "GPU", &backend);
    config->backend = (fractal_backend)backend;

    if (config->backend == FRACTAL_BACKEND_CPU)
        changed |= cpu_settings(ctx, config);
    else
        widget_note(ctx, gpu_description, 1);
    return changed;
}

static bool fractal_section(struct nk_context *ctx, fractal_config *config,
                            panel_fields *fields)
{
    int kind = config->kind;
    bool changed = widget_switch(ctx, "Mandelbrot", "Julia", &kind);
    config->kind = (fractal_kind)kind;

    if (config->kind == FRACTAL_JULIA) {
        changed |= widget_coordinate(ctx, "c, real", fields->julia_re,
                                     sizeof(fields->julia_re), &config->julia_re);
        changed |= widget_coordinate(ctx, "c, imaginary", fields->julia_im,
                                     sizeof(fields->julia_im), &config->julia_im);
    }
    return changed;
}

static bool gradient_settings(struct nk_context *ctx, iteration_palette *palette,
                              panel_fields *fields)
{
    bool changed = false;
    widget_note(ctx, "Color follows how fast points escape.", 1);

    nk_layout_row_dynamic(ctx, ROW_HEIGHT, (int)LENGTH(PRESETS));
    for (size_t i = 0; i < LENGTH(PRESETS); ++i) {
        if (widget_button(ctx, PRESETS[i].name, false)) {
            *palette = PRESETS[i].palette;
            changed = true;
        }
    }

    changed |= widget_color(ctx, "Far from set", fields->outer_hex, &palette->outer);
    changed |= widget_color(ctx, "Near the edge", fields->edge_hex, &palette->edge);
    widget_gradient_bar(ctx, palette->outer, palette->edge);
    changed |= widget_color(ctx, "Inside the set", fields->inside_hex, &palette->inside);
    return changed;
}

static rgb_color scale_color(rgb_color color, double factor)
{
    return (rgb_color) {
        (uint8_t)(color.r * factor), (uint8_t)(color.g * factor), (uint8_t)(color.b * factor)
    };
}

/* Row with the value of a color channel at both ends of the image, followed
 * by a preview; full_color is the channel at its maximum. */
static bool channel_range(struct nk_context *ctx, const char *label, rgb_color full_color,
                          const char *start_name, double *start,
                          const char *end_name, double *end)
{
    nk_layout_row(ctx, NK_DYNAMIC, ROW_HEIGHT, 3, (float[]) {0.14f, 0.43f, 0.43f});
    nk_label(ctx, label, NK_TEXT_LEFT);
    bool changed = widget_channel(ctx, start_name, start);
    changed |= widget_channel(ctx, end_name, end);
    widget_gradient_bar(ctx, scale_color(full_color, *start / 255.0),
                        scale_color(full_color, *end / 255.0));
    return changed;
}

static bool axis_settings(struct nk_context *ctx, axis_palette *palette)
{
    bool changed = false;
    widget_note(ctx, "Red and blue depend on the position, green on how fast "
                     "a point escapes.", 2);

    changed |= channel_range(ctx, "Red", (rgb_color) {255, 0, 0},
                             "Left", &palette->red_left,
                             "Right", &palette->red_right);
    changed |= channel_range(ctx, "Blue", (rgb_color) {0, 0, 255},
                             "Top", &palette->blue_top,
                             "Bottom", &palette->blue_bottom);

    nk_layout_row_dynamic(ctx, ROW_HEIGHT, 1);
    changed |= widget_count(ctx, "Green from iteration", &palette->green_from_iteration,
                            0, FRACTAL_MAX_ITERATIONS, 1);
    changed |= widget_count(ctx, "Green intensity", &palette->green_intensity, 0, 255, 5);
    changed |= widget_count(ctx, "Minimum green", &palette->green_minimum, 0, 255, 1);
    changed |= nk_checkbox_label(ctx, "Fade red and blue near the set",
                                 &palette->fade_near_set);
    return changed;
}

static bool color_section(struct nk_context *ctx, fractal_config *config,
                          panel_fields *fields)
{
    int mode = config->color_mode;
    bool changed = widget_switch(ctx, "Gradient", "Position RGB", &mode);
    config->color_mode = (fractal_color_mode)mode;

    return changed | (config->color_mode == FRACTAL_COLOR_ITERATION_GRADIENT
                          ? gradient_settings(ctx, &config->gradient, fields)
                          : axis_settings(ctx, &config->axis));
}

static bool quality_section(struct nk_context *ctx, fractal_config *config)
{
    bool changed = false;
    nk_layout_row_dynamic(ctx, ROW_HEIGHT, 2);
    changed |= widget_count(ctx, "Width", &config->width, 64, FRACTAL_MAX_DIMENSION, 64);
    changed |= widget_count(ctx, "Height", &config->height, 64, FRACTAL_MAX_DIMENSION, 64);

    nk_layout_row_dynamic(ctx, ROW_HEIGHT, 1);
    changed |= widget_count(ctx, "Iterations", &config->max_iterations,
                            1, FRACTAL_MAX_ITERATIONS, 100);
    double previous_radius = config->escape_radius_squared;
    nk_property_double(ctx, "Escape radius squared", 0.0001,
                       &config->escape_radius_squared, 1.0e12, 0.1, 1.0f);
    changed |= config->escape_radius_squared != previous_radius;

    changed |= nk_checkbox_label(ctx, "More iterations when zooming in",
                                 &config->adaptive_iterations);
    changed |= nk_checkbox_label(ctx, "Higher resolution when zooming in",
                                 &config->adaptive_resolution);

    char summary[96];
    size_t scale = fractal_resolution_scale(config);
    snprintf(summary, sizeof(summary), "Now: %zu x %zu, %zu iterations",
             config->width * scale, config->height * scale,
             fractal_effective_iterations(config));
    widget_note(ctx, summary, 1);
    return changed;
}

static bool view_section(struct nk_context *ctx, fractal_config *config,
                         panel_fields *fields)
{
    bool changed = false;
    changed |= widget_coordinate(ctx, "Left (real)", fields->x_min,
                                 sizeof(fields->x_min), &config->x_min);
    changed |= widget_coordinate(ctx, "Right (real)", fields->x_max,
                                 sizeof(fields->x_max), &config->x_max);
    changed |= widget_coordinate(ctx, "Bottom (imag.)", fields->y_min,
                                 sizeof(fields->y_min), &config->y_min);
    changed |= widget_coordinate(ctx, "Top (imag.)", fields->y_max,
                                 sizeof(fields->y_max), &config->y_max);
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
        /* Colors are chosen by eye: show them immediately. */
        app->render_requested |= color_section(ctx, config, &app->fields);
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

static void save_image(app_state *app)
{
    const rendered_image *image = &app->image;
    const char *path = app->fields.save_path;
    if (image->rgba == NULL) {
        snprintf(app->status, sizeof(app->status), "Render an image before saving");
        return;
    }
    const char *error = fractal_save_png(path, image->rgba, image->width, image->height);
    if (error == NULL)
        snprintf(app->status, sizeof(app->status), "Saved %s", path);
    else
        snprintf(app->status, sizeof(app->status), "Not saved: %s", error);
}

/* Actions and status: always visible, below the scrolling settings. */
static void draw_footer(app_state *app, struct nk_context *ctx)
{
    nk_layout_row(ctx, NK_DYNAMIC, 30.0f, 2, (float[]) {0.7f, 0.3f});
    if (widget_button(ctx, app->has_unapplied_changes ? "Render changes" : "Render",
                      app->has_unapplied_changes))
        app->render_requested = true;
    if (widget_button(ctx, "Reset view", false)) {
        fractal_reset_view(&app->config);
        app->render_requested = true;
    }

    nk_layout_row(ctx, NK_DYNAMIC, ROW_HEIGHT, 2, (float[]) {0.7f, 0.3f});
    nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, app->fields.save_path,
                                   (int)sizeof(app->fields.save_path), nk_filter_default);
    if (widget_button(ctx, "Save PNG", false))
        save_image(app);

    widget_note(ctx, app->status, 1);
    widget_note(ctx, "On the image: wheel to zoom, drag to pan", 1);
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
}
