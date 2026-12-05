#include "check.h"
#include "output/adaptive_sync_rule.h"

static void test_unsupported_screen_is_left_alone(void)
{
    adaptive_sync_tries tries = adaptive_sync_rule_tries(false, false);
    CHECK_INT_EQ(1, tries.count);
    CHECK_INT_EQ(ADAPTIVE_SYNC_TRY_UNTOUCHED, tries.items[0]);
    tries = adaptive_sync_rule_tries(false, true);
    CHECK_INT_EQ(1, tries.count);
    CHECK_INT_EQ(ADAPTIVE_SYNC_TRY_UNTOUCHED, tries.items[0]);
}

static void test_wanted_tries_on_then_off(void)
{
    adaptive_sync_tries tries = adaptive_sync_rule_tries(true, true);
    CHECK_INT_EQ(2, tries.count);
    CHECK_INT_EQ(ADAPTIVE_SYNC_TRY_ON, tries.items[0]);
    CHECK_INT_EQ(ADAPTIVE_SYNC_TRY_OFF, tries.items[1]);
}

static void test_not_wanted_turns_it_off(void)
{
    adaptive_sync_tries tries = adaptive_sync_rule_tries(true, false);
    CHECK_INT_EQ(1, tries.count);
    CHECK_INT_EQ(ADAPTIVE_SYNC_TRY_OFF, tries.items[0]);
}

static void test_nested_screen_always_on_never_changes(void)
{
    CHECK(!adaptive_sync_rule_needs_change(false, true, false));
}

static void test_supported_screen_follows_the_setting(void)
{
    CHECK(adaptive_sync_rule_needs_change(true, true, false));
    CHECK(adaptive_sync_rule_needs_change(true, false, true));
    CHECK(!adaptive_sync_rule_needs_change(true, true, true));
    CHECK(!adaptive_sync_rule_needs_change(true, false, false));
}

int main(void)
{
    static const check_case cases[] = {
        {"unsupported_screen_is_left_alone", test_unsupported_screen_is_left_alone},
        {"wanted_tries_on_then_off", test_wanted_tries_on_then_off},
        {"not_wanted_turns_it_off", test_not_wanted_turns_it_off},
        {"nested_screen_always_on_never_changes", test_nested_screen_always_on_never_changes},
        {"supported_screen_follows_the_setting", test_supported_screen_follows_the_setting},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
