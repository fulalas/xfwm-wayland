#ifndef COMPOSITOR_WINDOW_MENU_H
#define COMPOSITOR_WINDOW_MENU_H

#include "server/server.h"

window_menus *window_menus_create(compositor *server);
void window_menus_destroy(window_menus *menus);

#endif
