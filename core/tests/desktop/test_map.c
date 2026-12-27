#include "check.h"
#include "fake_ports.h"

static void test_center_placement(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_window *window = fake_map(desktop, 1, (wm_rect) {0, 0, 400, 300});
    CHECK_RECT_EQ(((wm_rect) {760, 398, 400, 300}), fake_client_of(window));
    CHECK_RECT_EQ(((wm_rect) {760, 398, 400, 300}), fake_configured(&world, fake_handle(1)));
    wm_desktop_destroy(desktop);
}

static void test_mouse_placement(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    config.placement.mode = WM_PLACE_MOUSE;
    world.pointer = (wm_point) {100, 100};
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_window *window = fake_map(desktop, 1, (wm_rect) {0, 0, 400, 300});
    CHECK_RECT_EQ(((wm_rect) {4, 20, 400, 300}), fake_client_of(window));
    wm_desktop_destroy(desktop);
}

static void test_smart_placement_avoids_overlap(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_window *first = fake_map(desktop, 1, (wm_rect) {0, 0, 1000, 700});
    wm_window *second = fake_map(desktop, 2, (wm_rect) {0, 0, 1000, 700});
    CHECK_RECT_EQ(((wm_rect) {4, 20, 1000, 700}), fake_client_of(first));
    CHECK_RECT_EQ(((wm_rect) {916, 376, 1000, 700}), fake_client_of(second));
    wm_desktop_destroy(desktop);
}

static void test_transient_centered_on_parent(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_window *parent = fake_map(desktop, 1, (wm_rect) {0, 0, 400, 300});
    wm_window_desc desc = fake_desc(2, (wm_rect) {0, 0, 200, 100});
    desc.type = WM_TYPE_DIALOG;
    desc.parent = parent;
    wm_window *dialog = wm_window_map(desktop, &desc);
    CHECK_RECT_EQ(((wm_rect) {860, 498, 200, 100}), fake_client_of(dialog));
    wm_desktop_destroy(desktop);
}

static void test_dialog_asking_for_origin_is_centered(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_window_desc desc = fake_desc_at(1, (wm_rect) {4, 20, 200, 100});
    desc.type = WM_TYPE_DIALOG;
    desc.gravity_offset = (wm_point) {4, 20};
    wm_window *dialog = wm_window_map(desktop, &desc);
    CHECK_RECT_EQ(((wm_rect) {860, 490, 200, 100}), fake_client_of(dialog));
    wm_desktop_destroy(desktop);
}

static void test_dialog_centered_on_offset_screen_is_centered(void)
{
    fake_world world;
    fake_world_init(&world);
    world.outputs[0].full = world.outputs[0].usable = (wm_rect) {1000, 0, 1920, 1080};
    fake_world_add_output(&world, (wm_rect) {2920, 0, 1920, 1080}, (wm_rect) {2920, 0, 1920, 1080});
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_window_desc desc = fake_desc_at(1, (wm_rect) {2824, 510, 200, 100});
    desc.type = WM_TYPE_DIALOG;
    desc.gravity_offset = (wm_point) {4, 20};
    wm_window *dialog = wm_window_map(desktop, &desc);
    CHECK_RECT_EQ(((wm_rect) {3780, 490, 200, 100}), fake_client_of(dialog));
    wm_desktop_destroy(desktop);
}

static void test_given_position_is_kept_visible(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_window *window = fake_map_at(desktop, 1, (wm_rect) {1800, 50, 400, 300});
    CHECK_RECT_EQ(((wm_rect) {1516, 50, 400, 300}), fake_client_of(window));
    wm_desktop_destroy(desktop);
}

static void test_large_window_is_auto_maximized(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_window *window = fake_map(desktop, 1, (wm_rect) {0, 0, 1920, 1080});
    wm_window_view view = wm_window_current_view(window);
    CHECK(view.maximized);
    CHECK_RECT_EQ(((wm_rect) {0, 0, 1920, 1080}), view.frame);
    wm_desktop_destroy(desktop);
}

