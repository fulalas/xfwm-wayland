#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wlr/types/wlr_buffer.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/util/log.h>
#include <wlr/xcursor.h>
#include <wlr/xwayland/server.h>
#include <wlr/xwayland/xwayland.h>

#include "cursor/xcursor_cache.h"
#include "render/cairo_buffer.h"
#include "input/keyboard_grabs.h"
#include "util/listener.h"
#include "input/seat.h"
#include "output/xdg_output.h"
#include "x11_access.h"
#include "x11_scale.h"
#include "xwayland_ewmh.h"
#include "xwayland_shell_private.h"
#include "xwayland_startup.h"
#include "xwayland_view.h"
#include "xwayland_bus.h"
#include "xwayland_xsettings.h"

enum {
    BYTES_PER_PIXEL = 4,
    STARTUP_HOLD_MS = 2000,
};

static bool create_parts(xwayland_shell *shell);
static wm_size surface_size(void *data, struct wlr_surface *surface, wm_size buffer);
static void hold_clients(xwayland_shell *shell);
#if HAVE_WLR_XWAYLAND_HOLD
static void handle_server_ready(struct wl_listener *listener, void *data);
static void release_clients(void *data);
#endif
static void handle_ready(struct wl_listener *listener, void *data);
static void handle_new_surface(struct wl_listener *listener, void *data);
static void handle_startup_done(struct wl_listener *listener, void *data);
static bool handle_x11_event(struct wlr_xwayland *wlr, xcb_generic_event_t *event);
static void set_default_cursor(xwayland_shell *shell);

xwayland_shell *xwayland_shell_create(compositor *server)
{
    xwayland_shell *shell = calloc(1, sizeof(*shell));
    if (shell == NULL) {
        return NULL;
    }
    shell->server = server;
    shell->scale = 1.0;
    wl_list_init(&shell->views);
    wl_list_init(&shell->server_ready.link);
    wl_list_init(&shell->ready.link);
    wl_list_init(&shell->new_surface.link);
    wl_list_init(&shell->startup_done.link);
    xwayland_restart_init(shell);
    if (!create_parts(shell)) {
        xwayland_shell_destroy(shell);
        return NULL;
    }
    xwayland_shell_update_scale(shell);
    xwayland_shell_start(shell);
    return shell;
}

void xwayland_shell_destroy(xwayland_shell *shell)
{
    xwayland_restart_finish(shell);
    xwayland_shell_stop(shell);
    if (shell->grabs != NULL) {
        keyboard_grabs_destroy(shell->grabs);
    }
    xwayland_startup_destroy(shell->startup);
    if (shell->bus != NULL) {
        xwayland_bus_destroy(shell->bus);
    }
    if (shell->xsettings != NULL) {
        xwayland_xsettings_destroy(shell->xsettings);
    }
    if (shell->ewmh != NULL) {
        xwayland_ewmh_destroy(shell->ewmh);
    }
    if (shell->scaled != NULL) {
        scaled_surfaces_destroy(shell->scaled);
    }
    free(shell);
}

bool xwayland_shell_start(xwayland_shell *shell)
{
    compositor *server = shell->server;
    shell->wlr = wlr_xwayland_create(server->display, server->globals.compositor, true);
    if (shell->wlr == NULL) {
        wlr_log(WLR_ERROR, "cannot start XWayland, X11 applications are unavailable");
        return false;
    }
    shell->wlr->data = shell;
    shell->wlr->user_event_handler = handle_x11_event;
    snprintf(shell->display_name, sizeof(shell->display_name), "%s", shell->wlr->display_name);
    hold_clients(shell);
    listener_connect(&shell->ready, &shell->wlr->events.ready, handle_ready);
    listener_connect(&shell->new_surface, &shell->wlr->events.new_surface, handle_new_surface);
    listener_connect(&shell->startup_done, &shell->wlr->events.remove_startup_info,
                     handle_startup_done);
    xwayland_restart_watch(shell);
    return true;
}

