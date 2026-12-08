#include "layout_sync.h"

#include <glib.h>
#include <string.h>

const char layout_sync_prefix[] = "/Active/";
const char layout_sync_group_property[] = "/Active/Group";
const char layout_sync_layouts_property[] = "/Active/Layout";
const char layout_sync_variants_property[] = "/Active/Variant";
const char layout_sync_caps_lock_property[] = "/Active/CapsLock";
const char layout_sync_policy_property[] = "/Active/GroupPolicy";
const char layout_sync_defaults_property[] = "/Active/GroupDefaults";

static bool same_text(const char *stored, const char *active);
static bool group_in_range(const keyboard_layout *active, int group);
static void copy_class_list(const char *list, char *target);

layout_sync_plan layout_sync_on_report(const keyboard_layout *active, const layout_stored *stored,
                                       bool may_restore)
{
    layout_sync_plan plan = {
        .write_layouts = !same_text(stored->layouts, active->layouts),
        .write_variants = !same_text(stored->variants, active->variants),
        .write_caps_lock = !stored->has_caps_lock || stored->caps_lock != active->caps_lock,
        .group = active->group,
    };
    bool restores = may_restore && !plan.write_layouts && !plan.write_variants
                    && group_in_range(active, stored->group)
                    && (uint32_t) stored->group != active->group;
    if (restores) {
        plan.lock_group = true;
        plan.group = (uint32_t) stored->group;
        return plan;
    }
    plan.write_group = stored->group != (int) active->group;
    return plan;
}

layout_sync_plan layout_sync_on_request(const keyboard_layout *active, int stored_group)
{
    layout_sync_plan plan = { .group = active->group };
    if (!group_in_range(active, stored_group)) {
        plan.write_group = true;
        return plan;
    }
    if ((uint32_t) stored_group != active->group) {
        plan.lock_group = true;
        plan.group = (uint32_t) stored_group;
    }
    return plan;
}

void layout_sync_read_policy(keyboard_prefs *prefs, int policy, const char *const *defaults)
{
    bool is_known = policy > KEYBOARD_GROUP_GLOBAL && policy <= KEYBOARD_GROUP_PER_APP;
    size_t count = 0;

    prefs->group_policy = is_known ? (keyboard_group_policy) policy : KEYBOARD_GROUP_GLOBAL;
    for (; is_known && defaults && count < KEYBOARD_GROUPS_MAX && defaults[count]; count++) {
        copy_class_list(defaults[count], prefs->group_defaults[count]);
    }
    prefs->group_default_count = count;
}

static void copy_class_list(const char *list, char *target)
{
    char **classes = g_strsplit(list, ",", -1);

    for (char **item = classes; *item; item++) {
        g_strstrip(*item);
    }
    char *joined = g_strjoinv(",", classes);

    g_strlcpy(target, joined, PREFS_TEXT_MAX);
    g_free(joined);
    g_strfreev(classes);
}

static bool same_text(const char *stored, const char *active)
{
    return stored != NULL && strcmp(stored, active) == 0;
}

static bool group_in_range(const keyboard_layout *active, int group)
{
    return group >= 0 && (uint32_t) group < active->count;
}
