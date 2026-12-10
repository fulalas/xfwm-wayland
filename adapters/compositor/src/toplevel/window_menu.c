#include <glib.h>
#include <stdlib.h>
#include <string.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/util/addon.h>
#include <wlr/xwayland/xwayland.h>

#include "appmenu-protocol.h"
#include "shell/view.h"
#include "util/listener.h"
#include "util/resource.h"
#include "window_menu.h"
#include "xfwm-window-menu-v1-protocol.h"

enum {
    MENU_SERVICE_MAX = 255,
    MENU_PATH_MAX = 1024,
};

typedef struct menu_address {
    window_menus *owner;
    struct wlr_surface *surface;
    struct wlr_addon addon;
    char *service;
    char *path;
} menu_address;

struct window_menus {
    compositor *server;
    struct wl_global *apps;
    struct wl_global *panel;
    struct wl_list panels;
    struct wl_listener changed;
    struct wl_listener unmapped;
    struct wl_event_source *publish;
    view *focused;
    char *title;
    char *app_id;
};

static void bind_apps(struct wl_client *client, void *data, uint32_t version, uint32_t id);
static void bind_panel(struct wl_client *client, void *data, uint32_t version, uint32_t id);
static void handle_create(struct wl_client *client, struct wl_resource *manager, uint32_t id,
                          struct wl_resource *surface);
static void handle_set_address(struct wl_client *client, struct wl_resource *resource,
                               const char *service, const char *path);
static void handle_address_destroy(struct wl_resource *resource);
static void handle_surface_gone(struct wlr_addon *addon);
static void detach(menu_address *address);
static void refresh_if_focused(menu_address *address);
static void handle_changed(struct wl_listener *listener, void *data);
static void handle_unmapped(struct wl_listener *listener, void *data);
static bool names_changed(const window_menus *menus, const wm_window_view *state);
static void remember_names(window_menus *menus);
static void schedule(window_menus *menus);
static void publish(void *data);
static void send_state(const window_menus *menus, struct wl_resource *panel);

static const struct org_kde_kwin_appmenu_manager_interface apps_impl = {
    .create = handle_create,
    .release = resource_handle_destroy,
};

static const struct org_kde_kwin_appmenu_interface address_impl = {
    .set_address = handle_set_address,
    .release = resource_handle_destroy,
};

static const struct xfwm_window_menu_v1_interface panel_impl = {
    .destroy = resource_handle_destroy,
};

static const struct wlr_addon_interface addon_impl = {
    .name = "xfwm-window-menu",
    .destroy = handle_surface_gone,
};

window_menus *window_menus_create(compositor *server)
{
    window_menus *m = calloc(1, sizeof(*m));
    if (m == NULL) {
        return NULL;
    }
    m->server = server;
    wl_list_init(&m->panels);
    m->apps = wl_global_create(server->display, &org_kde_kwin_appmenu_manager_interface, 2, m,
                               bind_apps);
    m->panel = wl_global_create(server->display, &xfwm_window_menu_v1_interface, 1, m, bind_panel);
    listener_connect(&m->changed, &server->view_events.changed, handle_changed);
    listener_connect(&m->unmapped, &server->view_events.unmapped, handle_unmapped);
    return m;
}

void window_menus_destroy(window_menus *m)
{
    listener_disconnect(&m->changed);
    listener_disconnect(&m->unmapped);
    if (m->publish != NULL) {
        wl_event_source_remove(m->publish);
    }
    if (m->apps != NULL) {
        wl_global_destroy(m->apps);
    }
    if (m->panel != NULL) {
        wl_global_destroy(m->panel);
    }
    g_free(m->title);
    g_free(m->app_id);
    free(m);
}

static void bind_apps(struct wl_client *client, void *data, uint32_t version, uint32_t id)
{
    resource_bind(client, &org_kde_kwin_appmenu_manager_interface, version, id, &apps_impl, data,
                  NULL);
}

static void bind_panel(struct wl_client *client, void *data, uint32_t version, uint32_t id)
{
    window_menus *m = data;
    struct wl_resource *panel = resource_bind(client, &xfwm_window_menu_v1_interface, version, id,
                                              &panel_impl, m, resource_unlink);
    if (panel != NULL) {
        wl_list_insert(&m->panels, wl_resource_get_link(panel));
        send_state(m, panel);
    }
}

