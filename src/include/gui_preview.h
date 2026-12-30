#ifndef FRACTAL_GUI_PREVIEW_H
#define FRACTAL_GUI_PREVIEW_H

#include "app_state.h"

/* Mouse wheel zooms around the cursor, dragging pans. */
void preview_handle_event(app_state *app, const SDL_Event *event);

/* Clears the window and draws the image at the right of the panel. */
void preview_draw(app_state *app, SDL_Renderer *renderer,
                  int window_width, int window_height);

bool preview_contains_mouse(const app_state *app);

#endif
