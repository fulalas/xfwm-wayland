#include <string.h>

#include "changes.h"
#include "check.h"
#include "layout_sync.h"

static keyboard_layout active_layout(uint32_t group)
{
    keyboard_layout layout = { .layouts = "us,ru", .variants = ",phonetic", .count = 2,
                               .group = group };
    return layout;
}

static void test_first_report_writes_everything(void)
{
    keyboard_layout active = active_layout(0);
    layout_stored stored = { NULL, NULL, -1, false, false };
    layout_sync_plan plan = layout_sync_on_report(&active, &stored, true);

    CHECK(plan.write_layouts);
    CHECK(plan.write_variants);
    CHECK(plan.write_group);
    CHECK(!plan.lock_group);
    CHECK_INT_EQ(0, plan.group);
}

static void test_same_report_writes_nothing(void)
{
    keyboard_layout active = active_layout(1);
    layout_stored stored = { "us,ru", ",phonetic", 1, true, false };
    layout_sync_plan plan = layout_sync_on_report(&active, &stored, false);

    CHECK(!plan.write_layouts);
    CHECK(!plan.write_variants);
    CHECK(!plan.write_group);
    CHECK(!plan.write_caps_lock);
    CHECK(!plan.lock_group);
}

static void test_caps_lock_written_when_changed(void)
{
    keyboard_layout active = active_layout(0);
    layout_stored stored = { "us,ru", ",phonetic", 0, false, false };
    layout_sync_plan plan = layout_sync_on_report(&active, &stored, false);

    CHECK(plan.write_caps_lock);
    stored.has_caps_lock = true;
    plan = layout_sync_on_report(&active, &stored, false);
    CHECK(!plan.write_caps_lock);
    active.caps_lock = true;
    plan = layout_sync_on_report(&active, &stored, false);
    CHECK(plan.write_caps_lock);
    CHECK(!plan.write_group);
}

static void test_group_change_writes_group_only(void)
{
    keyboard_layout active = active_layout(1);
    layout_stored stored = { "us,ru", ",phonetic", 0, false, false };
    layout_sync_plan plan = layout_sync_on_report(&active, &stored, false);

    CHECK(!plan.write_layouts);
    CHECK(!plan.write_variants);
    CHECK(plan.write_group);
    CHECK_INT_EQ(1, plan.group);
}

static void test_startup_restores_stored_group(void)
{
    keyboard_layout active = active_layout(0);
    layout_stored stored = { "us,ru", ",phonetic", 1, false, false };
    layout_sync_plan plan = layout_sync_on_report(&active, &stored, true);

    CHECK(plan.lock_group);
    CHECK(!plan.write_group);
    CHECK_INT_EQ(1, plan.group);
}

static void test_startup_skips_restore_when_layouts_changed(void)
{
    keyboard_layout active = active_layout(0);
    layout_stored stored = { "us,de", ",phonetic", 1, false, false };
    layout_sync_plan plan = layout_sync_on_report(&active, &stored, true);

    CHECK(plan.write_layouts);
    CHECK(!plan.lock_group);
    CHECK(plan.write_group);
    CHECK_INT_EQ(0, plan.group);
}

static void test_startup_skips_out_of_range_group(void)
{
    keyboard_layout active = active_layout(0);
    layout_stored stored = { "us,ru", ",phonetic", 5, false, false };
    layout_sync_plan plan = layout_sync_on_report(&active, &stored, true);

    CHECK(!plan.lock_group);
    CHECK(plan.write_group);
    CHECK_INT_EQ(0, plan.group);
}

static void test_request_locks_new_group(void)
{
    keyboard_layout active = active_layout(0);
    layout_sync_plan plan = layout_sync_on_request(&active, 1);

    CHECK(plan.lock_group);
    CHECK(!plan.write_group);
    CHECK_INT_EQ(1, plan.group);
}

static void test_request_echo_does_nothing(void)
{
    keyboard_layout active = active_layout(1);
    layout_sync_plan plan = layout_sync_on_request(&active, 1);

    CHECK(!plan.lock_group);
    CHECK(!plan.write_group);
}

static void test_request_out_of_range_writes_back(void)
{
    keyboard_layout active = active_layout(1);
    layout_sync_plan plan = layout_sync_on_request(&active, 2);

    CHECK(!plan.lock_group);
    CHECK(plan.write_group);
    CHECK_INT_EQ(1, plan.group);
    plan = layout_sync_on_request(&active, -1);
    CHECK(plan.write_group);
}

