#include "active_layout.h"

#include "layout_sync.h"

enum {
    NO_GROUP = -1,
};

static int read_group(XfconfChannel *channel);
static int apply_plan(const layout_sync_plan *plan, XfconfChannel *channel,
                      const keyboard_layout *active);

int active_layout_report(active_layout *state, XfconfChannel *channel,
                         const keyboard_layout *reported)
{
    bool may_restore = !state->is_known;

    state->current = *reported;
    state->is_known = true;
    if (!channel) {
        return NO_GROUP;
    }
    char *layouts = xfconf_channel_get_string(channel, layout_sync_layouts_property, NULL);
    char *variants = xfconf_channel_get_string(channel, layout_sync_variants_property, NULL);
    layout_stored stored = {
        .layouts = layouts,
        .variants = variants,
        .group = read_group(channel),
        .has_caps_lock = xfconf_channel_has_property(channel, layout_sync_caps_lock_property),
        .caps_lock = xfconf_channel_get_bool(channel, layout_sync_caps_lock_property, FALSE),
    };
    layout_sync_plan plan = layout_sync_on_report(reported, &stored, may_restore);

    g_free(layouts);
    g_free(variants);
    return apply_plan(&plan, channel, reported);
}

int active_layout_requested(const active_layout *state, XfconfChannel *channel)
{
    if (!state->is_known || !channel) {
        return NO_GROUP;
    }
    layout_sync_plan plan = layout_sync_on_request(&state->current, read_group(channel));

    return apply_plan(&plan, channel, &state->current);
}

static int read_group(XfconfChannel *channel)
{
    return xfconf_channel_get_int(channel, layout_sync_group_property, NO_GROUP);
}

static int apply_plan(const layout_sync_plan *plan, XfconfChannel *channel,
                      const keyboard_layout *active)
{
    if (plan->write_layouts) {
        xfconf_channel_set_string(channel, layout_sync_layouts_property, active->layouts);
    }
    if (plan->write_variants) {
        xfconf_channel_set_string(channel, layout_sync_variants_property, active->variants);
    }
    if (plan->write_caps_lock) {
        xfconf_channel_set_bool(channel, layout_sync_caps_lock_property, active->caps_lock);
    }
    if (plan->write_group) {
        xfconf_channel_set_int(channel, layout_sync_group_property, (gint32) plan->group);
    }
    return plan->lock_group ? (int) plan->group : NO_GROUP;
}
