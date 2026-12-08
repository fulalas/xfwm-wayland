#include <string.h>

#include "check.h"
#include "input/group_memory.h"

static int window_a;
static int window_b;
static int window_c;

static group_memory *memory_with(keyboard_group_policy policy, const char *defaults_1)
{
    keyboard_prefs prefs = {.group_policy = policy, .group_default_count = 2};
    strcpy(prefs.group_defaults[1], defaults_1);
    group_memory *memory = group_memory_create();
    group_memory_configure(memory, &prefs, false);
    return memory;
}

static void test_global_policy_remembers_nothing(void)
{
    group_memory *memory = memory_with(KEYBOARD_GROUP_GLOBAL, "");
    group_window a = {&window_a, 10, "foot", NULL};
    CHECK(!group_memory_follows_windows(memory));
    group_memory_store(memory, &a, 1);
    CHECK_INT_EQ(0, group_memory_choose(memory, &a, 2));
    group_memory_destroy(memory);
}

static void test_per_window_keeps_each_window(void)
{
    group_memory *memory = memory_with(KEYBOARD_GROUP_PER_WINDOW, "");
    group_window a = {&window_a, 10, "foot", NULL};
    group_window b = {&window_b, 10, "foot", NULL};
    group_memory_store(memory, &a, 1);
    CHECK_INT_EQ(1, group_memory_choose(memory, &a, 2));
    CHECK_INT_EQ(0, group_memory_choose(memory, &b, 2));
    group_memory_forget(memory, &window_a);
    CHECK_INT_EQ(0, group_memory_choose(memory, &a, 2));
    group_memory_destroy(memory);
}

static void test_per_app_shares_by_pid(void)
{
    group_memory *memory = memory_with(KEYBOARD_GROUP_PER_APP, "");
    group_window a = {&window_a, 10, "foot", NULL};
    group_window b = {&window_b, 10, "foot", NULL};
    group_window c = {&window_c, 11, "foot", NULL};
    group_memory_store(memory, &a, 1);
    CHECK_INT_EQ(1, group_memory_choose(memory, &b, 2));
    CHECK_INT_EQ(0, group_memory_choose(memory, &c, 2));
    CHECK_INT_EQ(1, group_memory_choose(memory, &b, 2));
    group_memory_forget(memory, &window_a);
    CHECK_INT_EQ(1, group_memory_choose(memory, &b, 2));
    group_memory_forget(memory, &window_b);
    CHECK_INT_EQ(0, group_memory_choose(memory, &b, 2));
    group_memory_destroy(memory);
}

static void test_per_app_without_pid_uses_class(void)
{
    group_memory *memory = memory_with(KEYBOARD_GROUP_PER_APP, "");
    group_window a = {&window_a, 0, "xterm", NULL};
    group_window b = {&window_b, 0, "xterm", NULL};
    group_window c = {&window_c, 12, "xterm", NULL};
    group_memory_store(memory, &a, 1);
    CHECK_INT_EQ(1, group_memory_choose(memory, &b, 2));
    CHECK_INT_EQ(0, group_memory_choose(memory, &c, 2));
    group_memory_destroy(memory);
}

static void test_per_app_long_class_without_pid(void)
{
    char long_class[300];
    memset(long_class, 'x', sizeof(long_class) - 1);
    long_class[sizeof(long_class) - 1] = '\0';
    group_memory *memory = memory_with(KEYBOARD_GROUP_PER_APP, "");
    group_window a = {&window_a, 0, long_class, NULL};
    group_window b = {&window_b, 0, long_class, NULL};
    group_memory_store(memory, &a, 1);
    CHECK_INT_EQ(1, group_memory_choose(memory, &b, 2));
    group_memory_destroy(memory);
}

