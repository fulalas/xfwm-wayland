#include <string.h>
#include <xcb/xcb_icccm.h>
#include <wlr/xwayland/xwayland.h>

#include "toplevel/icon_convert.h"
#include "x11_pixmap_icon.h"
#include "x11_scale.h"
#include "xwayland.h"
#include "xwayland_shell_private.h"
#include "xwayland_view_private.h"

enum {
    ICON_WANTED_SIZE = 64,
};

typedef struct type_pair {
    x11_atom_id x11;
    wm_window_type wm;
} type_pair;

static const type_pair type_pairs[] = {
    {ATOM_NET_WM_WINDOW_TYPE_DESKTOP, WM_TYPE_DESKTOP},
    {ATOM_NET_WM_WINDOW_TYPE_DOCK, WM_TYPE_DOCK},
    {ATOM_NET_WM_WINDOW_TYPE_TOOLBAR, WM_TYPE_TOOLBAR},
    {ATOM_NET_WM_WINDOW_TYPE_MENU, WM_TYPE_MENU},
    {ATOM_NET_WM_WINDOW_TYPE_DROPDOWN_MENU, WM_TYPE_MENU},
    {ATOM_NET_WM_WINDOW_TYPE_POPUP_MENU, WM_TYPE_MENU},
    {ATOM_NET_WM_WINDOW_TYPE_COMBO, WM_TYPE_MENU},
    {ATOM_NET_WM_WINDOW_TYPE_UTILITY, WM_TYPE_UTILITY},
    {ATOM_NET_WM_WINDOW_TYPE_SPLASH, WM_TYPE_SPLASH},
    {ATOM_NET_WM_WINDOW_TYPE_DIALOG, WM_TYPE_DIALOG},
    {ATOM_NET_WM_WINDOW_TYPE_NOTIFICATION, WM_TYPE_NOTIFICATION},
    {ATOM_NET_WM_WINDOW_TYPE_NORMAL, WM_TYPE_NORMAL},
};

static wm_size_hints size_limits(const xcb_size_hints_t *size_hints);
static wm_size_hints size_steps_and_ratios(wm_size_hints hints, const xcb_size_hints_t *size_hints);
static uint32_t current_states(const xwayland_view *xv);
static const char *startup_id_of(const xwayland_view *xv);
static cairo_surface_t *old_style_icon(const xwayland_view *xv);
static wm_window *group_window(const xwayland_view *xv);
static bool window_group_of(const struct wlr_xwayland_surface *xs, xcb_window_t *group);
static bool surface_is_urgent(const struct wlr_xwayland_surface *xsurface);
static bool has_position(const struct wlr_xwayland_surface *xsurface);
static strut_range strut_side(uint32_t size, uint32_t start, uint32_t end);
static void set_maximized(struct wlr_xwayland_surface *xsurface, bool horizontally,
                          bool vertically);
static void set_layer_states(struct wlr_xwayland_surface *xsurface, const wm_window_view *state);

wm_window_desc xwayland_view_describe(const xwayland_view *xv)
{
    const struct wlr_xwayland_surface *xs = xv->xsurface;
    bool positioned = has_position(xs);
    wm_rect geometry = xwayland_shell_logical_rect(xv->server->xwayland, xs);
    wm_point position = {geometry.x, geometry.y};
    wm_point offset = {0, 0};
    if (positioned) {
        wm_point requested = xwayland_view_requested_position(xv);
        offset = xwayland_view_gravity_offset(xv);
        position = (wm_point){requested.x + offset.x, requested.y + offset.y};
    }
    return (wm_window_desc){
        .type = xwayland_view_type(xv),
        .capabilities = xwayland_view_capabilities(xv),
        .states = current_states(xv),
        .geometry = {position.x, position.y, geometry.width, geometry.height},
        .has_position = positioned,
        .gravity_offset = offset,
        .size_hints = xwayland_view_size_hints(xv),
        .parent = xwayland_view_parent_window(xv),
        .title = xs->title,
        .app_id = xs->class,
        .opacity = xs->opacity,
        .activation_allowed = true,
        .launch_id = startup_id_of(xv),
        .has_user_time = xv->has_user_time,
        .user_time = xv->user_time,
        .opacity_locked = xv->opacity_locked,
    };
}

