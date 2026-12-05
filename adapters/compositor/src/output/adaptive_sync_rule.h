#ifndef COMPOSITOR_ADAPTIVE_SYNC_RULE_H
#define COMPOSITOR_ADAPTIVE_SYNC_RULE_H

#include <stdbool.h>

enum {
    ADAPTIVE_SYNC_TRIES_MAX = 2,
};

typedef enum adaptive_sync_try {
    ADAPTIVE_SYNC_TRY_ON,
    ADAPTIVE_SYNC_TRY_OFF,
    ADAPTIVE_SYNC_TRY_UNTOUCHED,
} adaptive_sync_try;

typedef struct adaptive_sync_tries {
    adaptive_sync_try items[ADAPTIVE_SYNC_TRIES_MAX];
    int count;
} adaptive_sync_tries;

adaptive_sync_tries adaptive_sync_rule_tries(bool supported, bool wanted);
bool adaptive_sync_rule_needs_change(bool supported, bool enabled, bool wanted);

#endif
