#ifndef XFCE_PORTAL_BUS_H
#define XFCE_PORTAL_BUS_H

#include <gio/gio.h>
#include <stddef.h>

typedef struct portal_backend {
    void *self;
    void (*attach)(void *self, GDBusConnection *connection);
} portal_backend;

typedef struct portal_bus portal_bus;

portal_bus *portal_bus_create(const portal_backend *backends, size_t count);
void portal_bus_destroy(portal_bus *bus);

#endif