uint32_t xwayland_view_capabilities(const xwayland_view *xv)
{
    return xv->motif_capabilities;
}

wm_window_type xwayland_view_type(const xwayland_view *xv)
{
    const x11_link *link = xwayland_shell_link(xv->server->xwayland);
    const struct wlr_xwayland_surface *xs = xv->xsurface;
    for (size_t i = 0; i < xs->window_type_len; i++) {
        for (size_t j = 0; j < sizeof(type_pairs) / sizeof(type_pairs[0]); j++) {
            if (xs->window_type[i] == x11_link_atom(link, type_pairs[j].x11)) {
                return type_pairs[j].wm;
            }
        }
    }
    return WM_TYPE_UNSPECIFIED;
}

wm_size_hints xwayland_view_size_hints(const xwayland_view *xv)
{
    const xcb_size_hints_t *size_hints = xv->xsurface->size_hints;
    if (size_hints == NULL) {
        return (wm_size_hints){0};
    }
    wm_size_hints hints = size_steps_and_ratios(size_limits(size_hints), size_hints);
    double scale = xwayland_view_scale(xv);
    hints.min = x11_scale_size_from_x_up(scale, hints.min);
    hints.max = x11_scale_size_from_x_down(scale, hints.max);
    hints.base = x11_scale_size_from_x(scale, hints.base);
    hints.step = x11_scale_size_from_x(scale, hints.step);
    return hints;
}

static wm_size_hints size_limits(const xcb_size_hints_t *size_hints)
{
    wm_size_hints hints = {0};
    uint32_t flags = size_hints->flags;
    if ((flags & XCB_ICCCM_SIZE_HINT_BASE_SIZE) != 0) {
        hints.base = (wm_size){size_hints->base_width, size_hints->base_height};
        hints.min = hints.base;
    }
    if ((flags & XCB_ICCCM_SIZE_HINT_P_MIN_SIZE) != 0) {
        hints.min = (wm_size){size_hints->min_width, size_hints->min_height};
        if ((flags & XCB_ICCCM_SIZE_HINT_BASE_SIZE) == 0) {
            hints.base = hints.min;
        }
    }
    if ((flags & XCB_ICCCM_SIZE_HINT_P_MAX_SIZE) != 0) {
        hints.max = (wm_size){size_hints->max_width, size_hints->max_height};
    }
    return hints;
}

static wm_size_hints size_steps_and_ratios(wm_size_hints hints, const xcb_size_hints_t *size_hints)
{
    uint32_t flags = size_hints->flags;
    if ((flags & XCB_ICCCM_SIZE_HINT_P_RESIZE_INC) != 0) {
        hints.step = (wm_size){size_hints->width_inc, size_hints->height_inc};
    }
    if ((flags & XCB_ICCCM_SIZE_HINT_P_ASPECT) != 0) {
        hints.min_aspect = (wm_size){wm_max(size_hints->min_aspect_num, 1),
                                     wm_max(size_hints->min_aspect_den, 1)};
        hints.max_aspect = (wm_size){wm_max(size_hints->max_aspect_num, 1),
                                     wm_max(size_hints->max_aspect_den, 1)};
    }
    return hints;
}

static const char *startup_id_of(const xwayland_view *xv)
{
    const struct wlr_xwayland_surface *xs = xv->xsurface;
    if (xs->startup_id != NULL) {
        return xs->startup_id;
    }
    return xwayland_shell_take_startup_id(xv->server->xwayland, xs->pid);
}

