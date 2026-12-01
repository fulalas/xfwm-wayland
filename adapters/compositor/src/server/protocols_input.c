#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_cursor_shape_v1.h>
#include <wlr/types/wlr_idle_inhibit_v1.h>
#include <wlr/types/wlr_idle_notify_v1.h>
#include <wlr/types/wlr_input_method_v2.h>
#include <wlr/types/wlr_keyboard_shortcuts_inhibit_v1.h>
#include <wlr/types/wlr_pointer_constraints_v1.h>
#include <wlr/types/wlr_pointer_gestures_v1.h>
#include <wlr/types/wlr_relative_pointer_v1.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_text_input_v3.h>
#include <wlr/types/wlr_virtual_keyboard_v1.h>
#include <wlr/types/wlr_virtual_pointer_v1.h>
#include <wlr/util/log.h>

#include "input/pointer_warp.h"
#include "input/seat.h"
#include "pointer-warp-v1-protocol.h"
#include "protocols.h"
#include "util/resource.h"
#include "xwayland/xwayland.h"

enum {
    CURSOR_SHAPE_VERSION = 1,
    POINTER_WARP_VERSION = 1,
};

static void bind_pointer_warp(struct wl_client *client, void *data, uint32_t version, uint32_t id);
static void warp_pointer(struct wl_client *client, struct wl_resource *resource,
                         struct wl_resource *surface, struct wl_resource *pointer, wl_fixed_t x,
                         wl_fixed_t y, uint32_t serial);

static const struct wp_pointer_warp_v1_interface pointer_warp_impl = {
    .destroy = resource_handle_destroy,
    .warp_pointer = warp_pointer,
};

bool protocols_create_input(compositor *server)
{
    struct wl_display *display = server->display;
    protocol_globals *globals = &server->globals;
    globals->relative_pointer = wlr_relative_pointer_manager_v1_create(display);
    globals->gestures = wlr_pointer_gestures_v1_create(display);
    globals->constraints = wlr_pointer_constraints_v1_create(display);
    globals->shortcuts_inhibit = wlr_keyboard_shortcuts_inhibit_v1_create(display);
    globals->cursor_shape = wlr_cursor_shape_manager_v1_create(display, CURSOR_SHAPE_VERSION);
    globals->virtual_keyboard = wlr_virtual_keyboard_manager_v1_create(display);
    globals->virtual_pointer = wlr_virtual_pointer_manager_v1_create(display);
    globals->idle_notifier = wlr_idle_notifier_v1_create(display);
    globals->idle_inhibit = wlr_idle_inhibit_v1_create(display);
    wlr_text_input_manager_v3_create(display);
    wlr_input_method_manager_v2_create(display);
    wl_global_create(display, &wp_pointer_warp_v1_interface, POINTER_WARP_VERSION, server,
                     bind_pointer_warp);
    if (globals->gestures == NULL) {
        wlr_log(WLR_ERROR, "cannot create the pointer gestures global");
        return false;
    }
    return true;
}

static void bind_pointer_warp(struct wl_client *client, void *data, uint32_t version, uint32_t id)
{
    resource_bind(client, &wp_pointer_warp_v1_interface, version, id, &pointer_warp_impl, data,
                  NULL);
}

static void warp_pointer(struct wl_client *client, struct wl_resource *resource,
                         struct wl_resource *surface, struct wl_resource *pointer, wl_fixed_t x,
                         wl_fixed_t y, uint32_t serial)
{
    (void) client;
    compositor *server = wl_resource_get_user_data(resource);
    struct wlr_seat_client *seat_client = wlr_seat_client_from_pointer_resource(pointer);
    if (seat_client == NULL || !wlr_seat_client_validate_event_serial(seat_client, serial)) {
        return;
    }
    const struct wlr_seat_pointer_state *state = &seat_wlr(server->seat)->pointer_state;
    struct wlr_surface *focused = wlr_surface_from_resource(surface);
    if (state->focused_surface != focused) {
        return;
    }
    const struct wlr_cursor *cursor = seat_cursor(server->seat);
    pointer_warp warp = {
        .cursor_x = cursor->x,
        .cursor_y = cursor->y,
        .from_x = state->sx,
        .from_y = state->sy,
        .to_x = wl_fixed_to_double(x),
        .to_y = wl_fixed_to_double(y),
        .width = focused->current.width,
        .height = focused->current.height,
        .scale = xwayland_surface_scale(server, focused),
    };
    double lx = 0.0;
    double ly = 0.0;
    if (pointer_warp_target(&warp, &lx, &ly)) {
        seat_warp_on_surface(server->seat, lx, ly, warp.to_x, warp.to_y);
    }
}
