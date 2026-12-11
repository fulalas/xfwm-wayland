#include "desktop_state.h"
#include "focus.h"
#include "present.h"
#include "size_hints.h"
#include "stack.h"
#include "states.h"
#include "transients.h"
#include "urgency.h"
#include "window_ops.h"

static void refresh_type(wm_desktop *desktop, wm_window *window);

void wm_window_set_title(wm_desktop *desktop, wm_window *window, const char *title)
{
    rules_set_text(desktop, window, window_set_title, title);
    window->decor_valid = false;
    present_flush(desktop);
}

void wm_window_set_app_id(wm_desktop *desktop, wm_window *window, const char *app_id)
{
    rules_set_text(desktop, window, window_set_app_id, app_id);
    present_flush(desktop);
}

void wm_window_set_type(wm_desktop *desktop, wm_window *window, wm_window_type type)
{
    window->requested_type = type;
    refresh_type(desktop, window);
    present_flush(desktop);
}

void wm_window_set_capabilities(wm_desktop *desktop, wm_window *window, uint32_t capabilities)
{
    bool had_border = window_has_flag(window, WINDOW_HAS_BORDER);
    window->capabilities = capabilities;
    window_update_flags(window);
    if (window_has_flag(window, WINDOW_HAS_BORDER) != had_border) {
        window_ops_refit(desktop, window);
        present_request_configure(window);
    }
    present_flush(desktop);
}

void wm_window_set_size_hints(wm_desktop *desktop, wm_window *window, const wm_size_hints *hints)
{
    window->hints = *hints;
    size_hints_normalize(&window->hints);
    window_update_flags(window);
    present_flush(desktop);
}

void wm_window_set_parent(wm_desktop *desktop, wm_window *window, wm_window *parent)
{
    bool allowed = parent == NULL
                   || (parent != window && window_list_contains(&desktop->stack, parent)
                       && !transient_is_descendant_of(parent, window));
    if (allowed) {
        window->parent = parent;
        refresh_type(desktop, window);
        stack_place_above_parent(desktop, window);
        if (parent != NULL && desktop->focus.focused == parent && transient_is_modal(window)
            && window->visible) {
            focus_set(desktop, window);
        }
    }
    present_flush(desktop);
}

void wm_window_set_opaque(wm_desktop *desktop, wm_window *window, bool opaque)
{
    if (window->opaque != opaque) {
        window->opaque = opaque;
        window_mark_dirty(window);
        present_flush(desktop);
    }
}

void wm_window_set_opacity(wm_desktop *desktop, wm_window *window, double opacity)
{
    window->opacity = window_opacity_from_double(opacity);
    window_mark_dirty(window);
    present_flush(desktop);
}

void wm_window_size_committed(wm_desktop *desktop, wm_window *window, wm_size size)
{
    wm_rect *client = &window->client;
    const wm_rect *configured = &window->configured;
    if (window->moving_edges & WM_EDGE_LEFT) {
        client->x = wm_rect_right(configured) - size.width;
    }
    if (window->moving_edges & WM_EDGE_TOP) {
        client->y = wm_rect_bottom(configured) - size.height;
    }
    client->width = size.width;
    client->height = size.height;
    window->configured = *client;
    window->follow_drawn = false;
    if (!window->resizing) {
        window->moving_edges = 0;
    }
    window_mark_dirty(window);
    present_flush(desktop);
}

void wm_window_content_drawn(wm_desktop *desktop, wm_window *window, wm_size size)
{
    window->drawn = size;
    if (!window->follow_drawn || window->frozen) {
        return;
    }
    bool caught_up = size.width == window->client.width && size.height == window->client.height;
    if (caught_up && !window->resizing) {
        window->follow_drawn = false;
        window->moving_edges = 0;
    }
    window_mark_dirty(window);
    present_flush(desktop);
}

void wm_window_demand_attention(wm_desktop *desktop, wm_window *window)
{
    urgency_set(desktop, window);
    present_flush(desktop);
}

void wm_window_clear_attention(wm_desktop *desktop, wm_window *window)
{
    urgency_clear(desktop, window);
    present_flush(desktop);
}

void wm_window_not_responding(wm_desktop *desktop, wm_window *window)
{
    if (window->close_requested) {
        desktop->ports.commands.ask_terminate(desktop->ports.commands.self, window->handle);
    }
    present_flush(desktop);
}

void wm_window_icon_changed(wm_desktop *desktop, wm_window *window)
{
    window->has_icon = true;
    window->decor_valid = false;
    window_mark_dirty(window);
    present_flush(desktop);
}

static void refresh_type(wm_desktop *desktop, wm_window *window)
{
    bool was_sticky = window_is_sticky(window);
    window_apply_type(window);
    if (was_sticky && !window_is_sticky(window)) {
        states_unstick(desktop, window);
    }
    window_update_flags(window);
    stack_update_layers(desktop);
}
