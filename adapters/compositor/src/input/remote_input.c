#include <stdlib.h>
#include <string.h>
#include <wlr/interfaces/wlr_keyboard.h>
#include <wlr/interfaces/wlr_pointer.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <xkbcommon/xkbcommon.h>

#include "compositor/remote_input.h"
#include "output/output.h"
#include "remote_keys.h"
#include "remote_point.h"
#include "seat_private.h"
#include "util/clock.h"

enum {
    HELD_KEYSYMS_MAX = 32,
    WHEEL_STEP_DISTANCE = 15,
};

typedef struct held_keysym {
    uint32_t keysym;
    remote_key key;
} held_keysym;

struct remote_input {
    seat *seat;
    bool active;
    struct wlr_pointer pointer;
    struct wlr_keyboard keyboard;
    held_keysym held[HELD_KEYSYMS_MAX];
    size_t held_count;
};

static const struct wlr_pointer_impl pointer_impl = { .name = "remote-desktop-pointer" };
static const struct wlr_keyboard_impl keyboard_impl = { .name = "remote-desktop-keyboard" };

static void start(remote_input *ri);
static void stop(remote_input *ri);
static void move(remote_input *ri, const remote_input_event *event, uint32_t time_ms);
static void move_to(remote_input *ri, const remote_input_event *event, uint32_t time_ms);
static void press_button(remote_input *ri, const remote_input_event *event, uint32_t time_ms);
static void scroll(remote_input *ri, const remote_input_event *event, uint32_t time_ms);
static void scroll_steps(remote_input *ri, const remote_input_event *event, uint32_t time_ms);
static bool send_axis(remote_input *ri, struct wlr_pointer_axis_event *axis,
                      enum wl_pointer_axis orientation, double delta);
static void send_frame(remote_input *ri);
static void press_keysym(remote_input *ri, uint32_t keysym, uint32_t time_ms);
static void release_keysym(remote_input *ri, uint32_t keysym, uint32_t time_ms);
static void send_key(remote_input *ri, uint32_t keycode, bool pressed, uint32_t time_ms);
static void release_all(remote_input *ri, uint32_t time_ms);
static struct wlr_output *output_named(const remote_input *ri, const char *name);

remote_input *remote_input_create(seat *s)
{
    remote_input *ri = calloc(1, sizeof(*ri));
    if (ri != NULL) {
        ri->seat = s;
    }
    return ri;
}

void remote_input_destroy(remote_input *ri)
{
    if (ri == NULL) {
        return;
    }
    remote_input_set_active(ri, false);
    free(ri);
}

void remote_input_set_active(remote_input *ri, bool active)
{
    if (active == ri->active) {
        return;
    }
    if (active) {
        start(ri);
    } else {
        stop(ri);
    }
}

void remote_input_send(remote_input *ri, const remote_input_event *event)
{
    if (!ri->active) {
        return;
    }
    uint32_t time_ms = (uint32_t) clock_now_ms();
    switch (event->kind) {
    case REMOTE_INPUT_MOTION:
        move(ri, event, time_ms);
        break;
    case REMOTE_INPUT_MOTION_ABSOLUTE:
        move_to(ri, event, time_ms);
        break;
    case REMOTE_INPUT_BUTTON:
        press_button(ri, event, time_ms);
        break;
    case REMOTE_INPUT_AXIS:
        scroll(ri, event, time_ms);
        break;
    case REMOTE_INPUT_AXIS_DISCRETE:
        scroll_steps(ri, event, time_ms);
        break;
    case REMOTE_INPUT_KEYCODE:
        send_key(ri, event->code, event->pressed, time_ms);
        break;
    case REMOTE_INPUT_KEYSYM:
        if (event->pressed) {
            press_keysym(ri, event->code, time_ms);
        } else {
            release_keysym(ri, event->code, time_ms);
        }
        break;
    case REMOTE_INPUT_RELEASE:
        release_all(ri, time_ms);
        break;
    }
}

