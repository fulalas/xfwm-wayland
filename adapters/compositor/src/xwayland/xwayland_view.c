#include <math.h>
#include <stdlib.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/util/log.h>
#include <wlr/xwayland/xwayland.h>

#include "input/seat.h"
#include "util/listener.h"
#include "output/output.h"
#include "x11_scale.h"
#include "xwayland_shell_private.h"
#include "xwayland_view_private.h"

static void handle_destroy(struct wl_listener *listener, void *data);
static void handle_associate(struct wl_listener *listener, void *data);
static void handle_dissociate(struct wl_listener *listener, void *data);
static void handle_override_redirect(struct wl_listener *listener, void *data);
static void handle_map(struct wl_listener *listener, void *data);
static void handle_unmap(struct wl_listener *listener, void *data);
static void handle_commit(struct wl_listener *listener, void *data);
static void handle_icon_changed(void *self);
static void detach_surface(xwayland_view *view);
static void map_any(xwayland_view *view);
static void map_managed(xwayland_view *view);
static void adopt_children(const xwayland_view *view);
static void refresh_children(const xwayland_view *view);
static void schedule_children_refresh(xwayland_view *view);
static void handle_children_refresh(void *data);
static bool unmap_any(xwayland_view *view);
static wm_size drawn_size(const xwayland_view *view);
static struct wlr_surface *impl_surface(void *self);
static void impl_configure(void *self, const wm_rect *client);
static void impl_close(void *self);
static pid_t impl_pid(void *self);
static const char *impl_instance(void *self);
static void impl_focus(void *self);
static void impl_unfocus(void *self);
static icon_slot *impl_icon(void *self);

static const view_impl xwayland_view_impl = {
    .surface = impl_surface,
    .configure = impl_configure,
    .close = impl_close,
    .pid = impl_pid,
    .instance = impl_instance,
    .send_states = xwayland_view_send_states,
    .focus = impl_focus,
    .unfocus = impl_unfocus,
    .icon = impl_icon,
};

xwayland_view *xwayland_view_create(compositor *server, struct wlr_xwayland_surface *xsurface,
                                    struct wl_list *views)
{
    xwayland_view *xv = calloc(1, sizeof(*xv));
    if (xv == NULL) {
        return NULL;
    }
    xv->server = server;
    xv->xsurface = xsurface;
    xv->motif_capabilities = WM_CAP_ALL;
    xv->icon = icon_slot_create(server, &(icon_listener){xv, handle_icon_changed});
    if (xv->icon == NULL) {
        free(xv);
        return NULL;
    }
    xsurface->data = xv;
    wl_list_init(&xv->map.link);
    wl_list_init(&xv->unmap.link);
    wl_list_init(&xv->commit.link);
    listener_connect(&xv->destroy, &xsurface->events.destroy, handle_destroy);
    listener_connect(&xv->associate, &xsurface->events.associate, handle_associate);
    listener_connect(&xv->dissociate, &xsurface->events.dissociate, handle_dissociate);
    listener_connect(&xv->override_redirect, &xsurface->events.set_override_redirect,
                     handle_override_redirect);
    xwayland_requests_connect(xv);
    xwayland_properties_connect(xv);
    wl_list_insert(views, &xv->link);
    return xv;
}

void xwayland_views_rescale(struct wl_list *views)
{
    xwayland_view *xv;
    wl_list_for_each(xv, views, link) {
        if (xv->unmanaged != NULL) {
            unmanaged_move(xv->unmanaged);
        }
        wm_window *window = xwayland_view_window(xv);
        if (window != NULL && !wm_rect_is_empty(&xv->emulated_x)) {
            xwayland_view_apply_fullscreen_area(xv);
        }
        if (window != NULL) {
            wm_rect client = wm_window_current_view(window).client;
            impl_configure(xv, &client);
        }
    }
}

wm_rect xwayland_views_apply_struts(const struct wl_list *views, const strut_context *context,
                                    wm_rect usable)
{
    xwayland_view *xv;
    wl_list_for_each(xv, views, link) {
        strut s = xwayland_view_strut(xv);
        usable = usable_area_apply_strut(usable, context, &s);
    }
    return usable;
}

bool xwayland_view_framed(const xwayland_view *xv)
{
    wm_window *window = xwayland_view_window(xv);
    return window != NULL && wm_window_current_view(window).decor != NULL;
}

wm_window *xwayland_view_window(const xwayland_view *xv)
{
    return xv->view != NULL ? view_window(xv->view) : NULL;
}

double xwayland_view_scale(const xwayland_view *xv)
{
    return xwayland_shell_scale(xv->server->xwayland);
}