void xwayland_shell_stop(xwayland_shell *shell)
{
    memset(shell->startup_ids, 0, sizeof(shell->startup_ids));
    xwayland_restart_unwatch(shell);
    if (shell->startup != NULL) {
        xwayland_startup_cancel(shell->startup);
    }
    listener_disconnect(&shell->server_ready);
    listener_disconnect(&shell->ready);
    listener_disconnect(&shell->new_surface);
    listener_disconnect(&shell->startup_done);
    x11_link_detach(&shell->link);
    if (shell->wlr != NULL) {
        wlr_xwayland_destroy(shell->wlr);
        shell->wlr = NULL;
    }
}

const char *xwayland_shell_display_name(const xwayland_shell *shell)
{
    return shell != NULL && shell->wlr != NULL ? shell->display_name : NULL;
}

wm_rect xwayland_shell_apply_struts(const xwayland_shell *shell, const output *o, wm_rect usable)
{
    struct wlr_box root = {0};
    wlr_output_layout_get_box(shell->server->layout, NULL, &root);
    double scale = xwayland_shell_scale(shell);
    strut_context context = {
        .output = x11_scale_rect_to_x(scale, output_full(o)),
        .root = x11_scale_rect_to_x(scale, (wm_rect){root.x, root.y, root.width, root.height}),
    };
    wm_rect x_usable = x11_scale_rect_to_x(scale, usable);
    return x11_scale_rect_from_x(scale,
                                 xwayland_views_apply_struts(&shell->views, &context, x_usable));
}

void xwayland_shell_publish_workspaces(xwayland_shell *shell, const wm_workspaces_view *view)
{
    xwayland_ewmh_publish_workspaces(shell->ewmh, view);
}

void xwayland_shell_outputs_arranged(xwayland_shell *shell)
{
    xwayland_ewmh_publish_outputs(shell->ewmh);
}

const x11_link *xwayland_shell_link(const xwayland_shell *shell)
{
    return &shell->link;
}

struct wl_client *xwayland_shell_client(const xwayland_shell *shell)
{
    if (shell->wlr == NULL || shell->wlr->server == NULL) {
        return NULL;
    }
    return shell->wlr->server->client;
}

bool xwayland_shell_grabs_keyboard(const xwayland_shell *shell, struct wlr_surface *focused)
{
    return shell != NULL && keyboard_grabs_hold(shell->grabs, focused);
}

void xwayland_shell_update_scale(xwayland_shell *shell)
{
    compositor *server = shell->server;
    bool unscaled = server->config.compositing.xwayland_zero_scaling && server->outputs != NULL;
    double scale = unscaled ? outputs_max_scale(server->outputs) : 1.0;
    if (scale == shell->scale) {
        return;
    }
    shell->scale = scale;
    scaled_surfaces_set_scale(shell->scaled, scale);
    if (server->xdg_outputs != NULL) {
        xdg_outputs_refresh(server->xdg_outputs);
    }
    xwayland_views_rescale(&shell->views);
    xwayland_xsettings_reload(shell->xsettings);
    if (server->outputs != NULL) {
        outputs_schedule_arrange(server->outputs);
    }
}

double xwayland_shell_scale(const xwayland_shell *shell)
{
    return shell != NULL ? shell->scale : 1.0;
}

wm_rect xwayland_shell_logical_rect(const xwayland_shell *shell,
                                    const struct wlr_xwayland_surface *xsurface)
{
    wm_rect x = {xsurface->x, xsurface->y, xsurface->width, xsurface->height};
    return x11_scale_rect_from_x(xwayland_shell_scale(shell), x);
}

wm_rect xwayland_shell_drawn_rect(const xwayland_shell *shell,
                                  const struct wlr_xwayland_surface *xsurface)
{
    wm_rect x = {xsurface->x, xsurface->y, xsurface->width, xsurface->height};
    double scale = xwayland_shell_scale(shell);
    wm_size size = x11_scale_placed_size_from_x(scale, x);
    return (wm_rect){x11_scale_from_x(scale, x.x), x11_scale_from_x(scale, x.y), size.width,
                     size.height};
}