static void test_margins_reduce_work_area(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    config.placement.margins = (wm_margins) {100, 0, 0, 0};
    world.outputs[0].usable = (wm_rect) {0, 0, 1920, 1050};
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_window *window = fake_map(desktop, 1, (wm_rect) {0, 0, 400, 300});
    CHECK_RECT_EQ(((wm_rect) {760, 433, 400, 300}), fake_client_of(window));
    wm_desktop_destroy(desktop);
}

static void test_transient_follows_parent_workspace(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_window *parent = fake_map(desktop, 1, (wm_rect) {0, 0, 400, 300});
    wm_desktop_switch_workspace(desktop, 2);
    wm_window_desc desc = fake_desc(2, (wm_rect) {0, 0, 200, 100});
    desc.type = WM_TYPE_DIALOG;
    desc.parent = parent;
    wm_window *dialog = wm_window_map(desktop, &desc);
    CHECK_INT_EQ(0, wm_window_current_view(dialog).workspace);
    CHECK(!wm_window_current_view(dialog).visible);
    wm_desktop_destroy(desktop);
}

static void test_unmap_reports_stacking(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_window *first = fake_map(desktop, 1, (wm_rect) {0, 0, 400, 300});
    fake_map(desktop, 2, (wm_rect) {0, 0, 400, 300});
    wm_window_unmap(desktop, first);
    CHECK_INT_EQ(1, world.stacking_count);
    CHECK(world.stacking[0] == fake_handle(2));
    wm_desktop_destroy(desktop);
}

static void test_size_commit_keeps_right_edge_on_left_resize(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_window *window = fake_map(desktop, 1, (wm_rect) {0, 0, 400, 300});
    wm_request_resize(desktop, window, WM_EDGE_LEFT);
    wm_window_size_committed(desktop, window, (wm_size) {380, 300});
    CHECK_RECT_EQ(((wm_rect) {780, 398, 380, 300}), fake_client_of(window));
    wm_desktop_destroy(desktop);
}

static int launched_workspace(wm_desktop *desktop, const char *launch_id)
{
    wm_window_desc desc = fake_desc(1, (wm_rect) {0, 0, 400, 300});
    desc.launch_id = launch_id;
    return wm_window_current_view(wm_window_map(desktop, &desc)).workspace;
}

static void test_launch_forgotten_after_timeout(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_launch_started(desktop, "token-a");
    fake_advance(&world, desktop, 10000);
    wm_desktop_switch_workspace(desktop, 2);
    CHECK_INT_EQ(2, launched_workspace(desktop, "token-a"));
    wm_desktop_destroy(desktop);
}

static void test_launch_forgotten_after_clock_wraps(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_launch_started(desktop, "token-a");
    fake_advance(&world, desktop, 0x80000000u + 5000);
    wm_desktop_switch_workspace(desktop, 2);
    CHECK_INT_EQ(2, launched_workspace(desktop, "token-a"));
    wm_desktop_destroy(desktop);
}

static void test_launched_window_opens_on_launch_workspace(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_launch_started(desktop, "token-a");
    fake_advance(&world, desktop, 200);
    wm_desktop_switch_workspace(desktop, 2);
    CHECK_INT_EQ(0, launched_workspace(desktop, "token-a"));
    wm_desktop_destroy(desktop);
}

static void test_requested_workspace_beats_launch_workspace(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_launch_started(desktop, "token-a");
    fake_advance(&world, desktop, 200);
    wm_desktop_switch_workspace(desktop, 2);
    wm_window_desc desc = fake_desc(1, (wm_rect) {0, 0, 400, 300});
    desc.launch_id = "token-a";
    desc.has_workspace = true;
    desc.workspace = 1;
    CHECK_INT_EQ(1, wm_window_current_view(wm_window_map(desktop, &desc)).workspace);
    wm_desktop_destroy(desktop);
}

static void test_finished_launch_forgotten_soon(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_launch_started(desktop, "token-a");
    wm_launch_finished(desktop, "token-a");
    fake_advance(&world, desktop, 1000);
    wm_desktop_switch_workspace(desktop, 2);
    CHECK_INT_EQ(2, launched_workspace(desktop, "token-a"));
    wm_desktop_destroy(desktop);
}