x11_window_target xwayland_view_x11_target(const xwayland_view *xv)
{
    return (x11_window_target){xwayland_shell_link(xv->server->xwayland),
                               xv->xsurface->window_id, xwayland_view_scale(xv)};
}

static wm_size drawn_size(const xwayland_view *xv)
{
    const struct wlr_surface_state *current = &xv->xsurface->surface->current;
    if (!current->viewport.has_dst) {
        return (wm_size){current->width, current->height};
    }
    if (current->viewport.has_src) {
        return (wm_size){(int) lround(current->viewport.src.width),
                         (int) lround(current->viewport.src.height)};
    }
    return (wm_size){current->buffer_width, current->buffer_height};
}

void xwayland_view_settle_if_current(xwayland_view *xv)
{
    wm_size server_size = {xv->xsurface->width, xv->xsurface->height};
    if (wm_size_equals(drawn_size(xv), server_size)) {
        view_configure_settled(xv->view);
    }
}

static void handle_destroy(struct wl_listener *listener, void *data)
{
    (void) data;
    xwayland_view *xv = wl_container_of(listener, xv, destroy);
    unmap_any(xv);
    seat_window_destroyed(xv->server->seat, xv);
    detach_surface(xv);
    xwayland_requests_disconnect(xv);
    xwayland_properties_disconnect(xv);
    listener_disconnect(&xv->destroy);
    listener_disconnect(&xv->associate);
    listener_disconnect(&xv->dissociate);
    listener_disconnect(&xv->override_redirect);
    if (xv->children_refresh != NULL) {
        wl_event_source_remove(xv->children_refresh);
    }
    wl_list_remove(&xv->link);
    xv->xsurface->data = NULL;
    icon_slot_destroy(xv->icon);
    free(xv);
}

static void handle_associate(struct wl_listener *listener, void *data)
{
    (void) data;
    xwayland_view *xv = wl_container_of(listener, xv, associate);
    struct wlr_surface *surface = xv->xsurface->surface;
    listener_connect(&xv->map, &surface->events.map, handle_map);
    listener_connect(&xv->unmap, &surface->events.unmap, handle_unmap);
    listener_connect(&xv->commit, &surface->events.commit, handle_commit);
    refresh_children(xv);
}

static void handle_dissociate(struct wl_listener *listener, void *data)
{
    (void) data;
    xwayland_view *xv = wl_container_of(listener, xv, dissociate);
    unmap_any(xv);
    detach_surface(xv);
}

static void handle_override_redirect(struct wl_listener *listener, void *data)
{
    (void) data;
    xwayland_view *xv = wl_container_of(listener, xv, override_redirect);
    schedule_children_refresh(xv);
    struct wlr_surface *surface = xv->xsurface->surface;
    if (surface == NULL || !surface->mapped) {
        return;
    }
    unmap_any(xv);
    map_any(xv);
}

static void handle_map(struct wl_listener *listener, void *data)
{
    (void) data;
    xwayland_view *xv = wl_container_of(listener, xv, map);
    map_any(xv);
}

static void map_any(xwayland_view *xv)
{
    if (xv->xsurface->override_redirect) {
        xv->unmanaged = unmanaged_create(xv->server, xv->xsurface);
        return;
    }
    map_managed(xv);
}

static void handle_unmap(struct wl_listener *listener, void *data)
{
    (void) data;
    xwayland_view *xv = wl_container_of(listener, xv, unmap);
    if (unmap_any(xv)) {
        x11_window_target target = xwayland_view_x11_target(xv);
        x11_window_props_withdraw(&xv->published, &target);
    }
}

static void handle_commit(struct wl_listener *listener, void *data)
{
    (void) data;
    xwayland_view *xv = wl_container_of(listener, xv, commit);
    if (xv->unmanaged != NULL) {
        unmanaged_committed(xv->unmanaged);
    }
    if (xv->view != NULL) {
        view_committed(xv->view,
                       x11_scale_size_from_x(xwayland_view_scale(xv), drawn_size(xv)));
        xwayland_view_settle_if_current(xv);
    }
}

static void handle_icon_changed(void *self)
{
    xwayland_view *xv = self;
    view_icon_changed(xv->view);
}

static void detach_surface(xwayland_view *xv)
{
    listener_disconnect(&xv->map);
    listener_disconnect(&xv->unmap);
    listener_disconnect(&xv->commit);
}

