#include "include/gui_widgets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROW_HEIGHT 26.0f
#define NOTE_LINE_HEIGHT 17.0f

static const struct nk_color COLOR_TEXT = {229, 234, 243, 255};
static const struct nk_color COLOR_NOTE = {146, 160, 182, 255};
static const struct nk_color COLOR_SURFACE = {28, 36, 49, 255};
static const struct nk_color COLOR_BUTTON = {39, 50, 68, 255};
static const struct nk_color COLOR_BUTTON_HOVER = {52, 68, 91, 255};
static const struct nk_color COLOR_ACCENT = {58, 112, 196, 255};
static const struct nk_color COLOR_ACCENT_HOVER = {78, 134, 220, 255};

void widget_apply_style(struct nk_context *ctx)
{
    const struct nk_color window = {17, 22, 32, 255};
    const struct nk_color border = {48, 60, 79, 255};
    const struct nk_color marker = {111, 168, 254, 255};

    struct nk_color table[NK_COLOR_COUNT];
    for (int i = 0; i < NK_COLOR_COUNT; ++i)
        table[i] = COLOR_SURFACE;
    table[NK_COLOR_TEXT] = COLOR_TEXT;
    table[NK_COLOR_WINDOW] = window;
    table[NK_COLOR_BORDER] = border;
    table[NK_COLOR_BUTTON] = COLOR_BUTTON;
    table[NK_COLOR_BUTTON_HOVER] = COLOR_BUTTON_HOVER;
    table[NK_COLOR_BUTTON_ACTIVE] = COLOR_ACCENT;
    table[NK_COLOR_TOGGLE] = COLOR_BUTTON;
    table[NK_COLOR_TOGGLE_HOVER] = COLOR_BUTTON_HOVER;
    table[NK_COLOR_TOGGLE_CURSOR] = marker;
    table[NK_COLOR_EDIT_CURSOR] = COLOR_TEXT;
    table[NK_COLOR_SCROLLBAR] = window;
    table[NK_COLOR_SCROLLBAR_CURSOR] = border;
    table[NK_COLOR_SCROLLBAR_CURSOR_HOVER] = COLOR_BUTTON_HOVER;
    table[NK_COLOR_SCROLLBAR_CURSOR_ACTIVE] = COLOR_ACCENT;
    nk_style_from_table(ctx, table);

    struct nk_style *style = &ctx->style;
    style->window.rounding = 7.0f;
    style->window.padding = nk_vec2(11.0f, 8.0f);
    style->window.spacing = nk_vec2(8.0f, 6.0f);
    style->window.group_border = 0.0f;
    style->window.group_padding = nk_vec2(0.0f, 0.0f);
    style->window.scrollbar_size = nk_vec2(8.0f, 8.0f);
    style->button.rounding = 5.0f;
    style->button.border = 0.0f;
}

void widget_note(struct nk_context *ctx, const char *text, int lines)
{
    nk_layout_row_dynamic(ctx, NOTE_LINE_HEIGHT * (float)lines, 1);
    if (lines == 1)
        nk_label_colored(ctx, text, NK_TEXT_LEFT, COLOR_NOTE);
    else
        nk_label_colored_wrap(ctx, text, COLOR_NOTE);
}

bool widget_button(struct nk_context *ctx, const char *label, bool highlighted)
{
    struct nk_style_button style = ctx->style.button;
    if (highlighted) {
        style.normal = nk_style_item_color(COLOR_ACCENT);
        style.hover = nk_style_item_color(COLOR_ACCENT_HOVER);
    }
    return nk_button_label_styled(ctx, &style, label);
}

bool widget_switch(struct nk_context *ctx, const char *first, const char *second,
                   int *selected)
{
    int previous = *selected;
    nk_layout_row_dynamic(ctx, ROW_HEIGHT, 2);
    if (widget_button(ctx, first, previous == 0))
        *selected = 0;
    if (widget_button(ctx, second, previous == 1))
        *selected = 1;
    return *selected != previous;
}

