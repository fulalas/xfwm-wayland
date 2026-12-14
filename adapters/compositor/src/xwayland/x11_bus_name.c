#include "x11_bus_name.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

bool x11_bus_machine_id(const char *text, char id[X11_BUS_MACHINE_ID_LENGTH + 1])
{
    if (text == NULL) {
        return false;
    }
    while (isspace((unsigned char) *text)) {
        text++;
    }
    size_t length = 0;
    while (isxdigit((unsigned char) text[length])) {
        length++;
    }
    for (const char *rest = text + length; *rest != '\0'; rest++) {
        if (!isspace((unsigned char) *rest)) {
            return false;
        }
    }
    if (length != X11_BUS_MACHINE_ID_LENGTH) {
        return false;
    }
    memcpy(id, text, length);
    id[length] = '\0';
    return true;
}

bool x11_bus_selection_name(const char *user, const char *machine_id, char *name, size_t size)
{
    if (user == NULL || *user == '\0' || machine_id == NULL || *machine_id == '\0') {
        return false;
    }
    int written = snprintf(name, size, "_DBUS_SESSION_BUS_SELECTION_%s_%s", user, machine_id);
    return written > 0 && (size_t) written < size;
}
