#ifndef COMPOSITOR_TOPLEVEL_DRAG_H
#define COMPOSITOR_TOPLEVEL_DRAG_H

#include "server/server.h"

struct wlr_scene_node;

toplevel_drags *toplevel_drags_create(compositor *server);
void toplevel_drags_destroy(toplevel_drags *drags);
void toplevel_drags_moved(toplevel_drags *drags, double x, double y);
struct wlr_scene_node *toplevel_drags_node(const toplevel_drags *drags);

#endif