bool widget_count(struct nk_context *ctx, const char *name, size_t *value,
                  int minimum, int maximum, int step)
{
    int previous = (int)*value;
    int edited = previous;
    nk_property_int(ctx, name, minimum, &edited, maximum, step, 1.0f);
    *value = (size_t)edited;
    return edited != previous;
}

bool widget_channel(struct nk_context *ctx, const char *name, double *value)
{
    double previous = *value;
    nk_property_double(ctx, name, 0.0, value, 255.0, 1.0, 1.0f);
    return *value != previous;
}

/* Entering the field selects its text, so typing replaces the old value.
 * Returns true while the user is typing. */
static bool text_field(struct nk_context *ctx, char *text, size_t text_size,
                       nk_plugin_filter filter)
{
    const nk_flags options = NK_EDIT_FIELD | NK_EDIT_AUTO_SELECT;
    nk_flags state = nk_edit_string_zero_terminated(ctx, options, text,
                                                    (int)text_size, filter);
    return state & NK_EDIT_ACTIVE;
}

/* Shortest decimal text that reads back as exactly the same number. */
static void format_number(char *text, size_t text_size, double value)
{
    snprintf(text, text_size, "%.15g", value);
    if (strtod(text, NULL) != value)
        snprintf(text, text_size, "%.17g", value);
}

static bool parse_number(const char *text, double *value)
{
    char *end;
    double parsed = strtod(text, &end);
    if (end == text || *end != '\0' || !isfinite(parsed))
        return false;
    *value = parsed;
    return true;
}

bool widget_coordinate(struct nk_context *ctx, const char *label,
                       char *text, size_t text_size, double *value)
{
    double previous = *value;
    nk_layout_row(ctx, NK_DYNAMIC, ROW_HEIGHT, 2, (float[]) {0.38f, 0.62f});
    nk_label(ctx, label, NK_TEXT_LEFT);
    if (text_field(ctx, text, text_size, nk_filter_ascii))
        parse_number(text, value);
    else
        format_number(text, text_size, *value);
    return *value != previous;
}

static bool same_color(rgb_color a, rgb_color b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

static struct nk_color to_nk_color(rgb_color color)
{
    return nk_rgb(color.r, color.g, color.b);
}

static void color_picker_popup(struct nk_context *ctx, rgb_color *color)
{
    struct nk_color current = to_nk_color(*color);
    if (!nk_combo_begin_color(ctx, current, nk_vec2(222.0f, 190.0f)))
        return;
    nk_layout_row_dynamic(ctx, 170.0f, 1);
    struct nk_color picked = nk_rgb_cf(nk_color_picker(ctx, nk_color_cf(current), NK_RGB));
    *color = (rgb_color) {picked.r, picked.g, picked.b};
    nk_combo_end(ctx);
}

bool widget_color(struct nk_context *ctx, const char *label,
                  char hex[7], rgb_color *color)
{
    rgb_color previous = *color;
    nk_layout_row(ctx, NK_DYNAMIC, ROW_HEIGHT, 3, (float[]) {0.38f, 0.34f, 0.28f});
    nk_label(ctx, label, NK_TEXT_LEFT);
    color_picker_popup(ctx, color);
    if (!text_field(ctx, hex, 7, nk_filter_hex)) {
        snprintf(hex, 7, "%02X%02X%02X", color->r, color->g, color->b);
    } else if (strlen(hex) == 6) {
        unsigned long value = strtoul(hex, NULL, 16);
        *color = (rgb_color) {
            (uint8_t)(value >> 16), (uint8_t)(value >> 8), (uint8_t)value
        };
    }
    return !same_color(*color, previous);
}

void widget_gradient_bar(struct nk_context *ctx, rgb_color left, rgb_color right)
{
    struct nk_rect bounds;
    nk_layout_row_dynamic(ctx, 10.0f, 1);
    if (nk_widget(&bounds, ctx) == NK_WIDGET_INVALID)
        return;
    struct nk_color start = to_nk_color(left);
    struct nk_color end = to_nk_color(right);
    nk_fill_rect_multi_color(nk_window_get_canvas(ctx), bounds, start, end, end, start);
}
