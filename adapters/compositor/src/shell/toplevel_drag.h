#ifndef COMPOSITOR_TOPLEVEL_DRAG_H
#define COMPOSITOR_TOPLEVEL_DRAG_H

#include "server/server.h"

struct wlr_scene_node;

toplevel_drags *toplevel_drags_create(compositor *server);
void toplevel_drags_destroy(toplevel_drags *drags);
void toplevel_drags_started(toplevel_drags *drags);
bool toplevel_drags_moving(const toplevel_drags *drags);
struct wlr_scene_node *toplevel_drags_node(const toplevel_drags *drags);

#endif
