#ifndef COMPOSITOR_X11_BUS_NAME_H
#define COMPOSITOR_X11_BUS_NAME_H

#include <stdbool.h>
#include <stddef.h>

enum {
    X11_BUS_MACHINE_ID_LENGTH = 32,
};

bool x11_bus_machine_id(const char *text, char id[X11_BUS_MACHINE_ID_LENGTH + 1]);
bool x11_bus_selection_name(const char *user, const char *machine_id, char *name, size_t size);

#endif
