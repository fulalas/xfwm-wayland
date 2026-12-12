#ifndef COMPOSITOR_SEAT_PRIVATE_H
#define COMPOSITOR_SEAT_PRIVATE_H

#include <wayland-server-core.h>

#include "compositor/remote_input.h"
#include "compositor/services.h"
#include "pointer_target.h"
#include "seat.h"

struct wlr_keyboard;
struct wlr_seat_client;
struct wlr_tablet_v2_tablet_tool;
struct xcursor_cache;

typedef struct cursor_image cursor_image;
typedef struct keyboards keyboards;
typedef struct pointer_input pointer_input;
typedef struct touch_input touch_input;
typedef struct tablet_input tablet_input;
typedef struct absolute_input absolute_input;
typedef struct gestures gestures;
typedef struct constraints constraints;
typedef struct selection selection;
typedef struct virtual_input virtual_input;
typedef struct remote_input remote_input;
typedef struct shortcuts shortcuts;
typedef struct surface_watch surface_watch;

typedef struct button_input {
    uint32_t button;
    bool pressed;
    uint32_t time_ms;
    const struct wlr_input_device *device;
} button_input;

typedef struct motion_delta {
    double dx;
    double dy;
} motion_delta;

typedef struct seat_focus {
    view *view;
    struct wlr_surface *layer;
    struct wlr_surface *popup;
    struct wlr_surface *unmanaged;
    struct wlr_surface *current;
    int64_t intent_ms;
} seat_focus;

enum {
    INPUT_SERIALS_MAX = 32,
};

struct seat {
    compositor *server;
    struct wlr_seat *wlr_seat;
    struct wlr_cursor *cursor;
    cursor_image *image;
    keyboards *keyboards;
    pointer_input *pointer;
    touch_input *touch;
    tablet_input *tablet;
    absolute_input *absolute;
    gestures *gestures;
    constraints *constraints;
    selection *selection;
    virtual_input *virtual_input;
    remote_input *remote_input;
    shortcuts *shortcuts;
    surface_watch *surface_watch;
    seat_focus focus;
    struct wl_list devices;
    struct wl_listener new_input;
    struct wl_listener session_active;
    struct wl_listener keyboard_grab_begin;
    struct wl_listener keyboard_grab_end;
    struct wl_event_source *warp_motion;
    struct wl_event_source *repick;
    uint32_t input_serials[INPUT_SERIALS_MAX];
    size_t next_input_serial;
};

void seat_track_device(seat *seat, struct wlr_input_device *device);
void seat_add_device(seat *seat, struct wlr_input_device *device);
pointer_hit seat_hit_at_cursor(const seat *seat);
void seat_focus_reenter(seat *seat);
void seat_focus_popup_grab(seat *seat, struct wlr_surface *root);
void seat_focus_grab_ended(seat *seat);
wm_pointer_event seat_core_event(const seat *seat, const pointer_hit *hit, uint32_t time_ms);
void seat_track_pointer(seat *seat);

keyboards *keyboards_create(seat *seat);
void keyboards_destroy(keyboards *keyboards);
void keyboards_add(keyboards *keyboards, struct wlr_keyboard *keyboard);
void keyboards_add_virtual(keyboards *keyboards, struct wlr_keyboard *keyboard);
void keyboards_reload(keyboards *keyboards);
void keyboards_lock_group(keyboards *keyboards, uint32_t group);
void keyboards_view_focused(keyboards *keyboards, view *view);
void keyboards_window_gone(keyboards *keyboards, const void *owner);
void seat_note_input_serial(seat *seat, uint32_t serial);
size_t keyboards_forwarded_keys(const keyboards *keyboards, const struct wlr_keyboard *keyboard,
                                uint32_t *keys);
shortcuts *shortcuts_create(seat *seat);
void shortcuts_destroy(shortcuts *shortcuts);
void shortcuts_focus_changed(shortcuts *shortcuts, struct wlr_surface *surface);
bool shortcuts_inhibited(const shortcuts *shortcuts, const struct wlr_surface *surface);
void libinput_config_apply(struct wlr_input_device *device, const pointer_prefs *prefs);

pointer_input *pointer_input_create(seat *seat);
void pointer_input_destroy(pointer_input *pointer);
void pointer_input_motion(pointer_input *pointer, uint32_t time_ms);
void pointer_input_repick(pointer_input *pointer, uint32_t time_ms);
void pointer_input_forget_hit(pointer_input *pointer);
void pointer_input_button(pointer_input *pointer, const button_input *input);
void pointer_input_surface_gone(pointer_input *pointer, struct wlr_surface *surface);
void pointer_input_release_device(pointer_input *pointer, const struct wlr_input_device *device,
                                  uint32_t time_ms);
void pointer_input_release_all(pointer_input *pointer, uint32_t time_ms);
bool pointer_input_holds_device(const pointer_input *pointer,
                                const struct wlr_input_device *device);
void pointer_input_release_grab(pointer_input *pointer);

cursor_image *cursor_image_create(seat *seat);
void cursor_image_destroy(cursor_image *image);
typedef struct cursor_surface {
    struct wlr_surface *surface;
    int32_t hotspot_x;
    int32_t hotspot_y;
} cursor_surface;

void cursor_image_reload(cursor_image *image);
void cursor_image_refresh(cursor_image *image);
void cursor_image_set_surface(cursor_image *image, const cursor_surface *surface);
bool cursor_image_tablet_accepts(const struct wlr_tablet_v2_tablet_tool *tool,
                                 const struct wlr_seat_client *client);
void cursor_image_set_core_shape(cursor_image *image, wm_cursor_shape shape);
void cursor_image_use_core(cursor_image *image);
void cursor_image_use_client(cursor_image *image);
const char *cursor_image_shape_over(const cursor_image *image, struct wlr_surface *surface);
void cursor_image_drag_started(cursor_image *image);
void cursor_image_show_drag_action(cursor_image *image, uint32_t action);
struct xcursor_cache *cursor_image_xcursors(const cursor_image *image);

touch_input *touch_input_create(seat *seat);
void touch_input_destroy(touch_input *touch);
void touch_input_cancel_all(touch_input *touch);
bool touch_input_position(touch_input *touch, int32_t id, layout_point *position);
tablet_input *tablet_input_create(seat *seat);
void tablet_input_destroy(tablet_input *tablet);
void tablet_input_add(tablet_input *tablet, struct wlr_input_device *device);
void tablet_input_release_tips(tablet_input *tablet, const struct wlr_input_device *device,
                               uint32_t time_ms);
bool tablet_input_holds_serial(const tablet_input *tablet, uint32_t serial);
gestures *gestures_create(seat *seat);
void gestures_destroy(gestures *gestures);
constraints *constraints_create(seat *seat);
void constraints_destroy(constraints *constraints);
motion_delta constraints_filter_motion(const constraints *constraints, motion_delta delta);
void constraints_pointer_moved(constraints *constraints);
selection *selection_create(seat *seat);
void selection_destroy(selection *selection);
void selection_drag_moved(selection *selection);
void selection_modifiers_changed(selection *selection, uint32_t modifiers);
virtual_input *virtual_input_create(seat *seat);
void virtual_input_destroy(virtual_input *virtual_input);
remote_input *remote_input_create(seat *seat);
void remote_input_destroy(remote_input *remote_input);
void remote_input_set_active(remote_input *remote_input, bool active);
void remote_input_send(remote_input *remote_input, const remote_input_event *event);

#endif
