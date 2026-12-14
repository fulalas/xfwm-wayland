#ifndef COMPOSITOR_XWAYLAND_BUS_H
#define COMPOSITOR_XWAYLAND_BUS_H

#include "x11_link.h"

typedef struct xwayland_bus xwayland_bus;

xwayland_bus *xwayland_bus_create(const x11_link *link);
void xwayland_bus_destroy(xwayland_bus *bus);
void xwayland_bus_link_ready(xwayland_bus *bus);

#endif
