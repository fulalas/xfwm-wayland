#include "window_geometry.h"

#include <stdlib.h>
#include <wlr/types/wlr_foreign_toplevel_management_v1.h>
#include <wlr/util/log.h>

#include "util/clock.h"
#include "util/resource.h"
#include "xfwm-window-geometry-v1-protocol.h"

enum {
    MANAGER_VERSION = 2,
    THROTTLE_MS = CLOCK_MS_PER_SECOND / 30,
};

struct window_geometries {
    struct wl_global *global;
    struct wl_event_source *timer;
    bool armed;
};

typedef struct geometry_handle {
    struct wl_resource *resource;
    wm_rect sent_frame;
    uint32_t sent_place;
    struct wl_list link;
} geometry_handle;

static void bind_manager(struct wl_client *client, void *data, uint32_t version, uint32_t id);
static void handle_get_geometry(struct wl_client *client, struct wl_resource *manager, uint32_t id,
                                struct wl_resource *wlr_resource);
static void handle_resource_destroy(struct wl_resource *resource);
static void detach_handle(geometry_handle *handle);
static int handle_timer(void *data);
static bool send_moved(toplevel_entry *entry);
static void send_process(geometry_handle *handle, const view *v);
static void send_frame(geometry_handle *handle, const wm_rect *frame);
static void send_place(geometry_handle *handle, const view *v);

static const struct xfwm_window_geometry_manager_v1_interface manager_impl = {
    .destroy = resource_handle_destroy,
    .get_window_geometry = handle_get_geometry,
};

static const struct xfwm_window_geometry_v1_interface handle_impl = {
    .destroy = resource_handle_destroy,
};

window_geometries *window_geometries_create(compositor *server, foreign_toplevels *toplevels)
{
    window_geometries *g = calloc(1, sizeof(*g));
    if (g == NULL) {
        return NULL;
    }
    g->timer = wl_event_loop_add_timer(server->loop, handle_timer, toplevels);
    g->global = wl_global_create(server->display, &xfwm_window_geometry_manager_v1_interface,
                                 MANAGER_VERSION, NULL, bind_manager);
    if (g->timer == NULL || g->global == NULL) {
        wlr_log(WLR_ERROR, "cannot create the window geometry global");
        window_geometries_destroy(g);
        return NULL;
    }
    return g;
}

void window_geometries_destroy(window_geometries *g)
{
    if (g->global != NULL) {
        wl_global_destroy(g->global);
    }
    if (g->timer != NULL) {
        wl_event_source_remove(g->timer);
    }
    free(g);
}

void window_geometries_publish(toplevel_entry *entry)
{
    if (wl_list_empty(&entry->geometry_handles)) {
        return;
    }
    geometry_handle *handle;
    wl_list_for_each(handle, &entry->geometry_handles, link) {
        send_place(handle, entry->view);
    }
    window_geometries *g = entry->owner->geometry;
    if (g->armed || !send_moved(entry)) {
        return;
    }
    g->armed = true;
    wl_event_source_timer_update(g->timer, THROTTLE_MS);
}

void window_geometries_detach(toplevel_entry *entry)
{
    geometry_handle *handle;
    geometry_handle *tmp;
    wl_list_for_each_safe(handle, tmp, &entry->geometry_handles, link) {
        detach_handle(handle);
    }
}

static void bind_manager(struct wl_client *client, void *data, uint32_t version, uint32_t id)
{
    (void) data;
    resource_bind(client, &xfwm_window_geometry_manager_v1_interface, version, id, &manager_impl,
                  NULL, NULL);
}

static void handle_get_geometry(struct wl_client *client, struct wl_resource *manager, uint32_t id,
                                struct wl_resource *wlr_resource)
{
    geometry_handle *handle = calloc(1, sizeof(*handle));
    if (handle == NULL) {
        wl_client_post_no_memory(client);
        return;
    }
    wl_list_init(&handle->link);
    handle->resource = resource_bind(client, &xfwm_window_geometry_v1_interface,
                                     wl_resource_get_version(manager), id, &handle_impl, handle,
                                     handle_resource_destroy);
    if (handle->resource == NULL) {
        free(handle);
        return;
    }
    struct wlr_foreign_toplevel_handle_v1 *wlr = wl_resource_get_user_data(wlr_resource);
    toplevel_entry *entry = wlr != NULL ? wlr->data : NULL;
    if (entry == NULL) {
        return;
    }
    handle->sent_place = UINT32_MAX;
    wl_list_insert(entry->geometry_handles.prev, &handle->link);
    send_process(handle, entry->view);
    send_frame(handle, &view_state(entry->view)->frame);
    send_place(handle, entry->view);
}

static void handle_resource_destroy(struct wl_resource *resource)
{
    geometry_handle *handle = wl_resource_get_user_data(resource);
    detach_handle(handle);
    free(handle);
}

static void detach_handle(geometry_handle *handle)
{
    wl_list_remove(&handle->link);
    wl_list_init(&handle->link);
}

static int handle_timer(void *data)
{
    foreign_toplevels *toplevels = data;
    window_geometries *g = toplevels->geometry;
    bool sent = false;
    toplevel_entry *entry;
    wl_list_for_each(entry, &toplevels->entries, link) {
        sent = send_moved(entry) || sent;
    }
    g->armed = sent;
    if (sent) {
        wl_event_source_timer_update(g->timer, THROTTLE_MS);
    }
    return 0;
}

static bool send_moved(toplevel_entry *entry)
{
    const wm_rect *frame = &view_state(entry->view)->frame;
    bool sent = false;
    geometry_handle *handle;
    wl_list_for_each(handle, &entry->geometry_handles, link) {
        if (!wm_rect_equals(&handle->sent_frame, frame)) {
            send_frame(handle, frame);
            sent = true;
        }
    }
    return sent;
}

static void send_process(geometry_handle *handle, const view *v)
{
    pid_t pid = view_pid(v);
    int version = wl_resource_get_version(handle->resource);
    if (pid > 0 && version >= XFWM_WINDOW_GEOMETRY_V1_PROCESS_SINCE_VERSION) {
        xfwm_window_geometry_v1_send_process(handle->resource, (uint32_t) pid);
    }
}

static void send_frame(geometry_handle *handle, const wm_rect *frame)
{
    xfwm_window_geometry_v1_send_geometry(handle->resource, frame->x, frame->y,
                                          (uint32_t) (frame->width > 0 ? frame->width : 0),
                                          (uint32_t) (frame->height > 0 ? frame->height : 0));
    handle->sent_frame = *frame;
}

static void send_place(geometry_handle *handle, const view *v)
{
    uint32_t place = view_stack_place(v);
    if (place == handle->sent_place) {
        return;
    }
    xfwm_window_geometry_v1_send_stacking(handle->resource, place);
    handle->sent_place = place;
}