struct wlr_scene_tree *xwayland_surface_tree(compositor *server, struct wlr_scene_tree *parent,
                                             struct wlr_surface *surface)
{
    xwayland_shell *shell = server->xwayland;
    struct wl_client *client = wl_resource_get_client(surface->resource);
    if (shell != NULL && client == xwayland_shell_client(shell)) {
        return scaled_surfaces_add(shell->scaled, parent, surface);
    }
    return wlr_scene_subsurface_tree_create(parent, surface);
}

double xwayland_client_scale(const compositor *server, const struct wl_client *client)
{
    const xwayland_shell *shell = server->xwayland;
    if (shell == NULL || client == NULL || client != xwayland_shell_client(shell)) {
        return 1.0;
    }
    return shell->scale;
}

double xwayland_surface_scale(const compositor *server, const struct wlr_surface *surface)
{
    if (surface == NULL) {
        return 1.0;
    }
    return xwayland_client_scale(server, wl_resource_get_client(surface->resource));
}

void xwayland_node_local(struct wlr_scene_node *node, double lx, double ly, double *sx,
                         double *sy)
{
    int node_x = 0;
    int node_y = 0;
    wlr_scene_node_coords(node, &node_x, &node_y);
    *sx = lx - node_x;
    *sy = ly - node_y;
    if (node->type == WLR_SCENE_NODE_BUFFER) {
        scaled_surfaces_to_local(wlr_scene_buffer_from_node(node), sx, sy);
    }
}

void compositor_x11_settings_changed(compositor *c)
{
    if (c->xwayland != NULL) {
        xwayland_xsettings_reload(c->xwayland->xsettings);
    }
}

static bool create_parts(xwayland_shell *shell)
{
    shell->ewmh = xwayland_ewmh_create(shell->server, &shell->link);
    shell->xsettings = xwayland_xsettings_create(shell->server, &shell->link);
    shell->bus = xwayland_bus_create(&shell->link);
    shell->grabs = keyboard_grabs_create(shell->server->display, shell);
    shell->scaled = scaled_surfaces_create((scaled_surface_sizer){surface_size, shell});
    shell->startup =
        xwayland_startup_create(shell->server->loop, XWAYLAND_STARTUP_DIR, STARTUP_HOLD_MS);
    return shell->ewmh != NULL && shell->xsettings != NULL && shell->bus != NULL &&
           shell->grabs != NULL &&
           shell->scaled != NULL && shell->startup != NULL && shell->restart.timer != NULL;
}

static wm_size surface_size(void *data, struct wlr_surface *surface, wm_size buffer)
{
    const xwayland_shell *shell = data;
    double scale = xwayland_shell_scale(shell);
    struct wlr_xwayland_surface *xsurface = wlr_xwayland_surface_try_from_wlr_surface(surface);
    if (xsurface == NULL || (xsurface->data != NULL && xwayland_view_framed(xsurface->data))) {
        return x11_scale_size_from_x(scale, buffer);
    }
    wm_rect placed = {xsurface->x, xsurface->y, buffer.width, buffer.height};
    return x11_scale_placed_size_from_x(scale, placed);
}

#if HAVE_WLR_XWAYLAND_HOLD
static void hold_clients(xwayland_shell *shell)
{
    shell->holds_clients = wlr_xwayland_hold_clients(shell->wlr);
    if (shell->holds_clients) {
        listener_connect(&shell->server_ready, &shell->wlr->server->events.ready,
                         handle_server_ready);
    }
}

static void handle_server_ready(struct wl_listener *listener, void *data)
{
    (void) data;
    xwayland_shell *shell = wl_container_of(listener, shell, server_ready);
    const char *init_display = wlr_xwayland_server_get_init_display_name(shell->wlr->server);
    if (init_display == NULL) {
        release_clients(shell);
        return;
    }
    if (!x11_access_allow_root_on(init_display)) {
        wlr_log(WLR_ERROR, "cannot let root X11 applications in");
    }
    xwayland_startup_run(shell->startup, init_display, release_clients, shell);
}

