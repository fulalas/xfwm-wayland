#ifndef COMPOSITOR_REMOTE_KEYS_H
#define COMPOSITOR_REMOTE_KEYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <xkbcommon/xkbcommon.h>

enum {
    REMOTE_KEY_MODIFIERS_MAX = 2,
};

typedef struct remote_key_state {
    xkb_layout_index_t layout;
    xkb_mod_mask_t depressed;
    xkb_mod_mask_t locked;
} remote_key_state;

typedef struct remote_key {
    uint32_t keycode;
    uint32_t modifiers[REMOTE_KEY_MODIFIERS_MAX];
    size_t modifier_count;
} remote_key;

bool remote_keys_find(struct xkb_keymap *keymap, const remote_key_state *state,
                      xkb_keysym_t keysym, remote_key *key);

#endif
