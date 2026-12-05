#include "adaptive_sync_rule.h"

adaptive_sync_tries adaptive_sync_rule_tries(bool supported, bool wanted)
{
    if (!supported) {
        return (adaptive_sync_tries){{ADAPTIVE_SYNC_TRY_UNTOUCHED}, 1};
    }
    if (wanted) {
        return (adaptive_sync_tries){{ADAPTIVE_SYNC_TRY_ON, ADAPTIVE_SYNC_TRY_OFF}, 2};
    }
    return (adaptive_sync_tries){{ADAPTIVE_SYNC_TRY_OFF}, 1};
}

bool adaptive_sync_rule_needs_change(bool supported, bool enabled, bool wanted)
{
    return supported && enabled != wanted;
}
