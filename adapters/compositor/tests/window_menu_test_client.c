#include "window_menu_test_client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-client.h>

#include "appmenu-client-protocol.h"
#include "xfwm-window-menu-v1-client-protocol.h"

enum {
    MENU_SLOTS = 4,
    APPMENU_VERSION = 2,
};

struct window_menu_test_client {
    struct wl_display *display;
    struct wl_registry *registry;
    struct wl_compositor *compositor;
    struct org_kde_kwin_appmenu_manager *manager;
    struct xfwm_window_menu_v1 *panel;
    struct wl_surface *surface;
    struct org_kde_kwin_appmenu *menus[MENU_SLOTS];
    int menu_count;
    int event_count;
    window_menu_test_event last;
};

static void copy_text(char *target, const char *text, bool *present)
{
    snprintf(target, WINDOW_MENU_TEST_TEXT_MAX, "%s", text != NULL ? text : "");
    if (present != NULL) {
        *present = text != NULL;
    }
}

static void handle_focused(void *data, struct xfwm_window_menu_v1 *panel, const char *app_id,
                           const char *title, uint32_t pid, const char *service,
                           const char *object_path, uint32_t x11_window)
{
    (void) panel;
    window_menu_test_client *client = data;
    window_menu_test_event *event = &client->last;
    event->focused = true;
    event->pid = pid;
    event->x11_window = x11_window;
    copy_text(event->app_id, app_id, NULL);
    copy_text(event->title, title, NULL);
    copy_text(event->service, service, &event->has_service);
    copy_text(event->path, object_path, &event->has_path);
    client->event_count++;
}

static void handle_unfocused(void *data, struct xfwm_window_menu_v1 *panel)
{
    (void) panel;
    window_menu_test_client *client = data;
    memset(&client->last, 0, sizeof(client->last));
    client->event_count++;
}

static const struct xfwm_window_menu_v1_listener panel_listener = {
    .focused = handle_focused,
    .unfocused = handle_unfocused,
};

static void handle_global(void *data, struct wl_registry *registry, uint32_t name,
                          const char *interface, uint32_t version)
{
    (void) version;
    window_menu_test_client *client = data;
    if (strcmp(interface, wl_compositor_interface.name) == 0) {
        client->compositor = wl_registry_bind(registry, name, &wl_compositor_interface, 1);
    } else if (strcmp(interface, org_kde_kwin_appmenu_manager_interface.name) == 0) {
        client->manager = wl_registry_bind(registry, name, &org_kde_kwin_appmenu_manager_interface,
                                           APPMENU_VERSION);
    } else if (strcmp(interface, xfwm_window_menu_v1_interface.name) == 0) {
        client->panel = wl_registry_bind(registry, name, &xfwm_window_menu_v1_interface, 1);
        xfwm_window_menu_v1_add_listener(client->panel, &panel_listener, client);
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

window_menu_test_client *window_menu_test_client_connect(int fd)
{
    window_menu_test_client *client = calloc(1, sizeof(*client));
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

void window_menu_test_client_destroy(window_menu_test_client *client)
{
    for (int i = 0; i < client->menu_count; i++) {
        if (client->menus[i] != NULL) {
            org_kde_kwin_appmenu_release(client->menus[i]);
        }
    }
    if (client->surface != NULL) {
        wl_surface_destroy(client->surface);
    }
    if (client->manager != NULL) {
        org_kde_kwin_appmenu_manager_release(client->manager);
    }
    if (client->panel != NULL) {
        xfwm_window_menu_v1_destroy(client->panel);
    }
    if (client->compositor != NULL) {
        wl_compositor_destroy(client->compositor);
    }
    wl_registry_destroy(client->registry);
    wl_display_disconnect(client->display);
    free(client);
}

void window_menu_test_client_flush(window_menu_test_client *client)
{
    wl_display_flush(client->display);
}

void window_menu_test_client_read(window_menu_test_client *client)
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

bool window_menu_test_client_ready(const window_menu_test_client *client)
{
    return client->compositor != NULL && client->manager != NULL && client->panel != NULL;
}

uint32_t window_menu_test_client_create_surface(window_menu_test_client *client)
{
    client->surface = wl_compositor_create_surface(client->compositor);
    return wl_proxy_get_id((struct wl_proxy *) client->surface);
}

void window_menu_test_client_attach_menu(window_menu_test_client *client, const char *service,
                                         const char *path)
{
    if (client->menu_count == MENU_SLOTS) {
        abort();
    }
    struct org_kde_kwin_appmenu *menu =
        org_kde_kwin_appmenu_manager_create(client->manager, client->surface);
    org_kde_kwin_appmenu_set_address(menu, service, path);
    client->menus[client->menu_count++] = menu;
}

void window_menu_test_client_release_menu(window_menu_test_client *client)
{
    struct org_kde_kwin_appmenu **menu = &client->menus[client->menu_count - 1];
    org_kde_kwin_appmenu_release(*menu);
    *menu = NULL;
}

int window_menu_test_client_event_count(const window_menu_test_client *client)
{
    return client->event_count;
}

const window_menu_test_event *window_menu_test_client_last_event(
    const window_menu_test_client *client)
{
    return &client->last;
}
