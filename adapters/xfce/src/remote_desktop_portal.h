#ifndef XFCE_REMOTE_DESKTOP_PORTAL_H
#define XFCE_REMOTE_DESKTOP_PORTAL_H

#include <gio/gio.h>
#include <stdbool.h>

#include "compositor/remote_input.h"

typedef struct remote_desktop_portal remote_desktop_portal;

typedef struct remote_desktop_listener {
    void *self;
    void (*active)(void *self, bool active);
    void (*input)(void *self, const remote_input_event *event);
} remote_desktop_listener;

remote_desktop_portal *remote_desktop_portal_create(const remote_desktop_listener *listener);
void remote_desktop_portal_destroy(remote_desktop_portal *portal);
void remote_desktop_portal_attach(void *portal, GDBusConnection *connection);

#endif