static void map_managed(xwayland_view *xv)
{
    struct wlr_xwayland_surface *xs = xv->xsurface;
    xv->known_x = (wm_rect){xs->x, xs->y, xs->width, xs->height};
    xv->view = view_create(xv->server, &xwayland_view_impl, xv);
    if (xv->view == NULL) {
        wlr_log(WLR_ERROR, "cannot create a view for X11 window %s", xs->class);
        return;
    }
    xv->surface_tree = xwayland_surface_tree(xv->server, view_content_tree(xv->view), xs->surface);
    xwayland_view_read_properties(xv);
    wm_window_desc desc = xwayland_view_describe(xv);
    xv->skip_taskbar_sent = (desc.states & WM_STATE_SKIP_TASKBAR) != 0;
    char *remote_title = xwayland_view_remote_title(xv);
    if (remote_title != NULL) {
        desc.title = remote_title;
    }
    view_map(xv->view, &desc);
    free(remote_title);
    adopt_children(xv);
    refresh_children(xv);
    xwayland_view_fetch_icon(xv);
    if (!wm_rect_is_empty(&xv->emulated_x)) {
        xwayland_view_apply_fullscreen_area(xv);
    }
    if (xwayland_view_has_strut(xv)) {
        outputs_schedule_arrange(xv->server->outputs);
    }
}

static void adopt_children(const xwayland_view *xv)
{
    struct wlr_xwayland_surface *child;
    wl_list_for_each(child, &xv->xsurface->children, parent_link) {
        xwayland_view *child_view = child->data;
        wm_window *window = child_view != NULL ? xwayland_view_window(child_view) : NULL;
        if (window != NULL) {
            wm_window *parent = xwayland_view_parent_window(child_view);
            wm_window_set_parent(xv->server->desktop, window, parent);
        }
    }
}

static void schedule_children_refresh(xwayland_view *xv)
{
    if (xv->children_refresh == NULL && !wl_list_empty(&xv->xsurface->children)) {
        xv->children_refresh =
            wl_event_loop_add_idle(xv->server->loop, handle_children_refresh, xv);
    }
}

static void handle_children_refresh(void *data)
{
    xwayland_view *xv = data;
    xv->children_refresh = NULL;
    refresh_children(xv);
}

static void refresh_children(const xwayland_view *xv)
{
    struct wlr_xwayland_surface *child;
    wl_list_for_each(child, &xv->xsurface->children, parent_link) {
        if (child->data != NULL) {
            xwayland_view_refresh_skip_taskbar(child->data);
        }
    }
}

static bool unmap_any(xwayland_view *xv)
{
    schedule_children_refresh(xv);
    if (xv->unmanaged != NULL) {
        unmanaged_destroy(xv->unmanaged);
        xv->unmanaged = NULL;
    }
    if (xv->view == NULL) {
        return false;
    }
    view *v = xv->view;
    xv->view = NULL;
    xv->surface_tree = NULL;
    view_destroy(v);
    if (xwayland_view_has_strut(xv)) {
        outputs_schedule_arrange(xv->server->outputs);
    }
    return true;
}

static struct wlr_surface *impl_surface(void *self)
{
    xwayland_view *xv = self;
    return xv->xsurface->surface;
}

static void impl_configure(void *self, const wm_rect *client)
{
    xwayland_view *xv = self;
    double scale = xwayland_view_scale(xv);
    wm_rect emulated = x11_scale_rect_from_x(scale, xv->emulated_x);
    bool at_mode = !wm_rect_is_empty(&xv->emulated_x) && wm_rect_equals(&emulated, client);
    wm_rect x = x11_scale_rect_to_x_near(scale, *client, at_mode ? xv->emulated_x : xv->known_x);
    wlr_xwayland_surface_configure(xv->xsurface, (int16_t) x.x, (int16_t) x.y, (uint16_t) x.width,
                                   (uint16_t) x.height);
    xv->known_x = x;
    scaled_surfaces_refit(xv->surface_tree);
}

static void impl_close(void *self)
{
    xwayland_view *xv = self;
    wlr_xwayland_surface_close(xv->xsurface);
    wlr_xwayland_surface_ping(xv->xsurface);
}

static pid_t impl_pid(void *self)
{
    xwayland_view *xv = self;
    return xv->xsurface->pid;
}

static const char *impl_instance(void *self)
{
    xwayland_view *xv = self;
    return xv->xsurface->instance;
}

static void impl_focus(void *self)
{
    xwayland_view *xv = self;
    if (wlr_xwayland_surface_icccm_input_model(xv->xsurface) == WLR_ICCCM_INPUT_MODEL_GLOBAL) {
        wlr_xwayland_surface_offer_focus(xv->xsurface);
        return;
    }
    wlr_xwayland_surface_activate(xv->xsurface, true);
}

static void impl_unfocus(void *self)
{
    xwayland_view *xv = self;
    wlr_xwayland_surface_activate(xv->xsurface, false);
}

static icon_slot *impl_icon(void *self)
{
    xwayland_view *xv = self;
    return xv->icon;
}
