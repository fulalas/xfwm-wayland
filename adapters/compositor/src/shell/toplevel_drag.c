#include "toplevel_drag.h"

#include <math.h>
#include <stdlib.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_xdg_shell.h>

#include "input/seat.h"
#include "util/listener.h"
#include "util/resource.h"
#include "xdg-toplevel-drag-v1-protocol.h"
#include "xdg_view_private.h"

enum {
    TOPLEVEL_DRAG_VERSION = 1,
};

struct toplevel_drags {
    compositor *server;
    struct wl_global *global;
    struct wl_list drags;
    double x;
    double y;
};

typedef struct toplevel_drag {
    toplevel_drags *drags;
    struct wl_resource *resource;
    struct wlr_data_source *source;
    struct wlr_xdg_toplevel *toplevel;
    wm_point offset;
    struct wl_list link;
    struct wl_listener source_destroy;
    struct wl_listener map;
    struct wl_listener unmap;
    struct wl_listener toplevel_destroy;
} toplevel_drag;

static void bind_manager(struct wl_client *client, void *data, uint32_t version, uint32_t id);
static void get_drag(struct wl_client *client, struct wl_resource *manager, uint32_t id,
                     struct wl_resource *source);
static void destroy_drag(struct wl_client *client, struct wl_resource *resource);
static void attach(struct wl_client *client, struct wl_resource *resource,
                   struct wl_resource *toplevel, int32_t x, int32_t y);
static void handle_resource_destroy(struct wl_resource *resource);
static void handle_source_destroy(struct wl_listener *listener, void *data);
static void handle_map(struct wl_listener *listener, void *data);
static void handle_unmap(struct wl_listener *listener, void *data);
static void handle_toplevel_destroy(struct wl_listener *listener, void *data);
static void free_drag(toplevel_drag *drag);
static void detach(toplevel_drag *drag);
static const struct wlr_data_source *dragged_source(const toplevel_drags *drags);
static bool source_taken(const toplevel_drags *drags, const struct wlr_data_source *source);
static toplevel_drag *active_drag(const toplevel_drags *drags);
static view *drag_view(const toplevel_drag *drag);
static void move_view(toplevel_drags *drags);

static const struct xdg_toplevel_drag_manager_v1_interface manager_impl = {
    .destroy = resource_handle_destroy,
    .get_xdg_toplevel_drag = get_drag,
};

static const struct xdg_toplevel_drag_v1_interface drag_impl = {
    .destroy = destroy_drag,
    .attach = attach,
};

toplevel_drags *toplevel_drags_create(compositor *server)
{
    toplevel_drags *drags = calloc(1, sizeof(*drags));
    if (drags == NULL) {
        return NULL;
    }
    drags->server = server;
    wl_list_init(&drags->drags);
    drags->global = wl_global_create(server->display, &xdg_toplevel_drag_manager_v1_interface,
                                     TOPLEVEL_DRAG_VERSION, drags, bind_manager);
    if (drags->global == NULL) {
        free(drags);
        return NULL;
    }
    return drags;
}

void toplevel_drags_destroy(toplevel_drags *drags)
{
    toplevel_drag *drag;
    toplevel_drag *next;
    wl_list_for_each_safe(drag, next, &drags->drags, link) {
        wl_resource_set_destructor(drag->resource, NULL);
        wl_resource_set_user_data(drag->resource, NULL);
        free_drag(drag);
    }
    wl_global_destroy(drags->global);
    free(drags);
}

void toplevel_drags_moved(toplevel_drags *drags, double x, double y)
{
    drags->x = x;
    drags->y = y;
    move_view(drags);
}

struct wlr_scene_node *toplevel_drags_node(const toplevel_drags *drags)
{
    view *v = drag_view(active_drag(drags));
    return v != NULL ? &view_tree(v)->node : NULL;
}

static void bind_manager(struct wl_client *client, void *data, uint32_t version, uint32_t id)
{
    resource_bind(client, &xdg_toplevel_drag_manager_v1_interface, version, id, &manager_impl,
                  data, NULL);
}

static void get_drag(struct wl_client *client, struct wl_resource *manager, uint32_t id,
                     struct wl_resource *source)
{
    toplevel_drags *drags = wl_resource_get_user_data(manager);
    struct wlr_data_source *wlr_source = wl_resource_get_user_data(source);
    if (source_taken(drags, wlr_source)) {
        wl_resource_post_error(manager, XDG_TOPLEVEL_DRAG_MANAGER_V1_ERROR_INVALID_SOURCE,
                               "the data source already has a toplevel drag");
        return;
    }
    toplevel_drag *drag = calloc(1, sizeof(*drag));
    if (drag == NULL) {
        wl_client_post_no_memory(client);
        return;
    }
    drag->resource = resource_bind(client, &xdg_toplevel_drag_v1_interface,
                                   wl_resource_get_version(manager), id, &drag_impl, drag,
                                   handle_resource_destroy);
    if (drag->resource == NULL) {
        free(drag);
        return;
    }
    drag->drags = drags;
    drag->source = wlr_source;
    wl_list_insert(&drags->drags, &drag->link);
    if (drag->source != NULL) {
        listener_connect(&drag->source_destroy, &drag->source->events.destroy,
                         handle_source_destroy);
    }
}

