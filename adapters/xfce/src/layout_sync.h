#ifndef XFCE_LAYOUT_SYNC_H
#define XFCE_LAYOUT_SYNC_H

#include <stdbool.h>
#include <stdint.h>

#include "compositor/services.h"

typedef struct layout_stored {
    const char *layouts;
    const char *variants;
    int group;
    bool has_caps_lock;
    bool caps_lock;
} layout_stored;

typedef struct layout_sync_plan {
    bool write_layouts;
    bool write_variants;
    bool write_group;
    bool write_caps_lock;
    bool lock_group;
    uint32_t group;
} layout_sync_plan;

extern const char layout_sync_prefix[];
extern const char layout_sync_group_property[];
extern const char layout_sync_layouts_property[];
extern const char layout_sync_variants_property[];
extern const char layout_sync_caps_lock_property[];
extern const char layout_sync_policy_property[];
extern const char layout_sync_defaults_property[];

layout_sync_plan layout_sync_on_report(const keyboard_layout *active, const layout_stored *stored,
                                       bool may_restore);
layout_sync_plan layout_sync_on_request(const keyboard_layout *active, int stored_group);
void layout_sync_read_policy(keyboard_prefs *prefs, int policy, const char *const *defaults);

#endif
