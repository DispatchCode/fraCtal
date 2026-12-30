#ifndef FRACTAL_GUI_PANEL_H
#define FRACTAL_GUI_PANEL_H

#include <nuklear.h>

#include "app_state.h"

/* Side panel with all the settings; it edits app->config and sets
 * render_requested or has_unapplied_changes accordingly. */
void panel_draw(app_state *app, struct nk_context *ctx, int window_height);

#endif
