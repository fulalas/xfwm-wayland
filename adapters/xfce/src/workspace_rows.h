#ifndef XFCE_WORKSPACE_ROWS_H
#define XFCE_WORKSPACE_ROWS_H

#include <glib-object.h>
#include <stdbool.h>

int pager_rows_from(GHashTable *plugins);
bool pager_rows_property(const char *property);

#endif
