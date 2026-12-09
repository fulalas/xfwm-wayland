#include "check.h"
#include "input/remote_point.h"

static const wm_rect left = { 0, 0, 1920, 1080 };
static const wm_rect right = { 1920, 0, 1280, 1024 };
static const wm_rect layout = { 0, 0, 3200, 1080 };

static void test_point_on_first_output(void)
{
    double nx = 0;
    double ny = 0;
    CHECK(remote_point_normalize(&left, &layout, 960, 540, &nx, &ny));
    CHECK_DOUBLE_NEAR(0.3, nx, 1e-9);
    CHECK_DOUBLE_NEAR(0.5, ny, 1e-9);
}

static void test_point_offset_by_output_position(void)
{
    double nx = 0;
    double ny = 0;
    CHECK(remote_point_normalize(&right, &layout, 640, 108, &nx, &ny));
    CHECK_DOUBLE_NEAR(2560.0 / 3200.0, nx, 1e-9);
    CHECK_DOUBLE_NEAR(0.1, ny, 1e-9);
}

static void test_point_kept_inside_output(void)
{
    double nx = 0;
    double ny = 0;
    CHECK(remote_point_normalize(&left, &layout, 5000, -20, &nx, &ny));
    CHECK_DOUBLE_NEAR(1919.0 / 3200.0, nx, 1e-9);
    CHECK_DOUBLE_NEAR(0, ny, 1e-9);
}

static void test_negative_layout_origin(void)
{
    wm_rect output = { -1280, 0, 1280, 1024 };
    wm_rect all = { -1280, 0, 3200, 1080 };
    double nx = 0;
    double ny = 0;
    CHECK(remote_point_normalize(&output, &all, 0, 0, &nx, &ny));
    CHECK_DOUBLE_NEAR(0, nx, 1e-9);
}

static void test_empty_area_rejected(void)
{
    wm_rect empty = { 0, 0, 0, 0 };
    double nx = 0;
    double ny = 0;
    CHECK(!remote_point_normalize(&empty, &layout, 1, 1, &nx, &ny));
    CHECK(!remote_point_normalize(&left, &empty, 1, 1, &nx, &ny));
}

int main(void)
{
    static const check_case cases[] = {
        {"point_on_first_output", test_point_on_first_output},
        {"point_offset_by_output_position", test_point_offset_by_output_position},
        {"point_kept_inside_output", test_point_kept_inside_output},
        {"negative_layout_origin", test_negative_layout_origin},
        {"empty_area_rejected", test_empty_area_rejected},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
