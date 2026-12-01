#include "check.h"
#include "input/pointer_warp.h"

static const double EXACT = 1e-9;

static pointer_warp warp_to(double x, double y)
{
    return (pointer_warp){
        .cursor_x = 110.0,
        .cursor_y = 220.0,
        .from_x = 10.0,
        .from_y = 20.0,
        .to_x = x,
        .to_y = y,
        .width = 400,
        .height = 300,
        .scale = 1.0,
    };
}

static void test_moves_by_surface_distance(void)
{
    pointer_warp warp = warp_to(50.0, 70.0);
    double x = 0.0;
    double y = 0.0;
    CHECK(pointer_warp_target(&warp, &x, &y));
    CHECK_DOUBLE_NEAR(150.0, x, EXACT);
    CHECK_DOUBLE_NEAR(270.0, y, EXACT);
}

static void test_moves_backwards(void)
{
    pointer_warp warp = warp_to(0.0, 0.0);
    double x = 0.0;
    double y = 0.0;
    CHECK(pointer_warp_target(&warp, &x, &y));
    CHECK_DOUBLE_NEAR(100.0, x, EXACT);
    CHECK_DOUBLE_NEAR(200.0, y, EXACT);
}

static void test_divides_by_xwayland_scale(void)
{
    pointer_warp warp = warp_to(50.0, 60.0);
    warp.scale = 2.0;
    double x = 0.0;
    double y = 0.0;
    CHECK(pointer_warp_target(&warp, &x, &y));
    CHECK_DOUBLE_NEAR(130.0, x, EXACT);
    CHECK_DOUBLE_NEAR(240.0, y, EXACT);
}

static void test_keeps_sub_pixel_target(void)
{
    pointer_warp warp = warp_to(11.0, 20.4);
    warp.scale = 2.0;
    double x = 0.0;
    double y = 0.0;
    CHECK(pointer_warp_target(&warp, &x, &y));
    CHECK_DOUBLE_NEAR(110.5, x, EXACT);
    CHECK_DOUBLE_NEAR(220.2, y, EXACT);
}

static void test_chained_warps_land_exactly(void)
{
    pointer_warp first = warp_to(400.0 / 2, 300.0 / 2);
    first.scale = 2.0;
    double x = 0.0;
    double y = 0.0;
    CHECK(pointer_warp_target(&first, &x, &y));
    pointer_warp second = first;
    second.cursor_x = x;
    second.cursor_y = y;
    second.from_x = first.to_x;
    second.from_y = first.to_y;
    second.to_x = 300.0;
    second.to_y = 100.0;
    CHECK(pointer_warp_target(&second, &x, &y));
    CHECK_DOUBLE_NEAR(110.0 + (300.0 - 10.0) / 2.0, x, EXACT);
    CHECK_DOUBLE_NEAR(220.0 + (100.0 - 20.0) / 2.0, y, EXACT);
}

static void test_accepts_last_pixel_inside(void)
{
    pointer_warp warp = warp_to(399.5, 299.5);
    double x = 0.0;
    double y = 0.0;
    CHECK(pointer_warp_target(&warp, &x, &y));
}

static void test_rejects_points_outside_surface(void)
{
    const double outside[][2] = {{-0.5, 10.0}, {10.0, -0.5}, {400.0, 10.0}, {10.0, 300.0}};
    for (size_t i = 0; i < sizeof(outside) / sizeof(outside[0]); i++) {
        pointer_warp warp = warp_to(outside[i][0], outside[i][1]);
        double x = -1.0;
        double y = -1.0;
        CHECK(!pointer_warp_target(&warp, &x, &y));
        CHECK_DOUBLE_NEAR(-1.0, x, EXACT);
        CHECK_DOUBLE_NEAR(-1.0, y, EXACT);
    }
}

static void test_rejects_empty_surface(void)
{
    pointer_warp warp = warp_to(0.0, 0.0);
    warp.width = 0;
    warp.height = 0;
    double x = 0.0;
    double y = 0.0;
    CHECK(!pointer_warp_target(&warp, &x, &y));
}

static const check_case CASES[] = {
    {"moves_by_surface_distance", test_moves_by_surface_distance},
    {"moves_backwards", test_moves_backwards},
    {"divides_by_xwayland_scale", test_divides_by_xwayland_scale},
    {"keeps_sub_pixel_target", test_keeps_sub_pixel_target},
    {"chained_warps_land_exactly", test_chained_warps_land_exactly},
    {"accepts_last_pixel_inside", test_accepts_last_pixel_inside},
    {"rejects_points_outside_surface", test_rejects_points_outside_surface},
    {"rejects_empty_surface", test_rejects_empty_surface},
};

int main(void)
{
    return check_run(CASES, sizeof(CASES) / sizeof(CASES[0]));
}
