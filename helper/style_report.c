#include "style_report.h"

#include "protocol_io.h"
#include "protocol_text.h"
#include "ui_style.h"

enum {
    COLOR_MAX = 255,
};

typedef struct symbol_source {
    const char *name;
    style_query query;
} symbol_source;

static const symbol_source symbol_sources[] = {
    { "active_text_color", { PART_FG, GTK_STATE_FLAG_SELECTED } },
    { "inactive_text_color", { PART_FG, GTK_STATE_FLAG_INSENSITIVE } },
    { "active_text_shadow_color", { PART_DARK, GTK_STATE_FLAG_SELECTED } },
    { "inactive_text_shadow_color", { PART_DARK, GTK_STATE_FLAG_INSENSITIVE } },
    { "active_border_color", { PART_FG, GTK_STATE_FLAG_NORMAL } },
    { "inactive_border_color", { PART_FG, GTK_STATE_FLAG_NORMAL } },
    { "active_color_1", { PART_BG, GTK_STATE_FLAG_SELECTED } },
    { "active_hilight_1", { PART_LIGHT, GTK_STATE_FLAG_SELECTED } },
    { "active_shadow_1", { PART_DARK, GTK_STATE_FLAG_SELECTED } },
    { "active_mid_1", { PART_MID, GTK_STATE_FLAG_SELECTED } },
    { "active_text_color_2", { PART_FG, GTK_STATE_FLAG_NORMAL } },
    { "active_color_2", { PART_BG, GTK_STATE_FLAG_NORMAL } },
    { "active_hilight_2", { PART_LIGHT, GTK_STATE_FLAG_NORMAL } },
    { "active_shadow_2", { PART_DARK, GTK_STATE_FLAG_NORMAL } },
    { "active_mid_2", { PART_MID, GTK_STATE_FLAG_NORMAL } },
    { "inactive_color_1", { PART_BG, GTK_STATE_FLAG_INSENSITIVE } },
    { "inactive_hilight_1", { PART_LIGHT, GTK_STATE_FLAG_INSENSITIVE } },
    { "inactive_shadow_1", { PART_DARK, GTK_STATE_FLAG_INSENSITIVE } },
    { "inactive_mid_1", { PART_MID, GTK_STATE_FLAG_INSENSITIVE } },
    { "inactive_text_color_2", { PART_FG, GTK_STATE_FLAG_INSENSITIVE } },
    { "inactive_color_2", { PART_BG, GTK_STATE_FLAG_NORMAL } },
    { "inactive_hilight_2", { PART_LIGHT, GTK_STATE_FLAG_NORMAL } },
    { "inactive_shadow_2", { PART_DARK, GTK_STATE_FLAG_NORMAL } },
    { "inactive_mid_2", { PART_MID, GTK_STATE_FLAG_NORMAL } },
};

typedef struct ui_color_source {
    const char *role;
    const char *named_color;
    style_query query;
} ui_color_source;

static const ui_color_source ui_color_sources[] = {
    { "background", "theme_bg_color", { PART_BG, GTK_STATE_FLAG_NORMAL } },
    { "foreground", "theme_fg_color", { PART_FG, GTK_STATE_FLAG_NORMAL } },
    { "selected_background", "theme_selected_bg_color", { PART_BG, GTK_STATE_FLAG_SELECTED } },
    { "selected_foreground", "theme_selected_fg_color", { PART_FG, GTK_STATE_FLAG_SELECTED } },
    { "border", "borders", { PART_DARK, GTK_STATE_FLAG_NORMAL } },
    { "insensitive_foreground", "insensitive_fg_color", { PART_FG, GTK_STATE_FLAG_INSENSITIVE } },
};

static void send_symbols(GtkWidget *widget);
static void send_ui_colors(GtkWidget *widget);
static void send_font(void);
static GdkRGBA ui_color(GtkWidget *widget, const ui_color_source *source);
static char *rgba_text(const GdkRGBA *color);
static int channel_byte(double channel);

void style_report_send(GtkWidget *widget)
{
    protocol_write(PROTOCOL_STYLE_BEGIN, NULL, NULL);
    send_symbols(widget);
    send_ui_colors(widget);
    send_font();
    protocol_write(PROTOCOL_STYLE_END, NULL, NULL);
}

static void send_symbols(GtkWidget *widget)
{
    for (size_t i = 0; i < G_N_ELEMENTS(symbol_sources); i++) {
        const symbol_source *source = &symbol_sources[i];
        char *value = ui_style_string(widget, &source->query);
        protocol_write(PROTOCOL_SYMBOL, source->name, value);
        g_free(value);
    }
}

static void send_ui_colors(GtkWidget *widget)
{
    for (size_t i = 0; i < G_N_ELEMENTS(ui_color_sources); i++) {
        GdkRGBA color = ui_color(widget, &ui_color_sources[i]);
        char *text = rgba_text(&color);
        protocol_write(PROTOCOL_COLOR, ui_color_sources[i].role, text);
        g_free(text);
    }
}

static void send_font(void)
{
    char *font = NULL;

    g_object_get(gtk_settings_get_default(), "gtk-font-name", &font, NULL);
    protocol_write(PROTOCOL_FONT, font ? font : "", NULL);
    g_free(font);
}

static GdkRGBA ui_color(GtkWidget *widget, const ui_color_source *source)
{
    GtkStyleContext *context = gtk_widget_get_style_context(widget);
    GdkRGBA color = { 0 };

    if (!gtk_style_context_lookup_color(context, source->named_color, &color)) {
        ui_style_color(widget, &source->query, &color);
    }
    return color;
}

static char *rgba_text(const GdkRGBA *color)
{
    return g_strdup_printf("#%02x%02x%02x%02x", channel_byte(color->red),
                           channel_byte(color->green), channel_byte(color->blue),
                           channel_byte(color->alpha));
}

static int channel_byte(double channel)
{
    return (int) (CLAMP(channel, 0.0, 1.0) * COLOR_MAX + 0.5);
}