static void attach(struct wl_client *client, struct wl_resource *resource,
                   struct wl_resource *toplevel, int32_t x, int32_t y)
{
    (void) client;
    toplevel_drag *drag = wl_resource_get_user_data(resource);
    if (drag == NULL) {
        return;
    }
    if (drag->toplevel != NULL) {
        wl_resource_post_error(resource, XDG_TOPLEVEL_DRAG_V1_ERROR_TOPLEVEL_ATTACHED,
                               "a toplevel is already attached");
        return;
    }
    drag->toplevel = wlr_xdg_toplevel_from_resource(toplevel);
    if (drag->toplevel == NULL) {
        return;
    }
    drag->offset = (wm_point){x, y};
    struct wlr_surface *surface = drag->toplevel->base->surface;
    listener_connect(&drag->map, &surface->events.map, handle_map);
    listener_connect(&drag->unmap, &surface->events.unmap, handle_unmap);
    listener_connect(&drag->toplevel_destroy, &drag->toplevel->events.destroy,
                     handle_toplevel_destroy);
    move_view(drag->drags);
}

static void destroy_drag(struct wl_client *client, struct wl_resource *resource)
{
    (void) client;
    const toplevel_drag *drag = wl_resource_get_user_data(resource);
    if (drag != NULL && drag->source != NULL && drag->source == dragged_source(drag->drags)) {
        wl_resource_post_error(resource, XDG_TOPLEVEL_DRAG_V1_ERROR_ONGOING_DRAG,
                               "the drag has not ended");
        return;
    }
    wl_resource_destroy(resource);
}

static void handle_resource_destroy(struct wl_resource *resource)
{
    free_drag(wl_resource_get_user_data(resource));
}

static void handle_source_destroy(struct wl_listener *listener, void *data)
{
    (void) data;
    toplevel_drag *drag = wl_container_of(listener, drag, source_destroy);
    listener_disconnect(&drag->source_destroy);
    drag->source = NULL;
}

static void handle_map(struct wl_listener *listener, void *data)
{
    (void) data;
    toplevel_drag *drag = wl_container_of(listener, drag, map);
    move_view(drag->drags);
}

static void handle_unmap(struct wl_listener *listener, void *data)
{
    (void) data;
    toplevel_drag *drag = wl_container_of(listener, drag, unmap);
    detach(drag);
}

static void handle_toplevel_destroy(struct wl_listener *listener, void *data)
{
    (void) data;
    toplevel_drag *drag = wl_container_of(listener, drag, toplevel_destroy);
    detach(drag);
}

static void free_drag(toplevel_drag *drag)
{
    detach(drag);
    listener_disconnect(&drag->source_destroy);
    wl_list_remove(&drag->link);
    free(drag);
}

static void detach(toplevel_drag *drag)
{
    listener_disconnect(&drag->map);
    listener_disconnect(&drag->unmap);
    listener_disconnect(&drag->toplevel_destroy);
    drag->toplevel = NULL;
}

static const struct wlr_data_source *dragged_source(const toplevel_drags *drags)
{
    const struct wlr_drag *wlr_drag = seat_wlr(drags->server->seat)->drag;
    return wlr_drag != NULL ? wlr_drag->source : NULL;
}

static bool source_taken(const toplevel_drags *drags, const struct wlr_data_source *source)
{
    if (source == NULL) {
        return false;
    }
    const toplevel_drag *drag;
    wl_list_for_each(drag, &drags->drags, link) {
        if (drag->source == source) {
            return true;
        }
    }
    return false;
}

static toplevel_drag *active_drag(const toplevel_drags *drags)
{
    const struct wlr_data_source *source = dragged_source(drags);
    if (source == NULL) {
        return NULL;
    }
    toplevel_drag *drag;
    wl_list_for_each(drag, &drags->drags, link) {
        if (drag->source == source && drag->toplevel != NULL) {
            return drag;
        }
    }
    return NULL;
}

static view *drag_view(const toplevel_drag *drag)
{
    xdg_view *xv = drag != NULL ? xdg_view_from_toplevel(drag->toplevel) : NULL;
    return xv != NULL ? xv->view : NULL;
}

static void move_view(toplevel_drags *drags)
{
    toplevel_drag *drag = active_drag(drags);
    view *v = drag_view(drag);
    wm_window *window = v != NULL ? view_window(v) : NULL;
    if (window == NULL) {
        return;
    }
    wm_point pointer = {(int) floor(drags->x), (int) floor(drags->y)};
    wm_rect client = view_client_rect(v);
    if (client.x == pointer.x - drag->offset.x && client.y == pointer.y - drag->offset.y) {
        return;
    }
    wm_request_drag_move(drags->server->desktop, window, pointer, &drag->offset);
}
