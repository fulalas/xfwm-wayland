#include "remote_keys.h"

enum {
    XKB_KEYCODE_OFFSET = 8,
    CANDIDATES_MAX = 8,
};

typedef struct modifier_key {
    xkb_keycode_t keycode;
    xkb_mod_mask_t mask;
} modifier_key;

static const xkb_keysym_t modifier_keysyms[REMOTE_KEY_MODIFIERS_MAX] = {
    XKB_KEY_Shift_L,
    XKB_KEY_ISO_Level3_Shift,
};

static size_t find_candidates(struct xkb_keymap *keymap, xkb_layout_index_t layout,
                              xkb_keysym_t keysym, xkb_keycode_t *candidates);
static bool key_has_keysym(struct xkb_keymap *keymap, xkb_keycode_t keycode,
                           xkb_layout_index_t layout, xkb_keysym_t keysym, bool first_level);
static size_t find_modifiers(struct xkb_keymap *keymap, struct xkb_state *scratch,
                             const remote_key_state *state, modifier_key *modifiers);
static bool try_modifiers(struct xkb_state *scratch, const remote_key_state *state,
                          const modifier_key *modifiers, size_t modifier_count, unsigned combo,
                          const xkb_keycode_t *candidates, size_t candidate_count,
                          xkb_keysym_t keysym, remote_key *key);

bool remote_keys_find(struct xkb_keymap *keymap, const remote_key_state *state,
                      xkb_keysym_t keysym, remote_key *key)
{
    xkb_keycode_t candidates[CANDIDATES_MAX];
    if (keymap == NULL || keysym == XKB_KEY_NoSymbol) {
        return false;
    }
    size_t candidate_count = find_candidates(keymap, state->layout, keysym, candidates);
    struct xkb_state *scratch = candidate_count > 0 ? xkb_state_new(keymap) : NULL;
    if (scratch == NULL) {
        return false;
    }
    modifier_key modifiers[REMOTE_KEY_MODIFIERS_MAX];
    size_t modifier_count = find_modifiers(keymap, scratch, state, modifiers);
    bool found = false;
    for (unsigned combo = 0; combo < (1u << modifier_count) && !found; combo++) {
        found = try_modifiers(scratch, state, modifiers, modifier_count, combo, candidates,
                              candidate_count, keysym, key);
    }
    xkb_state_unref(scratch);
    return found;
}

static size_t find_candidates(struct xkb_keymap *keymap, xkb_layout_index_t layout,
                              xkb_keysym_t keysym, xkb_keycode_t *candidates)
{
    size_t count = 0;
    xkb_keycode_t first = xkb_keymap_min_keycode(keymap);
    if (first <= XKB_KEYCODE_OFFSET) {
        first = XKB_KEYCODE_OFFSET + 1;
    }
    for (xkb_keycode_t keycode = first;
         keycode <= xkb_keymap_max_keycode(keymap) && count < CANDIDATES_MAX; keycode++) {
        if (key_has_keysym(keymap, keycode, layout, keysym, false)) {
            candidates[count++] = keycode;
        }
    }
    return count;
}

static bool key_has_keysym(struct xkb_keymap *keymap, xkb_keycode_t keycode,
                           xkb_layout_index_t layout, xkb_keysym_t keysym, bool first_level)
{
    if (layout >= xkb_keymap_num_layouts_for_key(keymap, keycode)) {
        return false;
    }
    xkb_level_index_t levels = first_level ? 1
                                           : xkb_keymap_num_levels_for_key(keymap, keycode, layout);
    for (xkb_level_index_t level = 0; level < levels; level++) {
        const xkb_keysym_t *syms = NULL;
        int count = xkb_keymap_key_get_syms_by_level(keymap, keycode, layout, level, &syms);
        for (int i = 0; i < count; i++) {
            if (syms[i] == keysym || xkb_keysym_to_upper(syms[i]) == keysym) {
                return true;
            }
        }
    }
    return false;
}

static size_t find_modifiers(struct xkb_keymap *keymap, struct xkb_state *scratch,
                             const remote_key_state *state, modifier_key *modifiers)
{
    size_t count = 0;
    for (size_t i = 0; i < REMOTE_KEY_MODIFIERS_MAX; i++) {
        for (xkb_keycode_t keycode = xkb_keymap_min_keycode(keymap);
             keycode <= xkb_keymap_max_keycode(keymap); keycode++) {
            if (keycode <= XKB_KEYCODE_OFFSET
                || !key_has_keysym(keymap, keycode, state->layout, modifier_keysyms[i], true)) {
                continue;
            }
            xkb_state_update_mask(scratch, 0, 0, 0, 0, 0, state->layout);
            xkb_state_update_key(scratch, keycode, XKB_KEY_DOWN);
            xkb_mod_mask_t mask = xkb_state_serialize_mods(scratch, XKB_STATE_MODS_DEPRESSED);
            xkb_state_update_key(scratch, keycode, XKB_KEY_UP);
            if (mask != 0 && (mask & state->depressed) != mask) {
                modifiers[count++] = (modifier_key) { keycode, mask };
            }
            break;
        }
    }
    return count;
}

static bool try_modifiers(struct xkb_state *scratch, const remote_key_state *state,
                          const modifier_key *modifiers, size_t modifier_count, unsigned combo,
                          const xkb_keycode_t *candidates, size_t candidate_count,
                          xkb_keysym_t keysym, remote_key *key)
{
    xkb_mod_mask_t depressed = state->depressed;
    for (size_t i = 0; i < modifier_count; i++) {
        if (combo & (1u << i)) {
            depressed |= modifiers[i].mask;
        }
    }
    xkb_state_update_mask(scratch, depressed, 0, state->locked, 0, 0, state->layout);
    for (size_t c = 0; c < candidate_count; c++) {
        if (xkb_state_key_get_one_sym(scratch, candidates[c]) != keysym) {
            continue;
        }
        key->keycode = candidates[c] - XKB_KEYCODE_OFFSET;
        key->modifier_count = 0;
        for (size_t i = 0; i < modifier_count; i++) {
            if (combo & (1u << i)) {
                key->modifiers[key->modifier_count++] = modifiers[i].keycode - XKB_KEYCODE_OFFSET;
            }
        }
        return true;
    }
    return false;
}
