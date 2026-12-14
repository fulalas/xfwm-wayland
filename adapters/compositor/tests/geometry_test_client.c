#include "geometry_test_client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-client.h>

#include "wlr-foreign-toplevel-management-unstable-v1-client-protocol.h"
#include "xfwm-window-geometry-v1-client-protocol.h"

enum {
    WLR_TOPLEVEL_VERSION = 3,
};

struct geometry_test_client {
    struct wl_display *display;
    struct wl_registry *registry;
    struct zwlr_foreign_toplevel_manager_v1 *toplevels;
    struct xfwm_window_geometry_manager_v1 *manager;
    struct zwlr_foreign_toplevel_handle_v1 *toplevel;
    struct xfwm_window_geometry_v1 *geometry;
    uint32_t version;
    geometry_test_events events;
};

static void handle_geometry(void *data, struct xfwm_window_geometry_v1 *geometry, int32_t x,
                            int32_t y, uint32_t width, uint32_t height)
{
    (void) geometry;
    geometry_test_client *client = data;
    client->events.geometry_count++;
    client->events.x = x;
    client->events.y = y;
    client->events.width = width;
    client->events.height = height;
}

static void handle_stacking(void *data, struct xfwm_window_geometry_v1 *geometry,
                            uint32_t position)
{
    (void) geometry;
    geometry_test_client *client = data;
    client->events.stacking_count++;
    client->events.place = position;
}

static void handle_process(void *data, struct xfwm_window_geometry_v1 *geometry, uint32_t pid)
{
    (void) geometry;
    geometry_test_client *client = data;
    client->events.process_count++;
    client->events.pid = pid;
    client->events.process_first = client->events.geometry_count == 0;
}

static const struct xfwm_window_geometry_v1_listener geometry_listener = {
    .geometry = handle_geometry,
    .stacking = handle_stacking,
    .process = handle_process,
};

static void handle_toplevel(void *data, struct zwlr_foreign_toplevel_manager_v1 *manager,
                            struct zwlr_foreign_toplevel_handle_v1 *toplevel)
{
    (void) manager;
    geometry_test_client *client = data;
    client->toplevel = toplevel;
}

static void handle_finished(void *data, struct zwlr_foreign_toplevel_manager_v1 *manager)
{
    (void) data;
    (void) manager;
}

static const struct zwlr_foreign_toplevel_manager_v1_listener toplevels_listener = {
    .toplevel = handle_toplevel,
    .finished = handle_finished,
};

static void handle_global(void *data, struct wl_registry *registry, uint32_t name,
                          const char *interface, uint32_t version)
{
    (void) version;
    geometry_test_client *client = data;
    if (strcmp(interface, zwlr_foreign_toplevel_manager_v1_interface.name) == 0) {
        client->toplevels = wl_registry_bind(registry, name,
                                             &zwlr_foreign_toplevel_manager_v1_interface,
                                             WLR_TOPLEVEL_VERSION);
        zwlr_foreign_toplevel_manager_v1_add_listener(client->toplevels, &toplevels_listener,
                                                      client);
    } else if (strcmp(interface, xfwm_window_geometry_manager_v1_interface.name) == 0) {
        client->manager =
            wl_registry_bind(registry, name, &xfwm_window_geometry_manager_v1_interface,
                             client->version);
    }
}

static void handle_global_remove(void *data, struct wl_registry *registry, uint32_t name)
{
    (void) data;
    (void) registry;
    (void) name;
}

static const struct wl_registry_listener registry_listener = {
    .global = handle_global,
    .global_remove = handle_global_remove,
};

geometry_test_client *geometry_test_client_connect(int fd, uint32_t version)
{
    geometry_test_client *client = calloc(1, sizeof(*client));
    if (client == NULL) {
        return NULL;
    }
    client->version = version;
    client->display = wl_display_connect_to_fd(fd);
    if (client->display == NULL) {
        free(client);
        return NULL;
    }
    client->registry = wl_display_get_registry(client->display);
    wl_registry_add_listener(client->registry, &registry_listener, client);
    return client;
}

void geometry_test_client_destroy(geometry_test_client *client)
{
    geometry_test_client_unfollow(client);
    if (client->toplevel != NULL) {
        zwlr_foreign_toplevel_handle_v1_destroy(client->toplevel);
    }
    if (client->manager != NULL) {
        xfwm_window_geometry_manager_v1_destroy(client->manager);
    }
    if (client->toplevels != NULL) {
        zwlr_foreign_toplevel_manager_v1_destroy(client->toplevels);
    }
    wl_registry_destroy(client->registry);
    wl_display_disconnect(client->display);
    free(client);
}

void geometry_test_client_flush(geometry_test_client *client)
{
    wl_display_flush(client->display);
}

void geometry_test_client_read(geometry_test_client *client)
{
    if (wl_display_prepare_read(client->display) == 0) {
        wl_display_read_events(client->display);
    }
    wl_display_dispatch_pending(client->display);
    int error = wl_display_get_error(client->display);
    if (error != 0) {
        fprintf(stderr, "test client failed: %s\n", strerror(error));
        abort();
    }
}

bool geometry_test_client_ready(const geometry_test_client *client)
{
    return client->toplevels != NULL && client->manager != NULL;
}

bool geometry_test_client_has_toplevel(const geometry_test_client *client)
{
    return client->toplevel != NULL;
}

void geometry_test_client_follow(geometry_test_client *client)
{
    client->geometry =
        xfwm_window_geometry_manager_v1_get_window_geometry(client->manager, client->toplevel);
    xfwm_window_geometry_v1_add_listener(client->geometry, &geometry_listener, client);
}

void geometry_test_client_unfollow(geometry_test_client *client)
{
    if (client->geometry != NULL) {
        xfwm_window_geometry_v1_destroy(client->geometry);
        client->geometry = NULL;
    }
}

const geometry_test_events *geometry_test_client_events(const geometry_test_client *client)
{
    return &client->events;
}
