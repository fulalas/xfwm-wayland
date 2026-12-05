#ifndef HELPER_UI_STYLE_H
#define HELPER_UI_STYLE_H

#include <gtk/gtk.h>

typedef enum style_part {
    PART_FG,
    PART_BG,
    PART_LIGHT,
    PART_DARK,
    PART_MID,
} style_part;

typedef struct style_query {
    style_part part;
    GtkStateFlags state;
} style_query;

void ui_style_color(GtkWidget *widget, const style_query *query, GdkRGBA *rgba);
char *ui_style_string(GtkWidget *widget, const style_query *query);

#endif