static void test_active_properties_skip_keymap_rebuild(void)
{
    CHECK_INT_EQ(CHANGE_KEYBOARD_GROUP, change_flags_for(CHANNEL_KEYBOARD_LAYOUT, "/Active/Group"));
    CHECK_INT_EQ(0, change_flags_for(CHANNEL_KEYBOARD_LAYOUT, "/Active/Layout"));
    CHECK_INT_EQ(0, change_flags_for(CHANNEL_KEYBOARD_LAYOUT, "/Active/Variant"));
    CHECK_INT_EQ(0, change_flags_for(CHANNEL_KEYBOARD_LAYOUT, "/Active/CapsLock"));
    CHECK_INT_EQ(CHANGE_INPUT, change_flags_for(CHANNEL_KEYBOARD_LAYOUT, "/Default/XkbLayout"));
    CHECK_INT_EQ(CHANGE_INPUT, change_flags_for(CHANNEL_KEYBOARD_LAYOUT, "/Active/GroupPolicy"));
    CHECK_INT_EQ(CHANGE_INPUT,
                 change_flags_for(CHANNEL_KEYBOARD_LAYOUT, "/Active/GroupDefaults"));
}

static void test_policy_missing_is_global(void)
{
    keyboard_prefs prefs = { .group_policy = KEYBOARD_GROUP_PER_APP };

    const char *const defaults[] = { "", "firefox", NULL };

    layout_sync_read_policy(&prefs, KEYBOARD_GROUP_GLOBAL, defaults);
    CHECK_INT_EQ(KEYBOARD_GROUP_GLOBAL, prefs.group_policy);
    CHECK_INT_EQ(0, (int) prefs.group_default_count);
    layout_sync_read_policy(&prefs, 7, NULL);
    CHECK_INT_EQ(KEYBOARD_GROUP_GLOBAL, prefs.group_policy);
    layout_sync_read_policy(&prefs, -1, NULL);
    CHECK_INT_EQ(KEYBOARD_GROUP_GLOBAL, prefs.group_policy);
}

static void test_policy_reads_defaults(void)
{
    const char *const defaults[] = { "", " firefox ,\tThunar ", NULL };
    keyboard_prefs prefs = { 0 };

    layout_sync_read_policy(&prefs, KEYBOARD_GROUP_PER_APP, defaults);
    CHECK_INT_EQ(KEYBOARD_GROUP_PER_APP, prefs.group_policy);
    CHECK_INT_EQ(2, (int) prefs.group_default_count);
    CHECK(strcmp(prefs.group_defaults[1], "firefox,Thunar") == 0);
}

static void test_policy_caps_default_count(void)
{
    const char *const defaults[] = { "", "a", "b", "c", "d", "e", "f", "g", "h", "i", NULL };
    keyboard_prefs prefs = { 0 };

    layout_sync_read_policy(&prefs, KEYBOARD_GROUP_PER_WINDOW, defaults);
    CHECK_INT_EQ(KEYBOARD_GROUPS_MAX, (int) prefs.group_default_count);
}

int main(void)
{
    static const check_case cases[] = {
        { "first_report_writes_everything", test_first_report_writes_everything },
        { "same_report_writes_nothing", test_same_report_writes_nothing },
        { "caps_lock_written_when_changed", test_caps_lock_written_when_changed },
        { "group_change_writes_group_only", test_group_change_writes_group_only },
        { "startup_restores_stored_group", test_startup_restores_stored_group },
        { "startup_skips_restore_when_layouts_changed",
          test_startup_skips_restore_when_layouts_changed },
        { "startup_skips_out_of_range_group", test_startup_skips_out_of_range_group },
        { "request_locks_new_group", test_request_locks_new_group },
        { "request_echo_does_nothing", test_request_echo_does_nothing },
        { "request_out_of_range_writes_back", test_request_out_of_range_writes_back },
        { "active_properties_skip_keymap_rebuild", test_active_properties_skip_keymap_rebuild },
        { "policy_missing_is_global", test_policy_missing_is_global },
        { "policy_reads_defaults", test_policy_reads_defaults },
        { "policy_caps_default_count", test_policy_caps_default_count },
    };

    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
