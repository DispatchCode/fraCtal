#ifndef FRACTAL_GUI_WIDGETS_H
#define FRACTAL_GUI_WIDGETS_H

#include <nuklear.h>
#include <stdbool.h>
#include <stddef.h>

#include "coloring.h"

/* A row holds some fields, then a "?" that explains them:
 *
 *     widget_row(ctx, 2);
 *     changed |= widget_count(ctx, "Width", ...);
 *     changed |= widget_count(ctx, "Height", ...);
 *     widget_help(ctx, "Size of the image, in pixels.");
 *
 * Every editing widget returns true in the frame that changes its value. */

void widget_apply_style(struct nk_context *ctx);

/* Starts a row of equally wide fields. */
void widget_row(struct nk_context *ctx, int field_count);

/* Starts a row of fields that have a label at their left. */
void widget_labeled_row(struct nk_context *ctx, float label_width, int field_count);

/* The "?" at the end of a row: shows text while the mouse is over it. */
void widget_help(struct nk_context *ctx, const char *text);

/* Draws the help pointed by the mouse, if any, at the right of x. Call it once
 * per frame, after the window with the widgets. */
void widget_draw_help(struct nk_context *ctx, float x, float window_height);

/* Row with text in a secondary color. */
void widget_note(struct nk_context *ctx, const char *text);

/* Row that stands out, with the result of an operation. */
void widget_result(struct nk_context *ctx, const char *text, bool success);

/* Row with a moving bar behind the text: something is in progress. */
void widget_activity(struct nk_context *ctx, const char *text, double seconds);

/* Button that stands out when highlighted. */
bool widget_button(struct nk_context *ctx, const char *label, bool highlighted);

/* Two exclusive buttons, which take two fields; selected is 0 or 1. */
bool widget_switch(struct nk_context *ctx, const char *first, const char *second,
                   int *selected);

/* Number with arrows, which can also be dragged or typed. */
bool widget_count(struct nk_context *ctx, const char *name, size_t *value,
                  int minimum, int maximum, int step);

/* Label and full precision number, for a labeled row. */
bool widget_coordinate(struct nk_context *ctx, const char *label,
                       char *text, size_t text_size, double *value);

/* Label and swatch, for a labeled row. The swatch opens a color picker with
 * an RRGGBB field. */
bool widget_color(struct nk_context *ctx, const char *label, rgb_color *color);

/* Row with a box that blends the colors of its corners. */
void widget_color_preview(struct nk_context *ctx, float height,
                          rgb_color top_left, rgb_color top_right,
                          rgb_color bottom_right, rgb_color bottom_left);

#endif
