#include "check.h"
#include "xwayland/x11_emulated_mode.h"
#include "xwayland/x11_scale.h"

static void test_missing_property_is_not_emulated(void)
{
    wm_rect rect = x11_emulated_mode_pick(NULL, 0, (wm_point){0, 0});
    CHECK(wm_rect_is_empty(&rect));
}

static void test_one_monitor_gives_its_rect(void)
{
    const uint32_t words[] = {0, 0, 1920, 1080};
    CHECK_RECT_EQ(((wm_rect){0, 0, 1920, 1080}),
                  x11_emulated_mode_pick(words, 4, (wm_point){0, 0}));
}

static void test_rect_of_the_window_monitor_wins(void)
{
    const uint32_t words[] = {0, 0, 800, 600, 1920, 0, 800, 600};
    CHECK_RECT_EQ(((wm_rect){1920, 0, 800, 600}),
                  x11_emulated_mode_pick(words, 8, (wm_point){1920, 0}));
}

static void test_monitor_without_mode_is_not_emulated(void)
{
    const uint32_t words[] = {0, 0, 800, 600};
    wm_rect rect = x11_emulated_mode_pick(words, 4, (wm_point){1920, 0});
    CHECK(wm_rect_is_empty(&rect));
}

static void test_empty_and_partial_rects_are_skipped(void)
{
    const uint32_t words[] = {0, 0, 0, 1080, 0, 0, 800, 600, 7, 7};
    CHECK_RECT_EQ(((wm_rect){0, 0, 800, 600}),
                  x11_emulated_mode_pick(words, 10, (wm_point){0, 0}));
    wm_rect partial = x11_emulated_mode_pick(words, 3, (wm_point){0, 0});
    CHECK(wm_rect_is_empty(&partial));
}

static void test_odd_mode_keeps_exact_x_size_at_fractional_scale(void)
{
    wm_rect x = {0, 0, 1366, 768};
    wm_rect logical = x11_scale_rect_from_x(1.5, x);
    CHECK(x11_scale_rect_to_x(1.5, logical).width != x.width);
    CHECK_RECT_EQ(x, x11_scale_rect_to_x_near(1.5, logical, x));
}

int main(void)
{
    static const check_case cases[] = {
        {"missing_property_is_not_emulated", test_missing_property_is_not_emulated},
        {"one_monitor_gives_its_rect", test_one_monitor_gives_its_rect},
        {"rect_of_the_window_monitor_wins", test_rect_of_the_window_monitor_wins},
        {"monitor_without_mode_is_not_emulated", test_monitor_without_mode_is_not_emulated},
        {"empty_and_partial_rects_are_skipped", test_empty_and_partial_rects_are_skipped},
        {"odd_mode_keeps_exact_x_size_at_fractional_scale",
         test_odd_mode_keeps_exact_x_size_at_fractional_scale},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