static void test_per_app_store_updates_all_windows(void)
{
    group_memory *memory = memory_with(KEYBOARD_GROUP_PER_APP, "");
    group_window a = {&window_a, 10, "foot", NULL};
    group_window b = {&window_b, 10, "foot", NULL};
    group_memory_choose(memory, &a, 2);
    group_memory_choose(memory, &b, 2);
    group_memory_store(memory, &b, 1);
    group_memory_forget(memory, &window_b);
    CHECK_INT_EQ(1, group_memory_choose(memory, &a, 2));
    group_memory_destroy(memory);
}

static void test_defaults_match_class_or_instance(void)
{
    group_memory *memory = memory_with(KEYBOARD_GROUP_PER_WINDOW, "Firefox,thunar");
    group_window a = {&window_a, 10, "firefox", NULL};
    group_window b = {&window_b, 11, "Xterm", "thunar"};
    group_window c = {&window_c, 12, "fire", NULL};
    CHECK_INT_EQ(1, group_memory_choose(memory, &a, 2));
    CHECK_INT_EQ(1, group_memory_choose(memory, &b, 2));
    CHECK_INT_EQ(0, group_memory_choose(memory, &c, 2));
    CHECK_INT_EQ(0, group_memory_choose(memory, &a, 1));
    group_memory_destroy(memory);
}

static void test_remembered_beats_default(void)
{
    group_memory *memory = memory_with(KEYBOARD_GROUP_PER_WINDOW, "firefox");
    group_window a = {&window_a, 10, "firefox", NULL};
    CHECK_INT_EQ(1, group_memory_choose(memory, &a, 2));
    group_memory_store(memory, &a, 0);
    CHECK_INT_EQ(0, group_memory_choose(memory, &a, 2));
    group_memory_destroy(memory);
}

static void test_policy_change_clears(void)
{
    group_memory *memory = memory_with(KEYBOARD_GROUP_PER_WINDOW, "");
    group_window a = {&window_a, 10, "foot", NULL};
    group_memory_store(memory, &a, 1);
    keyboard_prefs prefs = {.group_policy = KEYBOARD_GROUP_PER_WINDOW};
    group_memory_configure(memory, &prefs, false);
    CHECK_INT_EQ(1, group_memory_choose(memory, &a, 2));
    prefs.group_policy = KEYBOARD_GROUP_PER_APP;
    group_memory_configure(memory, &prefs, false);
    CHECK_INT_EQ(0, group_memory_choose(memory, &a, 2));
    group_memory_store(memory, &a, 1);
    group_memory_configure(memory, &prefs, true);
    CHECK_INT_EQ(0, group_memory_choose(memory, &a, 2));
    group_memory_destroy(memory);
}

static void test_many_windows_grow(void)
{
    static char handles[40];
    group_memory *memory = memory_with(KEYBOARD_GROUP_PER_WINDOW, "");
    for (int i = 0; i < 40; i++) {
        group_window w = {&handles[i], i + 1, "foot", NULL};
        group_memory_store(memory, &w, (uint32_t) (i % 2));
    }
    for (int i = 0; i < 40; i++) {
        group_window w = {&handles[i], i + 1, "foot", NULL};
        CHECK_INT_EQ(i % 2, group_memory_choose(memory, &w, 2));
    }
    group_memory_destroy(memory);
}

int main(void)
{
    static const check_case cases[] = {
        {"global_policy_remembers_nothing", test_global_policy_remembers_nothing},
        {"per_window_keeps_each_window", test_per_window_keeps_each_window},
        {"per_app_shares_by_pid", test_per_app_shares_by_pid},
        {"per_app_without_pid_uses_class", test_per_app_without_pid_uses_class},
        {"per_app_long_class_without_pid", test_per_app_long_class_without_pid},
        {"per_app_store_updates_all_windows", test_per_app_store_updates_all_windows},
        {"defaults_match_class_or_instance", test_defaults_match_class_or_instance},
        {"remembered_beats_default", test_remembered_beats_default},
        {"policy_change_clears", test_policy_change_clears},
        {"many_windows_grow", test_many_windows_grow},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
