#include "portal_bus.h"

static const char bus_name[] = "org.freedesktop.impl.portal.desktop.xfwm";

struct portal_bus {
    portal_backend *backends;
    size_t count;
    guint owner;
};

static void on_bus_acquired(GDBusConnection *connection, const char *name, gpointer data);

portal_bus *portal_bus_create(const portal_backend *backends, size_t count)
{
    portal_bus *bus = g_new0(portal_bus, 1);

    bus->backends = g_memdup2(backends, sizeof(*backends) * count);
    bus->count = count;
    bus->owner = g_bus_own_name(G_BUS_TYPE_SESSION, bus_name, G_BUS_NAME_OWNER_FLAGS_NONE,
                                on_bus_acquired, NULL, NULL, bus, NULL);
    return bus;
}

void portal_bus_destroy(portal_bus *bus)
{
    if (bus == NULL) {
        return;
    }
    g_bus_unown_name(bus->owner);
    g_free(bus->backends);
    g_free(bus);
}

static void on_bus_acquired(GDBusConnection *connection, const char *name, gpointer data)
{
    (void) name;
    portal_bus *bus = data;

    for (size_t i = 0; i < bus->count; i++) {
        bus->backends[i].attach(bus->backends[i].self, connection);
    }
}