wm_window *xwayland_view_parent_window(const xwayland_view *xv)
{
    struct wlr_xwayland_surface *parent = xv->xsurface->parent;
    if (parent == NULL) {
        return xv->transient_for_group ? group_window(xv) : NULL;
    }
    return parent->data != NULL ? xwayland_view_window(parent->data) : NULL;
}

static wm_window *group_window(const xwayland_view *xv)
{
    xcb_window_t group = 0;
    if (!window_group_of(xv->xsurface, &group)) {
        return NULL;
    }
    wm_window *found = NULL;
    const xwayland_view *other;
    wl_list_for_each(other, &xv->server->xwayland->views, link) {
        const struct wlr_xwayland_surface *xs = other->xsurface;
        wm_window *window = other != xv ? xwayland_view_window(other) : NULL;
        if (window == NULL || xs->parent != NULL) {
            continue;
        }
        if (xs->window_id == group) {
            return window;
        }
        xcb_window_t other_group = 0;
        if (found == NULL && window_group_of(xs, &other_group) && other_group == group) {
            found = window;
        }
    }
    return found;
}

static bool window_group_of(const struct wlr_xwayland_surface *xs, xcb_window_t *group)
{
    if (xs->hints == NULL || (xs->hints->flags & XCB_ICCCM_WM_HINT_WINDOW_GROUP) == 0) {
        return false;
    }
    *group = xs->hints->window_group;
    return true;
}

bool xwayland_view_is_urgent(const xwayland_view *xv)
{
    return surface_is_urgent(xv->xsurface);
}

void xwayland_view_fetch_icon(xwayland_view *xv)
{
    xcb_ewmh_get_wm_icon_reply_t reply;
    cairo_surface_t *icon = NULL;
    if (wlr_xwayland_surface_fetch_icon(xv->xsurface, &reply)) {
        icon = icon_convert_ewmh(&reply, ICON_WANTED_SIZE);
        xcb_ewmh_get_wm_icon_reply_wipe(&reply);
    }
    if (icon == NULL) {
        icon = old_style_icon(xv);
    }
    if (icon == NULL) {
        icon_slot_set(xv->icon, NULL);
        icon_slot_lookup_app(xv->icon, xv->xsurface->class);
        return;
    }
    icon_slot_set(xv->icon, icon);
    cairo_surface_destroy(icon);
}

bool xwayland_view_has_strut(const xwayland_view *xv)
{
    return xv->xsurface->strut_partial != NULL || xv->has_old_strut;
}

static cairo_surface_t *old_style_icon(const xwayland_view *xv)
{
    const xcb_icccm_wm_hints_t *hints = xv->xsurface->hints;
    xcb_connection_t *connection = x11_link_connection(&xv->server->xwayland->link);
    if (connection == NULL || hints == NULL ||
        (hints->flags & XCB_ICCCM_WM_HINT_ICON_PIXMAP) == 0) {
        return NULL;
    }
    bool masked = (hints->flags & XCB_ICCCM_WM_HINT_ICON_MASK) != 0;
    return x11_pixmap_icon(connection, hints->icon_pixmap, masked ? hints->icon_mask : XCB_NONE);
}

strut xwayland_view_strut(const xwayland_view *xv)
{
    strut s = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
    const xcb_ewmh_wm_strut_partial_t *p = xv->xsurface->strut_partial;
    if (p == NULL && xv->has_old_strut) {
        p = &xv->old_strut;
    }
    if (xv->view == NULL || p == NULL) {
        return s;
    }
    s.left = strut_side(p->left, p->left_start_y, p->left_end_y);
    s.right = strut_side(p->right, p->right_start_y, p->right_end_y);
    s.top = strut_side(p->top, p->top_start_x, p->top_end_x);
    s.bottom = strut_side(p->bottom, p->bottom_start_x, p->bottom_end_x);
    return s;
}

