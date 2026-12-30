#include "include/gui_preview.h"

#include <math.h>

#define PREVIEW_MARGIN 18
#define ZOOM_PER_WHEEL_STEP 0.8

static bool image_contains(const app_state *app, int x, int y)
{
    SDL_Point point = {x, y};
    return app->image.texture != NULL && SDL_PointInRect(&point, &app->image_rect);
}

bool preview_contains_mouse(const app_state *app)
{
    int x, y;
    SDL_GetMouseState(&x, &y);
    return image_contains(app, x, y);
}

/* Scales the view, keeping the point under the cursor where it is. */
static void zoom_at(app_state *app, int mouse_x, int mouse_y, double wheel_steps)
{
    fractal_config *config = &app->config;
    const SDL_Rect *rect = &app->image_rect;
    double u = (double)(mouse_x - rect->x) / rect->w;
    double v = (double)(mouse_y - rect->y) / rect->h;
    double x_span = config->x_max - config->x_min;
    double y_span = config->y_max - config->y_min;
    double fixed_x = config->x_min + u * x_span;
    double fixed_y = config->y_max - v * y_span;
    double factor = pow(ZOOM_PER_WHEEL_STEP, wheel_steps);

    config->x_min = fixed_x - u * x_span * factor;
    config->x_max = config->x_min + x_span * factor;
    config->y_max = fixed_y + v * y_span * factor;
    config->y_min = config->y_max - y_span * factor;
    app->request = REQUEST_RENDER;
}

static void pan_by(app_state *app, int pixels_x, int pixels_y)
{
    fractal_config *config = &app->config;
    double shift_x = pixels_x * (config->x_max - config->x_min) / app->image_rect.w;
    double shift_y = pixels_y * (config->y_max - config->y_min) / app->image_rect.h;
    config->x_min -= shift_x;
    config->x_max -= shift_x;
    config->y_min += shift_y;
    config->y_max += shift_y;
}

static void end_drag(app_state *app)
{
    if (!app->dragging_image)
        return;
    app->dragging_image = false;
    app->request = REQUEST_RENDER;
    SDL_CaptureMouse(SDL_FALSE);
}

static double wheel_steps(const SDL_MouseWheelEvent *wheel)
{
#if SDL_VERSION_ATLEAST(2, 0, 18)
    double steps = wheel->preciseY != 0.0f ? wheel->preciseY : wheel->y;
#else
    double steps = wheel->y;
#endif
    return wheel->direction == SDL_MOUSEWHEEL_FLIPPED ? -steps : steps;
}

void preview_handle_event(app_state *app, const SDL_Event *event)
{
    switch (event->type) {
    case SDL_MOUSEBUTTONDOWN:
        if (event->button.button == SDL_BUTTON_LEFT &&
            image_contains(app, event->button.x, event->button.y)) {
            app->dragging_image = true;
            SDL_CaptureMouse(SDL_TRUE);
        }
        break;
    case SDL_MOUSEMOTION:
        if (app->dragging_image)
            pan_by(app, event->motion.xrel, event->motion.yrel);
        break;
    case SDL_MOUSEBUTTONUP:
        if (event->button.button == SDL_BUTTON_LEFT)
            end_drag(app);
        break;
    case SDL_WINDOWEVENT:
        if (event->window.event == SDL_WINDOWEVENT_FOCUS_LOST)
            end_drag(app);
        break;
    case SDL_MOUSEWHEEL: {
        int x, y;
        double steps = wheel_steps(&event->wheel);
        SDL_GetMouseState(&x, &y);
        if (steps != 0.0 && image_contains(app, x, y))
            zoom_at(app, x, y, steps);
        break;
    }
    }
}

/* Largest centered rectangle with the proportions of the image. */
static SDL_Rect fit_image(const rendered_image *image, const SDL_Rect *area)
{
    double scale = fmin((double)area->w / (double)image->width,
                        (double)area->h / (double)image->height);
    SDL_Rect fitted = {
        .w = (int)fmax((double)image->width * scale, 1.0),
        .h = (int)fmax((double)image->height * scale, 1.0)
    };
    fitted.x = area->x + (area->w - fitted.w) / 2;
    fitted.y = area->y + (area->h - fitted.h) / 2;
    return fitted;
}

void preview_draw(app_state *app, SDL_Renderer *renderer,
                  int window_width, int window_height)
{
    const int left = PANEL_MARGIN + PANEL_WIDTH + PREVIEW_MARGIN;
    const SDL_Rect area = {
        left, PREVIEW_MARGIN,
        window_width - left - PREVIEW_MARGIN, window_height - 2 * PREVIEW_MARGIN
    };

    SDL_SetRenderDrawColor(renderer, 10, 14, 21, 255);
    SDL_RenderClear(renderer);
    if (app->image.texture == NULL || area.w <= 0 || area.h <= 0)
        return;

    app->image_rect = fit_image(&app->image, &area);
    SDL_RenderCopy(renderer, app->image.texture, NULL, &app->image_rect);
}
