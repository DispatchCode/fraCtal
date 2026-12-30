#ifndef FRACTAL_GUI_WIDGETS_H
#define FRACTAL_GUI_WIDGETS_H

#include <nuklear.h>
#include <stdbool.h>
#include <stddef.h>

#include "mandelbrot.h"

/* Every editing widget returns true in the frame that changes its value. */

void widget_apply_style(struct nk_context *ctx);

/* Text in a secondary color, on one or more lines of its own. */
void widget_note(struct nk_context *ctx, const char *text, int lines);

/* Button that stands out when highlighted. */
bool widget_button(struct nk_context *ctx, const char *label, bool highlighted);

/* Two exclusive buttons side by side; selected is 0 or 1. */
bool widget_switch(struct nk_context *ctx, const char *first, const char *second,
                   int *selected);

/* Number with arrows, on the current layout row. */
bool widget_count(struct nk_context *ctx, const char *name, size_t *value,
                  int minimum, int maximum, int step);
bool widget_channel(struct nk_context *ctx, const char *name, double *value);

/* Row with a label and a full precision number. */
bool widget_coordinate(struct nk_context *ctx, const char *label,
                       char *text, size_t text_size, double *value);

/* Row with a label, a swatch that opens a color picker, and an RRGGBB field. */
bool widget_color(struct nk_context *ctx, const char *label,
                  char hex[7], rgb_color *color);

/* Row with a horizontal bar that blends two colors. */
void widget_gradient_bar(struct nk_context *ctx, rgb_color left, rgb_color right);

#endif
