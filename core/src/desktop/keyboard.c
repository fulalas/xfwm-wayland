#include "actions.h"
#include "cycle.h"
#include "desktop_state.h"
#include "focus.h"
#include "menu.h"
#include "moveresize.h"
#include "present.h"

typedef struct key_grab {
    wm_dispatch (*key)(wm_desktop *desktop, const wm_key_event *event);
    bool (*repeats)(const wm_desktop *desktop, const wm_key_event *event);
} key_grab;

static const key_grab menu_grab = {menu_key, menu_key_repeats};
static const key_grab cycle_grab = {cycle_key, cycle_key_repeats};
static const key_grab moveresize_grab = {moveresize_key, moveresize_key_repeats};

static const key_grab *active_key_grab(const wm_desktop *desktop);
static wm_dispatch dispatch_key(wm_desktop *desktop, const wm_key_event *event);

wm_dispatch wm_key_pressed(wm_desktop *desktop, const wm_key_event *event)
{
    focus_note_user_input(desktop, event->time_ms);
    actions_cancel_tap(desktop);
    wm_dispatch result = dispatch_key(desktop, event);
    present_flush(desktop);
    return result;
}

bool wm_key_repeats(const wm_desktop *desktop, const wm_key_event *event)
{
    const key_grab *grab = active_key_grab(desktop);
    return grab != NULL ? grab->repeats(desktop, event) : actions_key_repeats(desktop, event);
}

wm_dispatch wm_key_released(wm_desktop *desktop, const wm_key_event *event)
{
    wm_dispatch result = actions_release_key(desktop, event);
    if (result == WM_FORWARD && cycle_is_active(desktop)) {
        result = cycle_key_release(desktop, event);
    } else if (result == WM_FORWARD && active_key_grab(desktop) != NULL) {
        result = WM_CONSUMED;
    }
    present_flush(desktop);
    return result;
}

bool wm_key_is_bound(const wm_desktop *desktop, const wm_key_event *event)
{
    const keybindings *keys = &desktop->keys;
    return keybindings_command_for(keys, event) != NULL ||
           keybindings_action_for(keys, event) != WM_ACTION_NONE ||
           keybindings_app_shortcut_for(keys, event) != NULL;
}

void wm_modifiers_changed(wm_desktop *desktop, uint32_t modifiers)
{
    desktop->modifiers = modifiers;
    if (cycle_is_active(desktop)) {
        cycle_modifiers_changed(desktop, modifiers);
    }
    present_flush(desktop);
}

static const key_grab *active_key_grab(const wm_desktop *desktop)
{
    if (menu_is_active(desktop)) {
        return &menu_grab;
    }
    if (cycle_is_active(desktop)) {
        return &cycle_grab;
    }
    if (moveresize_takes_keys(desktop)) {
        return &moveresize_grab;
    }
    return NULL;
}

static wm_dispatch dispatch_key(wm_desktop *desktop, const wm_key_event *event)
{
    const key_grab *grab = active_key_grab(desktop);
    return grab != NULL ? grab->key(desktop, event) : actions_handle_key(desktop, event);
}