static void start(remote_input *ri)
{
    wlr_pointer_init(&ri->pointer, &pointer_impl, "Remote desktop pointer");
    seat_add_device(ri->seat, &ri->pointer.base);
    wlr_keyboard_init(&ri->keyboard, &keyboard_impl, "Remote desktop keyboard");
    seat_add_device(ri->seat, &ri->keyboard.base);
    ri->active = true;
}

static void stop(remote_input *ri)
{
    ri->active = false;
    ri->held_count = 0;
    wlr_keyboard_finish(&ri->keyboard);
    wlr_pointer_finish(&ri->pointer);
}

static void move(remote_input *ri, const remote_input_event *event, uint32_t time_ms)
{
    struct wlr_pointer_motion_event motion = {
        .pointer = &ri->pointer,
        .time_msec = time_ms,
        .delta_x = event->x,
        .delta_y = event->y,
        .unaccel_dx = event->x,
        .unaccel_dy = event->y,
    };
    wl_signal_emit_mutable(&ri->pointer.events.motion, &motion);
    send_frame(ri);
}

static void move_to(remote_input *ri, const remote_input_event *event, uint32_t time_ms)
{
    struct wlr_output *output = output_named(ri, event->output);
    if (output == NULL) {
        return;
    }
    struct wlr_box all;
    wlr_output_layout_get_box(ri->seat->server->layout, NULL, &all);
    wm_rect output_area = output_full(output_from_wlr(output));
    wm_rect layout_area = { all.x, all.y, all.width, all.height };
    struct wlr_pointer_motion_absolute_event motion = {
        .pointer = &ri->pointer,
        .time_msec = time_ms,
    };
    if (remote_point_normalize(&output_area, &layout_area, event->x, event->y, &motion.x,
                               &motion.y)) {
        wl_signal_emit_mutable(&ri->pointer.events.motion_absolute, &motion);
        send_frame(ri);
    }
}

static void press_button(remote_input *ri, const remote_input_event *event, uint32_t time_ms)
{
    struct wlr_pointer_button_event button = {
        .pointer = &ri->pointer,
        .time_msec = time_ms,
        .button = event->code,
        .state = event->pressed ? WL_POINTER_BUTTON_STATE_PRESSED
                                : WL_POINTER_BUTTON_STATE_RELEASED,
    };
    wlr_pointer_notify_button(&ri->pointer, &button);
    send_frame(ri);
}

static void scroll(remote_input *ri, const remote_input_event *event, uint32_t time_ms)
{
    struct wlr_pointer_axis_event axis = {
        .pointer = &ri->pointer,
        .time_msec = time_ms,
        .source = WL_POINTER_AXIS_SOURCE_CONTINUOUS,
        .relative_direction = WL_POINTER_AXIS_RELATIVE_DIRECTION_IDENTICAL,
    };
    bool moved = send_axis(ri, &axis, WL_POINTER_AXIS_VERTICAL_SCROLL, event->y);
    moved = send_axis(ri, &axis, WL_POINTER_AXIS_HORIZONTAL_SCROLL, event->x) || moved;
    if (event->finish) {
        if (moved) {
            send_frame(ri);
        }
        axis.delta = 0;
        axis.orientation = WL_POINTER_AXIS_VERTICAL_SCROLL;
        wl_signal_emit_mutable(&ri->pointer.events.axis, &axis);
        axis.orientation = WL_POINTER_AXIS_HORIZONTAL_SCROLL;
        wl_signal_emit_mutable(&ri->pointer.events.axis, &axis);
    }
    send_frame(ri);
}

static bool send_axis(remote_input *ri, struct wlr_pointer_axis_event *axis,
                      enum wl_pointer_axis orientation, double delta)
{
    if (delta == 0) {
        return false;
    }
    axis->orientation = orientation;
    axis->delta = delta;
    wl_signal_emit_mutable(&ri->pointer.events.axis, axis);
    return true;
}

