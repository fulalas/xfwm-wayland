#include "xwayland_bus.h"

#include <glib.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wlr/util/log.h>

#include "x11_bus_name.h"

enum {
    SELECTION_NAME_MAX = 256,
};

struct xwayland_bus {
    const x11_link *link;
    char selection_name[SELECTION_NAME_MAX];
    bool named;
};

static const char *const machine_id_files[] = {"/var/lib/dbus/machine-id", "/etc/machine-id"};

static bool name_selection(xwayland_bus *bus);
static bool read_machine_id(char id[X11_BUS_MACHINE_ID_LENGTH + 1]);
static xcb_atom_t intern(xcb_connection_t *connection, const char *name);

xwayland_bus *xwayland_bus_create(const x11_link *link)
{
    xwayland_bus *bus = calloc(1, sizeof(*bus));
    if (bus != NULL) {
        bus->link = link;
        bus->named = name_selection(bus);
        if (!bus->named) {
            wlr_log(WLR_INFO, "no machine id or user name, X11 apps won't find the D-Bus bus");
        }
    }
    return bus;
}

void xwayland_bus_destroy(xwayland_bus *bus)
{
    free(bus);
}

void xwayland_bus_link_ready(xwayland_bus *bus)
{
    xcb_connection_t *connection = x11_link_connection(bus->link);
    const char *address = getenv("DBUS_SESSION_BUS_ADDRESS");
    if (connection == NULL || !bus->named || address == NULL || *address == '\0') {
        return;
    }
    xcb_atom_t selection = intern(connection, bus->selection_name);
    if (selection == XCB_ATOM_NONE) {
        wlr_log(WLR_ERROR, "cannot publish the D-Bus bus on XWayland");
        return;
    }
    x11_property note = {
        .atom = x11_link_atom(bus->link, ATOM_DBUS_SESSION_BUS_ADDRESS),
        .type = XCB_ATOM_STRING,
    };
    x11_bytes bytes = {address, (uint32_t) strlen(address)};
    if (x11_link_claim_selection(bus->link, selection, &note, bytes) == XCB_WINDOW_NONE) {
        wlr_log(WLR_INFO, "another D-Bus session bus is already published on XWayland");
        return;
    }
    x11_link_flush(bus->link);
}

static bool name_selection(xwayland_bus *bus)
{
    const struct passwd *user = getpwuid(getuid());
    char machine_id[X11_BUS_MACHINE_ID_LENGTH + 1];
    return user != NULL && read_machine_id(machine_id) &&
           x11_bus_selection_name(user->pw_name, machine_id, bus->selection_name,
                                  sizeof(bus->selection_name));
}

static bool read_machine_id(char id[X11_BUS_MACHINE_ID_LENGTH + 1])
{
    for (size_t i = 0; i < G_N_ELEMENTS(machine_id_files); i++) {
        gchar *text = NULL;
        bool found = g_file_get_contents(machine_id_files[i], &text, NULL, NULL) &&
                     x11_bus_machine_id(text, id);
        g_free(text);
        if (found) {
            return true;
        }
    }
    return false;
}

static xcb_atom_t intern(xcb_connection_t *connection, const char *name)
{
    xcb_intern_atom_reply_t *reply = xcb_intern_atom_reply(
        connection, xcb_intern_atom(connection, 0, (uint16_t) strlen(name), name), NULL);
    xcb_atom_t atom = reply != NULL ? reply->atom : XCB_ATOM_NONE;
    free(reply);
    return atom;
}