static void handle_create(struct wl_client *client, struct wl_resource *manager, uint32_t id,
                          struct wl_resource *surface)
{
    menu_address *a = calloc(1, sizeof(*a));
    if (a == NULL) {
        wl_client_post_no_memory(client);
        return;
    }
    if (resource_bind(client, &org_kde_kwin_appmenu_interface, wl_resource_get_version(manager),
                      id, &address_impl, a, handle_address_destroy) == NULL) {
        free(a);
        return;
    }
    a->owner = wl_resource_get_user_data(manager);
    a->surface = wlr_surface_from_resource(surface);
    struct wlr_addon *old = wlr_addon_find(&a->surface->addons, a->owner, &addon_impl);
    if (old != NULL) {
        menu_address *previous = wl_container_of(old, previous, addon);
        detach(previous);
    }
    wlr_addon_init(&a->addon, &a->surface->addons, a->owner, &addon_impl);
}

static void handle_set_address(struct wl_client *client, struct wl_resource *resource,
                               const char *service, const char *path)
{
    (void) client;
    menu_address *a = wl_resource_get_user_data(resource);
    g_free(a->service);
    g_free(a->path);
    bool valid = service[0] != '\0' && strlen(service) <= MENU_SERVICE_MAX &&
                 strlen(path) <= MENU_PATH_MAX && g_variant_is_object_path(path);
    a->service = valid ? g_strdup(service) : NULL;
    a->path = valid ? g_strdup(path) : NULL;
    refresh_if_focused(a);
}

static void handle_address_destroy(struct wl_resource *resource)
{
    menu_address *a = wl_resource_get_user_data(resource);
    detach(a);
    g_free(a->service);
    g_free(a->path);
    free(a);
}

static void handle_surface_gone(struct wlr_addon *addon)
{
    menu_address *a = wl_container_of(addon, a, addon);
    detach(a);
}

static void detach(menu_address *a)
{
    if (a->surface != NULL) {
        refresh_if_focused(a);
        wlr_addon_finish(&a->addon);
        a->surface = NULL;
    }
}

static void refresh_if_focused(menu_address *a)
{
    window_menus *m = a->owner;
    if (a->surface != NULL && m->focused != NULL && view_surface(m->focused) == a->surface) {
        schedule(m);
    }
}

static void handle_changed(struct wl_listener *listener, void *data)
{
    window_menus *m = wl_container_of(listener, m, changed);
    view *v = data;
    bool focused = view_window(v) != NULL && view_state(v)->activated;
    if (focused != (v == m->focused)) {
        m->focused = focused ? v : NULL;
        schedule(m);
    } else if (focused && names_changed(m, view_state(v))) {
        schedule(m);
    }
}

static void handle_unmapped(struct wl_listener *listener, void *data)
{
    window_menus *m = wl_container_of(listener, m, unmapped);
    if (data == m->focused) {
        m->focused = NULL;
        schedule(m);
    }
}

static bool names_changed(const window_menus *m, const wm_window_view *state)
{
    return g_strcmp0(m->title, state->title) != 0 || g_strcmp0(m->app_id, state->app_id) != 0;
}

static void remember_names(window_menus *m)
{
    const wm_window_view *state = m->focused != NULL ? view_state(m->focused) : NULL;
    g_free(m->title);
    g_free(m->app_id);
    m->title = state != NULL ? g_strdup(state->title) : NULL;
    m->app_id = state != NULL ? g_strdup(state->app_id) : NULL;
}

static void schedule(window_menus *m)
{
    if (m->publish == NULL) {
        m->publish = wl_event_loop_add_idle(m->server->loop, publish, m);
    }
}

static void publish(void *data)
{
    window_menus *m = data;
    m->publish = NULL;
    remember_names(m);
    struct wl_resource *panel;
    wl_resource_for_each(panel, &m->panels) {
        send_state(m, panel);
    }
}

static void send_state(const window_menus *m, struct wl_resource *panel)
{
    if (m->focused == NULL) {
        xfwm_window_menu_v1_send_unfocused(panel);
        return;
    }
    const wm_window_view *state = view_state(m->focused);
    struct wlr_surface *surface = view_surface(m->focused);
    struct wlr_addon *addon =
        surface != NULL ? wlr_addon_find(&surface->addons, m, &addon_impl) : NULL;
    const menu_address *a = addon != NULL ? wl_container_of(addon, a, addon) : NULL;
    struct wlr_xwayland_surface *x11 =
        surface != NULL ? wlr_xwayland_surface_try_from_wlr_surface(surface) : NULL;
    pid_t pid = view_pid(m->focused);
    xfwm_window_menu_v1_send_focused(panel, state->app_id, state->title,
                                     pid > 0 ? (uint32_t) pid : 0, a != NULL ? a->service : NULL,
                                     a != NULL ? a->path : NULL, x11 != NULL ? x11->window_id : 0);
}
