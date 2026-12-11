#include "check.h"
#include "display_off.h"
#include "fake_source.h"

static void test_defaults_follow_the_power_manager(void)
{
    static const fake_entry entries[] = { { NULL, NULL } };
    setting_source source = fake_source(entries);
    CHECK_INT_EQ(900000, display_off_ms_from(&source, false));
    CHECK_INT_EQ(600000, display_off_ms_from(&source, true));
}

static void test_only_off_counts(void)
{
    static const fake_entry entries[] = {
        { "dpms-on-ac-sleep", "2" }, { "dpms-on-ac-off", "5" },
        { "dpms-on-battery-sleep", "3" }, { "dpms-on-battery-off", "7" }, { NULL, NULL },
    };
    setting_source source = fake_source(entries);
    CHECK_INT_EQ(300000, display_off_ms_from(&source, false));
    CHECK_INT_EQ(420000, display_off_ms_from(&source, true));
}

static void test_never_when_off_is_zero_or_disabled(void)
{
    static const fake_entry zeros[] = {
        { "dpms-on-ac-sleep", "10" }, { "dpms-on-ac-off", "0" }, { NULL, NULL },
    };
    static const fake_entry disabled[] = { { "dpms-enabled", "false" }, { NULL, NULL } };
    static const fake_entry presenting[] = { { "presentation-mode", "true" }, { NULL, NULL } };
    setting_source zero_source = fake_source(zeros);
    setting_source disabled_source = fake_source(disabled);
    setting_source presenting_source = fake_source(presenting);
    CHECK_INT_EQ(0, display_off_ms_from(&zero_source, false));
    CHECK_INT_EQ(0, display_off_ms_from(&disabled_source, false));
    CHECK_INT_EQ(0, display_off_ms_from(&presenting_source, false));
}

static void test_huge_times_are_capped(void)
{
    static const fake_entry entries[] = { { "dpms-on-ac-off", "999999" }, { NULL, NULL } };
    setting_source source = fake_source(entries);
    CHECK_INT_EQ(2100000000u, display_off_ms_from(&source, false));
}

static void test_only_used_keys_reload(void)
{
    CHECK(display_off_key("dpms-enabled"));
    CHECK(display_off_key("presentation-mode"));
    CHECK(display_off_key("dpms-on-ac-off"));
    CHECK(display_off_key("dpms-on-battery-off"));
    CHECK(!display_off_key("dpms-on-ac-sleep"));
    CHECK(!display_off_key("dpms-on-battery-sleep"));
    CHECK(!display_off_key("dpms-sleep-mode"));
}

int main(void)
{
    static const check_case cases[] = {
        { "defaults_follow_the_power_manager", test_defaults_follow_the_power_manager },
        { "only_off_counts", test_only_off_counts },
        { "never_when_off_is_zero_or_disabled", test_never_when_off_is_zero_or_disabled },
        { "huge_times_are_capped", test_huge_times_are_capped },
        { "only_used_keys_reload", test_only_used_keys_reload },
    };

    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
