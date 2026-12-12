#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_seat.h>

#include "shell/layer_shell.h"
#include "util/clock.h"
#include "server/lock.h"
#include "osd/osd.h"
#include "shell/layer_mapping.h"
#include "seat_private.h"

enum {
    INTENT_WINDOW_MS = 2 * CLOCK_MS_PER_SECOND,
};

static struct wlr_surface *focus_target(const seat *seat);
static bool overrides_popup_grab(const seat *seat);
static struct wlr_surface *exclusive_layer(const seat *seat);
static void keyboard_enter(seat *seat, struct wlr_surface *surface, bool past_grab);

void seat_focus_view(seat *s, view *v)
{
    bool changed = s->focus.view != v;
    if (changed) {
        if (s->focus.view != NULL) {
            view_unfocus(s->focus.view);
        }
        s->focus.view = v;
        s->focus.intent_ms = 0;
        if (v != NULL) {
            view_focus(v);
        }
    }
    s->focus.layer = NULL;
    s->focus.unmanaged = NULL;
    seat_focus_refresh(s);
    if (changed && v != NULL) {
        keyboards_view_focused(s->keyboards, v);
    }
}

void seat_focus_clicked_view(seat *s)
{
    s->focus.intent_ms = 0;
    if (s->focus.layer != NULL || s->focus.unmanaged != NULL) {
        s->focus.layer = NULL;
        s->focus.unmanaged = NULL;
        seat_focus_refresh(s);
    }
}

view *seat_focused_view(const seat *s)
{
    return s != NULL ? s->focus.view : NULL;
}

void seat_focus_layer(seat *s, struct wlr_surface *surface)
{
    s->focus.layer = surface;
    s->focus.clicked_layer = NULL;
    seat_focus_refresh(s);
}

void seat_focus_clicked_layer(seat *s, struct wlr_surface *surface)
{
    if (s->focus.layer != surface) {
        s->focus.layer = surface;
        s->focus.clicked_layer = surface;
    }
    seat_focus_refresh(s);
}

void seat_focus_typed(seat *s)
{
    if (layer_mapping_typed_in_clicked(s->focus.current, s->focus.clicked_layer, s->focus.popup)) {
        s->focus.clicked_layer = NULL;
    }
}

void seat_note_intent(seat *s)
{
    s->focus.intent_ms = clock_now_ms();
}

bool seat_take_intent(seat *s)
{
    bool recent = clock_now_ms() - s->focus.intent_ms < INTENT_WINDOW_MS;
    s->focus.intent_ms = 0;
    return recent;
}

void seat_focus_popup_grab(seat *s, struct wlr_surface *root)
{
    if (root == NULL || !wlr_seat_keyboard_has_grab(s->wlr_seat)) {
        return;
    }
    s->focus.popup = root;
    seat_focus_refresh(s);
}

void seat_focus_grab_ended(seat *s)
{
    if (layer_mapping_menu_drops_focus(s->focus.layer, s->focus.clicked_layer, s->focus.popup)) {
        s->focus.layer = NULL;
    }
    s->focus.popup = NULL;
    seat_focus_refresh(s);
}

void seat_focus_reenter(seat *s)
{
    struct wlr_surface *surface = s->wlr_seat->keyboard_state.focused_surface;
    if (surface == NULL) {
        return;
    }
    wlr_seat_keyboard_clear_focus(s->wlr_seat);
    keyboard_enter(s, surface, true);
}

void seat_focus_unmanaged(seat *s, struct wlr_surface *surface)
{
    s->focus.unmanaged = surface;
    seat_focus_refresh(s);
}

void seat_surface_gone(seat *s, struct wlr_surface *surface)
{
    if (s->focus.layer == surface) {
        s->focus.layer = NULL;
    }
    if (s->focus.clicked_layer == surface) {
        s->focus.clicked_layer = NULL;
    }
    if (s->focus.popup == surface) {
        s->focus.popup = NULL;
    }
    if (s->focus.unmanaged == surface) {
        s->focus.unmanaged = NULL;
    }
    if (s->focus.current == surface) {
        s->focus.current = NULL;
        wlr_seat_keyboard_notify_clear_focus(s->wlr_seat);
    }
    pointer_input_surface_gone(s->pointer, surface);
    seat_focus_refresh(s);
}

void seat_view_destroyed(seat *s, view *v)
{
    if (s == NULL) {
        return;
    }
    struct wlr_surface *surface = view_surface(v);
    if (s->focus.view == v) {
        s->focus.view = NULL;
    }
    if (surface != NULL) {
        seat_surface_gone(s, surface);
    }
}

void seat_window_destroyed(seat *s, const void *owner)
{
    if (s != NULL) {
        keyboards_window_gone(s->keyboards, owner);
    }
}

void seat_focus_refresh(seat *s)
{
    if (s->focus.popup != NULL && overrides_popup_grab(s)) {
        wlr_seat_keyboard_end_grab(s->wlr_seat);
    }
    struct wlr_surface *target = focus_target(s);
    if (target == s->focus.current && target == s->wlr_seat->keyboard_state.focused_surface) {
        return;
    }
    keyboard_enter(s, target, target != NULL && target == s->focus.popup);
    s->focus.current = target;
    shortcuts_focus_changed(s->shortcuts, target);
}

static struct wlr_surface *focus_target(const seat *s)
{
    compositor *server = s->server;
    if (seat_input_route(s) == INPUT_ROUTE_LOCKED) {
        return session_lock_focus(server->lock);
    }
    struct wlr_surface *exclusive = exclusive_layer(s);
    if (exclusive != NULL) {
        return exclusive;
    }
    if (osd_is_modal(server->osd)) {
        return s->focus.current;
    }
    if (s->focus.popup != NULL) {
        return s->focus.popup;
    }
    if (s->focus.layer != NULL) {
        return s->focus.layer;
    }
    if (s->focus.unmanaged != NULL) {
        return s->focus.unmanaged;
    }
    return s->focus.view != NULL ? view_surface(s->focus.view) : NULL;
}

static bool overrides_popup_grab(const seat *s)
{
    if (seat_input_route(s) == INPUT_ROUTE_LOCKED) {
        return true;
    }
    struct wlr_surface *exclusive = exclusive_layer(s);
    return exclusive != NULL && exclusive != s->focus.popup;
}

static struct wlr_surface *exclusive_layer(const seat *s)
{
    layer_shell *shell = s->server->layer_shell;
    return shell != NULL ? layer_shell_exclusive_focus(shell) : NULL;
}

static void keyboard_enter(seat *s, struct wlr_surface *surface, bool past_grab)
{
    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(s->wlr_seat);
    uint32_t keys[WLR_KEYBOARD_KEYS_CAP];
    size_t count = 0;
    const struct wlr_keyboard_modifiers *modifiers = NULL;
    if (surface != NULL && keyboard != NULL) {
        count = keyboards_forwarded_keys(s->keyboards, keyboard, keys);
        modifiers = &keyboard->modifiers;
    }
    if (past_grab) {
        wlr_seat_keyboard_enter(s->wlr_seat, surface, keys, count, modifiers);
    } else if (surface == NULL) {
        wlr_seat_keyboard_notify_clear_focus(s->wlr_seat);
    } else {
        wlr_seat_keyboard_notify_enter(s->wlr_seat, surface, keys, count, modifiers);
    }
}
