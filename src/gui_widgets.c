#include "include/gui_widgets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROW_HEIGHT 26.0f
#define NOTE_HEIGHT 17.0f
#define STATUS_HEIGHT 22.0f
#define HELP_MARK_WIDTH 18.0f
#define HELP_WIDTH 300.0f
#define HELP_PADDING 12.0f

/* Help text pointed by the mouse in the current frame, or NULL. */
static const char *hovered_help;

static const struct nk_color COLOR_TEXT = {229, 234, 243, 255};
static const struct nk_color COLOR_NOTE = {146, 160, 182, 255};
static const struct nk_color COLOR_SURFACE = {28, 36, 49, 255};
static const struct nk_color COLOR_BUTTON = {39, 50, 68, 255};
static const struct nk_color COLOR_BUTTON_HOVER = {52, 68, 91, 255};
static const struct nk_color COLOR_ACCENT = {58, 112, 196, 255};
static const struct nk_color COLOR_SUCCESS = {112, 214, 140, 255};
static const struct nk_color COLOR_ERROR = {255, 128, 118, 255};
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

void widget_row(struct nk_context *ctx, int field_count)
{
    nk_layout_row_template_begin(ctx, ROW_HEIGHT);
    for (int i = 0; i < field_count; ++i)
        nk_layout_row_template_push_dynamic(ctx);
    nk_layout_row_template_push_static(ctx, HELP_MARK_WIDTH);
    nk_layout_row_template_end(ctx);
}

void widget_labeled_row(struct nk_context *ctx, float label_width, int field_count)
{
    nk_layout_row_template_begin(ctx, ROW_HEIGHT);
    for (int i = 0; i < field_count; ++i) {
        nk_layout_row_template_push_static(ctx, label_width);
        nk_layout_row_template_push_dynamic(ctx);
    }
    nk_layout_row_template_push_static(ctx, HELP_MARK_WIDTH);
    nk_layout_row_template_end(ctx);
}

void widget_help(struct nk_context *ctx, const char *text)
{
    struct nk_rect bounds;
    enum nk_widget_layout_states state = nk_widget(&bounds, ctx);
    if (state == NK_WIDGET_INVALID)
        return;

    /* Nuklear reports a widget as valid only when the mouse can reach it. */
    bool hovered = state == NK_WIDGET_VALID;
    if (hovered)
        hovered_help = text;

    struct nk_command_buffer *canvas = nk_window_get_canvas(ctx);
    struct nk_rect mark = nk_rect(bounds.x, bounds.y + (bounds.h - HELP_MARK_WIDTH) / 2.0f,
                                  HELP_MARK_WIDTH, HELP_MARK_WIDTH);
    struct nk_color background = hovered ? COLOR_ACCENT : COLOR_BUTTON;
    const struct nk_user_font *font = ctx->style.font;
    float text_width = font->width(font->userdata, font->height, "?", 1);
    nk_fill_circle(canvas, mark, background);
    nk_draw_text(canvas,
                 nk_rect(mark.x + (mark.w - text_width) / 2.0f,
                         mark.y + (mark.h - font->height) / 2.0f, text_width, font->height),
                 "?", 1, font, background, hovered ? COLOR_TEXT : COLOR_NOTE);
}

/* Generous estimate: wrapping leaves some lines shorter than the box. */
static float help_height(const struct nk_context *ctx, const char *text)
{
    const struct nk_user_font *font = ctx->style.font;
    float text_width = font->width(font->userdata, font->height, text, nk_strlen(text));
    float lines = ceilf(text_width / (0.85f * (HELP_WIDTH - 2.0f * HELP_PADDING)));
    return lines * (font->height + 2.0f);
}

void widget_draw_help(struct nk_context *ctx, float x, float window_height)
{
    const char *text = hovered_help;
    hovered_help = NULL;
    if (text == NULL)
        return;

    float text_height = help_height(ctx, text);
    float height = text_height + 2.0f * HELP_PADDING;
    float y = ctx->input.mouse.pos.y - height / 2.0f;
    y = NK_CLAMP(0.0f, y, window_height - height);

    nk_style_push_vec2(ctx, &ctx->style.window.padding, nk_vec2(HELP_PADDING, HELP_PADDING - 4.0f));
    const nk_flags flags = NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_NO_INPUT;
    struct nk_rect bounds = nk_rect(x, y, HELP_WIDTH, height);
    if (nk_begin(ctx, "help", bounds, flags)) {
        nk_window_set_bounds(ctx, "help", bounds);
        nk_layout_row_dynamic(ctx, text_height, 1);
        nk_label_wrap(ctx, text);
    }
    nk_end(ctx);
    nk_style_pop_vec2(ctx);
}

