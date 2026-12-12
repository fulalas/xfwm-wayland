#include "click_focus.h"
#include "cursor/cursor_names.h"
#include "shell/layer_shell.h"
#include "seat_private.h"

void click_focus(seat *s, const pointer_hit *hit, bool by_touch)
{
    if (hit->owner == NULL) {
        return;
    }
    node_role role = hit->owner->role;
    if (role == NODE_DESKTOP_SURFACE && s->focus.view != NULL) {
        return;
    }
    if (role == NODE_LAYER_SURFACE) {
        seat_note_intent(s);
    }
    if (role == NODE_LAYER_SURFACE || role == NODE_DESKTOP_SURFACE) {
        layer_surface *ls = hit->owner->object;
        if (!layer_surface_accepts_click_focus(ls)) {
            return;
        }
        struct wlr_surface *surface = layer_surface_wlr_surface(ls);
        if (role == NODE_LAYER_SURFACE && !by_touch && layer_surface_is_panel(ls) &&
            !cursor_name_is_text(cursor_image_shape_over(s->image, surface))) {
            if (s->focus.layer != surface) {
                seat_focus_layer(s, NULL);
            }
            return;
        }
        seat_focus_layer(s, surface);
        return;
    }
    if (role == NODE_VIEW_CLIENT || role == NODE_VIEW_FRAME) {
        seat_focus_clicked_view(s);
    }
}