static void scroll_steps(remote_input *ri, const remote_input_event *event, uint32_t time_ms)
{
    struct wlr_pointer_axis_event axis = {
        .pointer = &ri->pointer,
        .time_msec = time_ms,
        .source = WL_POINTER_AXIS_SOURCE_WHEEL,
        .orientation = event->code == REMOTE_AXIS_HORIZONTAL ? WL_POINTER_AXIS_HORIZONTAL_SCROLL
                                                             : WL_POINTER_AXIS_VERTICAL_SCROLL,
        .relative_direction = WL_POINTER_AXIS_RELATIVE_DIRECTION_IDENTICAL,
        .delta = (double) event->steps * WHEEL_STEP_DISTANCE,
        .delta_discrete = event->steps * WLR_POINTER_AXIS_DISCRETE_STEP,
    };
    wl_signal_emit_mutable(&ri->pointer.events.axis, &axis);
    send_frame(ri);
}

static void send_frame(remote_input *ri)
{
    wl_signal_emit_mutable(&ri->pointer.events.frame, &ri->pointer);
}

static void press_keysym(remote_input *ri, uint32_t keysym, uint32_t time_ms)
{
    struct xkb_state *state = ri->keyboard.xkb_state;
    remote_key key;
    if (state == NULL || ri->held_count == HELD_KEYSYMS_MAX) {
        return;
    }
    for (size_t i = 0; i < ri->held_count; i++) {
        if (ri->held[i].keysym == keysym) {
            return;
        }
    }
    remote_key_state now = {
        .layout = xkb_state_serialize_layout(state, XKB_STATE_LAYOUT_EFFECTIVE),
        .depressed = xkb_state_serialize_mods(state, XKB_STATE_MODS_DEPRESSED),
        .locked = xkb_state_serialize_mods(state, XKB_STATE_MODS_LOCKED),
    };
    if (!remote_keys_find(ri->keyboard.keymap, &now, keysym, &key)) {
        return;
    }
    for (size_t i = 0; i < key.modifier_count; i++) {
        send_key(ri, key.modifiers[i], true, time_ms);
    }
    send_key(ri, key.keycode, true, time_ms);
    ri->held[ri->held_count++] = (held_keysym) { keysym, key };
}

static void release_keysym(remote_input *ri, uint32_t keysym, uint32_t time_ms)
{
    for (size_t i = 0; i < ri->held_count; i++) {
        held_keysym held = ri->held[i];
        if (held.keysym != keysym) {
            continue;
        }
        ri->held[i] = ri->held[--ri->held_count];
        send_key(ri, held.key.keycode, false, time_ms);
        for (size_t m = held.key.modifier_count; m > 0; m--) {
            send_key(ri, held.key.modifiers[m - 1], false, time_ms);
        }
        return;
    }
}

static void release_all(remote_input *ri, uint32_t time_ms)
{
    ri->held_count = 0;
    while (ri->keyboard.num_keycodes > 0) {
        send_key(ri, ri->keyboard.keycodes[ri->keyboard.num_keycodes - 1], false, time_ms);
    }
    while (ri->pointer.button_count > 0) {
        struct wlr_pointer_button_event button = {
            .pointer = &ri->pointer,
            .time_msec = time_ms,
            .button = ri->pointer.buttons[ri->pointer.button_count - 1],
            .state = WL_POINTER_BUTTON_STATE_RELEASED,
        };
        wlr_pointer_notify_button(&ri->pointer, &button);
        send_frame(ri);
    }
}

static void send_key(remote_input *ri, uint32_t keycode, bool pressed, uint32_t time_ms)
{
    struct wlr_keyboard_key_event key = {
        .time_msec = time_ms,
        .keycode = keycode,
        .update_state = true,
        .state = pressed ? WL_KEYBOARD_KEY_STATE_PRESSED : WL_KEYBOARD_KEY_STATE_RELEASED,
    };
    wlr_keyboard_notify_key(&ri->keyboard, &key);
}

static struct wlr_output *output_named(const remote_input *ri, const char *name)
{
    struct wlr_output_layout_output *entry;
    if (name == NULL) {
        return NULL;
    }
    wl_list_for_each(entry, &ri->seat->server->layout->outputs, link) {
        if (strcmp(entry->output->name, name) == 0) {
            return entry->output;
        }
    }
    return NULL;
}
