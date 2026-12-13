#ifndef COMPOSITOR_WINDOW_GEOMETRY_H
#define COMPOSITOR_WINDOW_GEOMETRY_H

#include "foreign_toplevel_private.h"

window_geometries *window_geometries_create(compositor *server, foreign_toplevels *toplevels);
void window_geometries_destroy(window_geometries *geometries);
void window_geometries_publish(toplevel_entry *entry);
void window_geometries_detach(toplevel_entry *entry);

#endif