static void test_finished_launch_still_places_window(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_launch_started(desktop, "token-a");
    fake_advance(&world, desktop, 200);
    wm_desktop_switch_workspace(desktop, 2);
    wm_launch_finished(desktop, "token-a");
    fake_advance(&world, desktop, 500);
    CHECK_INT_EQ(0, launched_workspace(desktop, "token-a"));
    wm_desktop_destroy(desktop);
}

static void test_launch_follows_removed_workspace(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_desktop_switch_workspace(desktop, 3);
    wm_launch_started(desktop, "token-a");
    wm_desktop_remove_workspace(desktop, 1);
    CHECK_INT_EQ(2, launched_workspace(desktop, "token-a"));
    wm_desktop_destroy(desktop);
}

static void test_late_launch_id_moves_new_window(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_launch_started(desktop, "token-a");
    fake_advance(&world, desktop, 200);
    wm_desktop_switch_workspace(desktop, 1);
    wm_window *window = fake_map(desktop, 1, (wm_rect) {0, 0, 400, 300});
    CHECK_INT_EQ(1, wm_window_current_view(window).workspace);
    CHECK(wm_window_launched(desktop, window, "token-a"));
    CHECK_INT_EQ(0, wm_window_current_view(window).workspace);
    wm_desktop_destroy(desktop);
}

static void test_old_window_keeps_its_workspace(void)
{
    fake_world world;
    fake_world_init(&world);
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_create(&world, &config);
    wm_desktop_switch_workspace(desktop, 1);
    wm_window *window = fake_map(desktop, 1, (wm_rect) {0, 0, 400, 300});
    fake_advance(&world, desktop, 5000);
    wm_desktop_switch_workspace(desktop, 0);
    wm_launch_started(desktop, "token-a");
    CHECK(!wm_window_launched(desktop, window, "token-a"));
    CHECK_INT_EQ(1, wm_window_current_view(window).workspace);
    wm_desktop_destroy(desktop);
}

static const check_case CASES[] = {
    {"center_placement", test_center_placement},
    {"mouse_placement", test_mouse_placement},
    {"smart_placement_avoids_overlap", test_smart_placement_avoids_overlap},
    {"transient_centered_on_parent", test_transient_centered_on_parent},
    {"dialog_asking_for_origin_is_centered", test_dialog_asking_for_origin_is_centered},
    {"dialog_centered_on_offset_screen_is_centered",
     test_dialog_centered_on_offset_screen_is_centered},
    {"given_position_is_kept_visible", test_given_position_is_kept_visible},
    {"large_window_is_auto_maximized", test_large_window_is_auto_maximized},
    {"margins_reduce_work_area", test_margins_reduce_work_area},
    {"transient_follows_parent_workspace", test_transient_follows_parent_workspace},
    {"unmap_reports_stacking", test_unmap_reports_stacking},
    {"launch_forgotten_after_timeout", test_launch_forgotten_after_timeout},
    {"launch_forgotten_after_clock_wraps", test_launch_forgotten_after_clock_wraps},
    {"launched_window_opens_on_launch_workspace",
     test_launched_window_opens_on_launch_workspace},
    {"finished_launch_forgotten_soon", test_finished_launch_forgotten_soon},
    {"finished_launch_still_places_window", test_finished_launch_still_places_window},
    {"launch_follows_removed_workspace", test_launch_follows_removed_workspace},
    {"late_launch_id_moves_new_window", test_late_launch_id_moves_new_window},
    {"requested_workspace_beats_launch_workspace",
     test_requested_workspace_beats_launch_workspace},
    {"old_window_keeps_its_workspace", test_old_window_keeps_its_workspace},
    {"size_commit_keeps_right_edge_on_left_resize",
     test_size_commit_keeps_right_edge_on_left_resize},
};

int main(void)
{
    return check_run(CASES, sizeof(CASES) / sizeof(CASES[0]));
}
