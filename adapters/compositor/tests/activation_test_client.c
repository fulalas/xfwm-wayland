#include "activation_test_client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-client.h>

#include "xdg-activation-v1-client-protocol.h"

struct activation_test_client {
    struct wl_display *display;
    struct wl_registry *registry;
    struct wl_seat *seat;
    struct wl_compositor *compositor;
    struct wl_surface *surface;
    struct xdg_activation_v1 *activation;
    struct xdg_activation_token_v1 *pending;
    char token[64];
};

static void handle_global(void *data, struct wl_registry *registry, uint32_t name,
                          const char *interface, uint32_t version)
{
    (void) version;
    activation_test_client *client = data;
    if (strcmp(interface, wl_seat_interface.name) == 0) {
        client->seat = wl_registry_bind(registry, name, &wl_seat_interface, 1);
    } else if (strcmp(interface, wl_compositor_interface.name) == 0) {
        client->compositor = wl_registry_bind(registry, name, &wl_compositor_interface, 1);
    } else if (strcmp(interface, xdg_activation_v1_interface.name) == 0) {
        client->activation = wl_registry_bind(registry, name, &xdg_activation_v1_interface, 1);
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

static void handle_done(void *data, struct xdg_activation_token_v1 *token, const char *name)
{
    activation_test_client *client = data;
    snprintf(client->token, sizeof(client->token), "%s", name);
    xdg_activation_token_v1_destroy(token);
    client->pending = NULL;
}

static const struct xdg_activation_token_v1_listener token_listener = {
    .done = handle_done,
};

activation_test_client *activation_test_client_connect(int fd)
{
    activation_test_client *client = calloc(1, sizeof(*client));
    if (client == NULL) {
        return NULL;
    }
    client->display = wl_display_connect_to_fd(fd);
    if (client->display == NULL) {
        free(client);
        return NULL;
    }
    client->registry = wl_display_get_registry(client->display);
    wl_registry_add_listener(client->registry, &registry_listener, client);
    return client;
}

void activation_test_client_destroy(activation_test_client *client)
{
    if (client->pending != NULL) {
        xdg_activation_token_v1_destroy(client->pending);
    }
    if (client->surface != NULL) {
        wl_surface_destroy(client->surface);
    }
    if (client->compositor != NULL) {
        wl_compositor_destroy(client->compositor);
    }
    if (client->activation != NULL) {
        xdg_activation_v1_destroy(client->activation);
    }
    if (client->seat != NULL) {
        wl_seat_destroy(client->seat);
    }
    wl_registry_destroy(client->registry);
    wl_display_disconnect(client->display);
    free(client);
}

void activation_test_client_flush(activation_test_client *client)
{
    wl_display_flush(client->display);
}

void activation_test_client_read(activation_test_client *client)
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

bool activation_test_client_ready(const activation_test_client *client)
{
    return client->seat != NULL && client->compositor != NULL && client->activation != NULL;
}

void activation_test_client_request_token(activation_test_client *client, bool with_serial,
                                          uint32_t serial, bool lost_surface)
{
    client->token[0] = '\0';
    client->pending = xdg_activation_v1_get_activation_token(client->activation);
    xdg_activation_token_v1_add_listener(client->pending, &token_listener, client);
    if (with_serial) {
        xdg_activation_token_v1_set_serial(client->pending, serial, client->seat);
    }
    if (lost_surface) {
        struct wl_surface *surface = wl_compositor_create_surface(client->compositor);
        xdg_activation_token_v1_set_surface(client->pending, surface);
        wl_surface_destroy(surface);
    }
    xdg_activation_token_v1_commit(client->pending);
}

void activation_test_client_activate(activation_test_client *client)
{
    if (client->surface == NULL) {
        client->surface = wl_compositor_create_surface(client->compositor);
    }
    xdg_activation_v1_activate(client->activation, client->token, client->surface);
}

const char *activation_test_client_token(const activation_test_client *client)
{
    return client->token;
}