void xwayland_view_send_states(void *self, const wm_window_view *state)
{
    xwayland_view *xv = self;
    struct wlr_xwayland_surface *xs = xv->xsurface;
    set_maximized(xs, state->maximized_horizontally, state->maximized_vertically);
    if (xs->fullscreen != state->fullscreen) {
        wlr_xwayland_surface_set_fullscreen(xs, state->fullscreen);
    }
    if (xs->minimized != state->minimized) {
        wlr_xwayland_surface_set_minimized(xs, state->minimized);
    }
    if (xs->sticky != state->sticky) {
        wlr_xwayland_surface_set_sticky(xs, state->sticky);
    }
    if (xs->shaded != state->shaded) {
        wlr_xwayland_surface_set_shaded(xs, state->shaded);
    }
    set_layer_states(xs, state);
    scaled_surfaces_refit(xv->surface_tree);
    x11_window_target target = {xwayland_shell_link(xv->server->xwayland), xs->window_id,
                                xwayland_view_scale(xv)};
    x11_window_props_publish(&xv->published, &target, state);
}

bool xwayland_view_skips_taskbar(const xwayland_view *xv)
{
    const struct wlr_xwayland_surface *xs = xv->xsurface;
    if (!xs->skip_taskbar) {
        return false;
    }
    const struct wlr_xwayland_surface *owner = xs->parent;
    wm_window_type type = xwayland_view_type(xv);
    return owner == NULL || owner->surface == NULL || owner->override_redirect || xs->skip_pager
           || (type != WM_TYPE_NORMAL && type != WM_TYPE_UNSPECIFIED)
           || xwayland_view_parent_window(xv) != NULL;
}

static uint32_t current_states(const xwayland_view *xv)
{
    const struct wlr_xwayland_surface *xs = xv->xsurface;
    uint32_t states = 0;
    states |= xs->maximized_horz ? WM_STATE_MAXIMIZED_HORZ : 0;
    states |= xs->maximized_vert ? WM_STATE_MAXIMIZED_VERT : 0;
    states |= xs->fullscreen ? WM_STATE_FULLSCREEN : 0;
    states |= xs->minimized ? WM_STATE_MINIMIZED : 0;
    states |= xs->shaded ? WM_STATE_SHADED : 0;
    states |= xs->sticky ? WM_STATE_STICKY : 0;
    states |= xs->above ? WM_STATE_ABOVE : 0;
    states |= xs->below ? WM_STATE_BELOW : 0;
    states |= xwayland_view_skips_taskbar(xv) ? WM_STATE_SKIP_TASKBAR : 0;
    states |= xs->skip_pager ? WM_STATE_SKIP_PAGER : 0;
    states |= xs->modal ? WM_STATE_MODAL : 0;
    states |= surface_is_urgent(xs) ? WM_STATE_URGENT : 0;
    return states;
}

static bool surface_is_urgent(const struct wlr_xwayland_surface *xs)
{
    bool hinted = xs->hints != NULL && xcb_icccm_wm_hints_get_urgency(xs->hints) != 0;
    return hinted || xs->demands_attention;
}

static bool has_position(const struct wlr_xwayland_surface *xs)
{
    const uint32_t position_flags =
        XCB_ICCCM_SIZE_HINT_US_POSITION | XCB_ICCCM_SIZE_HINT_P_POSITION;
    return xs->size_hints != NULL && (xs->size_hints->flags & position_flags) != 0;
}

static strut_range strut_side(uint32_t size, uint32_t start, uint32_t end)
{
    return (strut_range){(int) size, (int) start, (int) end};
}

static void set_maximized(struct wlr_xwayland_surface *xs, bool horizontally, bool vertically)
{
    if (xs->maximized_horz != horizontally || xs->maximized_vert != vertically) {
        wlr_xwayland_surface_set_maximized(xs, horizontally, vertically);
    }
}

static void set_layer_states(struct wlr_xwayland_surface *xs, const wm_window_view *state)
{
    if (xs->above != state->above) {
        wlr_xwayland_surface_set_above(xs, state->above);
    }
    if (xs->below != state->below) {
        wlr_xwayland_surface_set_below(xs, state->below);
    }
}
