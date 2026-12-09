#include <linux/input-event-codes.h>
#include <stddef.h>

#include "check.h"
#include "input/remote_keys.h"

static struct xkb_context *context;

static struct xkb_keymap *keymap_for(const char *layout)
{
    struct xkb_rule_names names = { .layout = layout };
    return xkb_keymap_new_from_names(context, &names, XKB_KEYMAP_COMPILE_NO_FLAGS);
}

static xkb_mod_mask_t mask_of(struct xkb_keymap *keymap, const char *name)
{
    return 1u << xkb_keymap_mod_get_index(keymap, name);
}

static void test_plain_letter_found_without_modifiers(void)
{
    struct xkb_keymap *keymap = keymap_for("us");
    remote_key_state state = { 0 };
    remote_key key = { 0 };
    CHECK(keymap != NULL);
    CHECK(remote_keys_find(keymap, &state, XKB_KEY_a, &key));
    CHECK_INT_EQ(KEY_A, key.keycode);
    CHECK_INT_EQ(0, key.modifier_count);
    xkb_keymap_unref(keymap);
}

static void test_upper_case_adds_shift(void)
{
    struct xkb_keymap *keymap = keymap_for("us");
    remote_key_state state = { 0 };
    remote_key key = { 0 };
    CHECK(remote_keys_find(keymap, &state, XKB_KEY_A, &key));
    CHECK_INT_EQ(KEY_A, key.keycode);
    CHECK_INT_EQ(1, key.modifier_count);
    CHECK_INT_EQ(KEY_LEFTSHIFT, key.modifiers[0]);
    CHECK(remote_keys_find(keymap, &state, XKB_KEY_exclam, &key));
    CHECK_INT_EQ(KEY_1, key.keycode);
    CHECK_INT_EQ(1, key.modifier_count);
    xkb_keymap_unref(keymap);
}

static void test_held_shift_not_added_again(void)
{
    struct xkb_keymap *keymap = keymap_for("us");
    remote_key_state state = { .depressed = mask_of(keymap, XKB_MOD_NAME_SHIFT) };
    remote_key key = { 0 };
    CHECK(remote_keys_find(keymap, &state, XKB_KEY_A, &key));
    CHECK_INT_EQ(KEY_A, key.keycode);
    CHECK_INT_EQ(0, key.modifier_count);
    xkb_keymap_unref(keymap);
}

static void test_caps_lock_flips_letter_case(void)
{
    struct xkb_keymap *keymap = keymap_for("us");
    remote_key_state state = { .locked = mask_of(keymap, XKB_MOD_NAME_CAPS) };
    remote_key key = { 0 };
    CHECK(remote_keys_find(keymap, &state, XKB_KEY_A, &key));
    CHECK_INT_EQ(KEY_A, key.keycode);
    CHECK_INT_EQ(0, key.modifier_count);
    CHECK(remote_keys_find(keymap, &state, XKB_KEY_a, &key));
    CHECK_INT_EQ(KEY_A, key.keycode);
    CHECK_INT_EQ(1, key.modifier_count);
    CHECK_INT_EQ(KEY_LEFTSHIFT, key.modifiers[0]);
    CHECK(remote_keys_find(keymap, &state, XKB_KEY_1, &key));
    CHECK_INT_EQ(0, key.modifier_count);
    xkb_keymap_unref(keymap);
}

static void test_altgr_symbols_add_level_three(void)
{
    struct xkb_keymap *keymap = keymap_for("de");
    remote_key_state state = { 0 };
    remote_key key = { 0 };
    CHECK(remote_keys_find(keymap, &state, XKB_KEY_at, &key));
    CHECK_INT_EQ(KEY_Q, key.keycode);
    CHECK_INT_EQ(1, key.modifier_count);
    CHECK(key.modifiers[0] != KEY_LEFTSHIFT);
    CHECK(remote_keys_find(keymap, &state, XKB_KEY_braceleft, &key));
    CHECK_INT_EQ(KEY_7, key.keycode);
    CHECK_INT_EQ(1, key.modifier_count);
    xkb_keymap_unref(keymap);
}

static void test_special_keys_found(void)
{
    struct xkb_keymap *keymap = keymap_for("us");
    remote_key_state state = { 0 };
    remote_key key = { 0 };
    CHECK(remote_keys_find(keymap, &state, XKB_KEY_Return, &key));
    CHECK_INT_EQ(KEY_ENTER, key.keycode);
    CHECK(remote_keys_find(keymap, &state, XKB_KEY_Shift_L, &key));
    CHECK_INT_EQ(KEY_LEFTSHIFT, key.keycode);
    CHECK_INT_EQ(0, key.modifier_count);
    xkb_keymap_unref(keymap);
}

static void test_uses_given_layout(void)
{
    struct xkb_keymap *keymap = keymap_for("us,de");
    remote_key_state state = { 0 };
    remote_key key = { 0 };
    CHECK(remote_keys_find(keymap, &state, XKB_KEY_y, &key));
    CHECK_INT_EQ(KEY_Y, key.keycode);
    state.layout = 1;
    CHECK(remote_keys_find(keymap, &state, XKB_KEY_y, &key));
    CHECK_INT_EQ(KEY_Z, key.keycode);
    xkb_keymap_unref(keymap);
}

static void test_missing_keysym_rejected(void)
{
    struct xkb_keymap *keymap = keymap_for("us");
    remote_key_state state = { 0 };
    remote_key key = { 0 };
    CHECK(!remote_keys_find(keymap, &state, XKB_KEY_Cyrillic_a, &key));
    CHECK(!remote_keys_find(keymap, &state, XKB_KEY_NoSymbol, &key));
    CHECK(!remote_keys_find(NULL, &state, XKB_KEY_a, &key));
    xkb_keymap_unref(keymap);
}

int main(void)
{
    static const check_case cases[] = {
        {"plain_letter_found_without_modifiers", test_plain_letter_found_without_modifiers},
        {"upper_case_adds_shift", test_upper_case_adds_shift},
        {"held_shift_not_added_again", test_held_shift_not_added_again},
        {"caps_lock_flips_letter_case", test_caps_lock_flips_letter_case},
        {"altgr_symbols_add_level_three", test_altgr_symbols_add_level_three},
        {"special_keys_found", test_special_keys_found},
        {"uses_given_layout", test_uses_given_layout},
        {"missing_keysym_rejected", test_missing_keysym_rejected},
    };
    context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    int result = check_run(cases, sizeof(cases) / sizeof(cases[0]));
    xkb_context_unref(context);
    return result;
}