static void release_clients(void *data)
{
    xwayland_shell *shell = data;
    wlr_xwayland_release_clients(shell->wlr);
}
#else
static void hold_clients(xwayland_shell *shell)
{
    shell->holds_clients = false;
}
#endif

static void handle_ready(struct wl_listener *listener, void *data)
{
    (void) data;
    xwayland_shell *shell = wl_container_of(listener, shell, ready);
    if (!shell->holds_clients) {
        x11_access_allow_root(wlr_xwayland_get_xwm_connection(shell->wlr));
        xwayland_startup_run(shell->startup, shell->display_name, NULL, NULL);
    }
    wlr_xwayland_set_seat(shell->wlr, seat_wlr(shell->server->seat));
    set_default_cursor(shell);
    x11_link_attach(&shell->link, shell->wlr);
    xwayland_ewmh_link_ready(shell->ewmh);
    xwayland_xsettings_link_ready(shell->xsettings);
    xwayland_bus_link_ready(shell->bus);
}

void xwayland_shell_note_startup_id(xwayland_shell *shell, pid_t pid, const char *id)
{
    if (pid <= 0 || id == NULL) {
        return;
    }
    startup_id_entry *entry = &shell->startup_ids[shell->next_startup_id];
    shell->next_startup_id = (shell->next_startup_id + 1) % STARTUP_IDS_MAX;
    entry->pid = pid;
    snprintf(entry->id, sizeof(entry->id), "%s", id);
}

const char *xwayland_shell_take_startup_id(xwayland_shell *shell, pid_t pid)
{
    for (size_t i = 0; pid > 0 && i < STARTUP_IDS_MAX; i++) {
        if (shell->startup_ids[i].pid == pid) {
            shell->startup_ids[i].pid = 0;
            return shell->startup_ids[i].id;
        }
    }
    return NULL;
}

static void handle_startup_done(struct wl_listener *listener, void *data)
{
    xwayland_shell *shell = wl_container_of(listener, shell, startup_done);
    const struct wlr_xwayland_remove_startup_info_event *event = data;
    char id[WM_LAUNCH_ID_MAX];
    size_t length = strlen(event->id);
    bool quoted = length >= 2 && event->id[0] == '"' && event->id[length - 1] == '"';
    snprintf(id, sizeof(id), "%.*s", (int) (quoted ? length - 2 : length),
             event->id + (quoted ? 1 : 0));
    wm_launch_finished(shell->server->desktop, id);
}

static void handle_new_surface(struct wl_listener *listener, void *data)
{
    xwayland_shell *shell = wl_container_of(listener, shell, new_surface);
    if (xwayland_view_create(shell->server, data, &shell->views) == NULL) {
        wlr_log(WLR_ERROR, "cannot track a new X11 window");
    }
}

static bool handle_x11_event(struct wlr_xwayland *wlr, xcb_generic_event_t *event)
{
    xwayland_shell *shell = wlr->data;
    return xwayland_messages_handle(shell, event);
}

static void set_default_cursor(xwayland_shell *shell)
{
    xcursor_cache *xcursors = seat_xcursors(shell->server->seat);
    struct wlr_xcursor *xcursor =
        xcursors != NULL ? xcursor_cache_get(xcursors, "default", 1.0f) : NULL;
    if (xcursor == NULL || xcursor->image_count == 0) {
        return;
    }
    struct wlr_xcursor_image *image = xcursor->images[0];
    pixel_rows rows = {image->buffer, (int) image->width, (int) image->height,
                       (int) image->width * BYTES_PER_PIXEL};
    cairo_surface_t *pixels = cairo_buffer_copy_pixels(&rows);
    struct wlr_buffer *buffer = pixels != NULL ? cairo_buffer_create(pixels) : NULL;
    if (buffer != NULL) {
        wlr_xwayland_set_cursor(shell->wlr, buffer, (int32_t) image->hotspot_x,
                                (int32_t) image->hotspot_y);
        wlr_buffer_drop(buffer);
    }
    if (pixels != NULL) {
        cairo_surface_destroy(pixels);
    }
}