void widget_note(struct nk_context *ctx, const char *text)
{
    nk_layout_row_dynamic(ctx, NOTE_HEIGHT, 1);
    nk_label_colored(ctx, text, NK_TEXT_LEFT, COLOR_NOTE);
}

void widget_result(struct nk_context *ctx, const char *text, bool success)
{
    nk_layout_row_dynamic(ctx, STATUS_HEIGHT, 1);
    nk_label_colored(ctx, text, NK_TEXT_LEFT, success ? COLOR_SUCCESS : COLOR_ERROR);
}

void widget_activity(struct nk_context *ctx, const char *text, double seconds)
{
    struct nk_rect bounds;
    nk_layout_row_dynamic(ctx, STATUS_HEIGHT, 1);
    if (nk_widget(&bounds, ctx) == NK_WIDGET_INVALID)
        return;

    /* The bar goes back and forth, one way per second. */
    float phase = (float)fmod(seconds, 2.0);
    float position = phase < 1.0f ? phase : 2.0f - phase;
    struct nk_rect bar = bounds;
    bar.w = bounds.w * 0.3f;
    bar.x += (bounds.w - bar.w) * position;

    struct nk_command_buffer *canvas = nk_window_get_canvas(ctx);
    const struct nk_user_font *font = ctx->style.font;
    struct nk_rect text_bounds = nk_rect(bounds.x + 6.0f,
                                         bounds.y + (bounds.h - font->height) / 2.0f,
                                         bounds.w - 12.0f, font->height);
    nk_fill_rect(canvas, bounds, 4.0f, COLOR_BUTTON);
    nk_fill_rect(canvas, bar, 4.0f, COLOR_ACCENT);
    nk_draw_text(canvas, text_bounds, text, nk_strlen(text), font,
                 nk_rgba(0, 0, 0, 0), COLOR_TEXT);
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

static void hex_field(struct nk_context *ctx, rgb_color *color)
{
    /* Only one color picker can be open at a time. */
    static char hex[7];

    if (!text_field(ctx, hex, sizeof(hex), nk_filter_hex)) {
        snprintf(hex, sizeof(hex), "%02X%02X%02X", color->r, color->g, color->b);
    } else if (strlen(hex) == 6) {
        unsigned long value = strtoul(hex, NULL, 16);
        *color = (rgb_color) {
            (uint8_t)(value >> 16), (uint8_t)(value >> 8), (uint8_t)value
        };
    }
}

bool widget_color(struct nk_context *ctx, const char *label, rgb_color *color)
{
    rgb_color previous = *color;
    struct nk_color current = to_nk_color(previous);

    nk_label(ctx, label, NK_TEXT_LEFT);
    if (nk_combo_begin_color(ctx, current, nk_vec2(222.0f, 222.0f))) {
        nk_layout_row_dynamic(ctx, 170.0f, 1);
        struct nk_colorf picked = nk_color_picker(ctx, nk_color_cf(current), NK_RGB);
        struct nk_color rounded = nk_rgb_cf(picked);
        *color = (rgb_color) {rounded.r, rounded.g, rounded.b};

        nk_layout_row_dynamic(ctx, ROW_HEIGHT, 2);
        nk_label(ctx, "Hex RRGGBB", NK_TEXT_LEFT);
        hex_field(ctx, color);
        nk_combo_end(ctx);
    }
    return !same_color(*color, previous);
}

void widget_color_preview(struct nk_context *ctx, float height,
                          rgb_color top_left, rgb_color top_right,
                          rgb_color bottom_right, rgb_color bottom_left)
{
    struct nk_rect bounds;
    nk_layout_row_dynamic(ctx, height, 1);
    if (nk_widget(&bounds, ctx) == NK_WIDGET_INVALID)
        return;
    nk_fill_rect_multi_color(nk_window_get_canvas(ctx), bounds,
                             to_nk_color(top_left), to_nk_color(top_right),
                             to_nk_color(bottom_right), to_nk_color(bottom_left));
}
