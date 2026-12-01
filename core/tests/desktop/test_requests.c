#include "check.h"
#include "fake_input.h"
#include "fake_ports.h"

static const wm_rect small = {0, 0, 400, 300};

static wm_desktop *start(fake_world *world)
{
    fake_world_init(world);
    wm_config config = fake_config();
    return fake_desktop_create(world, &config);
}

static void test_minimize_sends_no_configure(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    fake_map(desktop, 2, small);
    wm_window *window = fake_map(desktop, 1, small);
    int calls = world.configure_calls;
    wm_request_state(desktop, window, &(wm_state_change) {WM_STATE_MINIMIZED, 0});
    CHECK(wm_window_current_view(window).minimized);
    CHECK_INT_EQ(calls, world.configure_calls);
    wm_desktop_destroy(desktop);
}

static void test_refused_maximize_still_answers(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    wm_window_desc desc = fake_desc(1, small);
    desc.capabilities = WM_CAP_ALL & ~(uint32_t) WM_CAP_MAXIMIZE;
    wm_window *window = wm_window_map(desktop, &desc);
    int calls = world.configure_calls;
    wm_request_state(desktop, window, &(wm_state_change) {WM_STATE_MAXIMIZED, 0});
    CHECK(!wm_window_current_view(window).maximized);
    CHECK_INT_EQ(calls + 1, world.configure_calls);
    wm_desktop_destroy(desktop);
}

static void test_maximize_directions_are_absolute(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    wm_window *window = fake_map(desktop, 1, small);
    wm_request_state(desktop, window, &(wm_state_change) {WM_STATE_MAXIMIZED, 0});
    wm_state_change vertical = {WM_STATE_MAXIMIZED_VERT, WM_STATE_MAXIMIZED_HORZ};
    wm_request_state(desktop, window, &vertical);
    CHECK(!wm_window_current_view(window).maximized);
    CHECK_INT_EQ(WM_EDGE_TOP | WM_EDGE_BOTTOM, wm_window_current_view(window).tiled_edges);
    wm_desktop_destroy(desktop);
}

static void test_appearance_presents_each_window_once(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    fake_map(desktop, 1, small);
    fake_map(desktop, 2, small);
    int calls = world.window_changed_calls;
    wm_theme_metrics theme = fake_theme();
    wm_config config = fake_config();
    config.frame.show_app_icon = !config.frame.show_app_icon;
    wm_desktop_set_appearance(desktop, &theme, &config);
    CHECK_INT_EQ(calls + 2, world.window_changed_calls);
    wm_desktop_destroy(desktop);
}

static void test_workspace_request_moves_window(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    wm_window *window = fake_map(desktop, 1, small);
    wm_request_workspace(desktop, window, 2);
    CHECK_INT_EQ(2, wm_window_current_view(window).workspace);
    CHECK(!wm_window_current_view(window).visible);
    wm_desktop_destroy(desktop);
}

static void test_workspace_request_unsticks_window(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    wm_window *window = fake_map(desktop, 1, small);
    wm_request_state(desktop, window, &(wm_state_change) {WM_STATE_STICKY, 0});
    wm_request_workspace(desktop, window, 1);
    CHECK(!wm_window_current_view(window).sticky);
    CHECK_INT_EQ(1, wm_window_current_view(window).workspace);
    wm_desktop_destroy(desktop);
}

static void test_workspace_request_out_of_range_is_ignored(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    wm_window *window = fake_map(desktop, 1, small);
    wm_request_workspace(desktop, window, 99);
    CHECK_INT_EQ(0, wm_window_current_view(window).workspace);
    CHECK(wm_window_current_view(window).visible);
    wm_desktop_destroy(desktop);
}

static void test_configure_keeps_dock_where_asked(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    wm_window_desc desc = fake_desc(1, small);
    desc.type = WM_TYPE_DOCK;
    wm_window *dock = wm_window_map(desktop, &desc);
    wm_rect asked = {0, FAKE_SCREEN_HEIGHT - 5, FAKE_SCREEN_WIDTH, 30};
    wm_request_configure(desktop, dock, &asked);
    CHECK_INT_EQ(asked.y, fake_client_of(dock).y);
    wm_desktop_destroy(desktop);
}

static void test_configure_without_monitors_keeps_position(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    wm_window *window = fake_map(desktop, 1, small);
    world.output_count = 0;
    wm_rect asked = {100, 200, 400, 300};
    wm_request_configure(desktop, window, &asked);
    CHECK_INT_EQ(asked.x, fake_client_of(window).x);
    CHECK_INT_EQ(asked.y, fake_client_of(window).y);
    wm_desktop_destroy(desktop);
}

static void test_drag_move_follows_pointer(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    wm_window *window = fake_map(desktop, 1, small);
    wm_point offset = {10, 20};
    wm_request_drag_move(desktop, window, (wm_point) {500, 600}, &offset);
    CHECK_RECT_EQ(((wm_rect) {490, 580, 400, 300}), fake_client_of(window));
    CHECK_INT_EQ(10, offset.x);
    CHECK_INT_EQ(20, offset.y);
    wm_desktop_destroy(desktop);
}

static void test_drag_move_restores_maximized_window(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    wm_window *window = fake_map(desktop, 1, small);
    wm_request_state(desktop, window, &(wm_state_change) {WM_STATE_MAXIMIZED, 0});
    wm_rect maximized = fake_client_of(window);
    wm_point offset = {maximized.width / 2, 10};
    wm_request_drag_move(desktop, window, (wm_point) {900, 15}, &offset);
    CHECK(!wm_window_current_view(window).maximized);
    CHECK_INT_EQ(maximized.width / 2 * 400 / maximized.width, offset.x);
    CHECK_INT_EQ(10 * 300 / maximized.height, offset.y);
    CHECK_RECT_EQ(((wm_rect) {900 - offset.x, 15 - offset.y, 400, 300}), fake_client_of(window));
    wm_desktop_destroy(desktop);
}

static void test_drag_move_untiles_window(void)
{
    fake_world world;
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_start(&world, &config);
    wm_window *window = fake_map(desktop, 1, small);
    fake_key(desktop, WM_KEYSYM_LEFT, WM_MOD_SUPER);
    CHECK(wm_window_current_view(window).tiled_edges != 0);
    wm_point offset = {0, 0};
    wm_request_drag_move(desktop, window, (wm_point) {300, 200}, &offset);
    CHECK_INT_EQ(0, wm_window_current_view(window).tiled_edges);
    CHECK_RECT_EQ(((wm_rect) {300, 200, 400, 300}), fake_client_of(window));
    wm_desktop_destroy(desktop);
}

static void test_drag_move_keeps_scaled_offset(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    wm_window *window = fake_map(desktop, 1, small);
    wm_request_state(desktop, window, &(wm_state_change) {WM_STATE_MAXIMIZED, 0});
    wm_point offset = {fake_client_of(window).width / 2, 10};
    wm_request_drag_move(desktop, window, (wm_point) {900, 15}, &offset);
    wm_point scaled = offset;
    wm_request_drag_move(desktop, window, (wm_point) {950, 65}, &offset);
    CHECK_INT_EQ(scaled.x, offset.x);
    CHECK_INT_EQ(scaled.y, offset.y);
    CHECK_RECT_EQ(((wm_rect) {950 - scaled.x, 65 - scaled.y, 400, 300}), fake_client_of(window));
    wm_desktop_destroy(desktop);
}

static void test_drag_move_ignores_fullscreen_window(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    wm_window *window = fake_map(desktop, 1, small);
    wm_request_state(desktop, window, &(wm_state_change) {WM_STATE_FULLSCREEN, 0});
    wm_rect fullscreen = fake_client_of(window);
    wm_point offset = {10, 20};
    wm_request_drag_move(desktop, window, (wm_point) {500, 600}, &offset);
    CHECK(wm_window_current_view(window).fullscreen);
    CHECK_RECT_EQ(fullscreen, fake_client_of(window));
    wm_desktop_destroy(desktop);
}

static void test_drag_move_ignores_unmovable_window(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    wm_window_desc desc = fake_desc(1, small);
    desc.capabilities = WM_CAP_ALL & ~(uint32_t) WM_CAP_MOVE;
    wm_window *window = wm_window_map(desktop, &desc);
    wm_rect before = fake_client_of(window);
    wm_point offset = {10, 20};
    wm_request_drag_move(desktop, window, (wm_point) {500, 600}, &offset);
    CHECK_RECT_EQ(before, fake_client_of(window));
    wm_desktop_destroy(desktop);
}

static void test_drag_move_waits_for_move_session(void)
{
    fake_world world;
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_start(&world, &config);
    wm_window *window = fake_map(desktop, 1, small);
    wm_request_keyboard_move(desktop, window);
    wm_rect before = fake_client_of(window);
    wm_point offset = {10, 20};
    wm_request_drag_move(desktop, window, (wm_point) {500, 600}, &offset);
    CHECK_RECT_EQ(before, fake_client_of(window));
    fake_key(desktop, WM_KEYSYM_ESCAPE, 0);
    wm_request_drag_move(desktop, window, (wm_point) {500, 600}, &offset);
    CHECK_RECT_EQ(((wm_rect) {490, 580, 400, 300}), fake_client_of(window));
    wm_desktop_destroy(desktop);
}

static void test_dragged_window_stays_after_output_returns(void)
{
    fake_world world;
    wm_config config = fake_config();
    wm_desktop *desktop = fake_desktop_start(&world, &config);
    wm_rect second = {FAKE_SCREEN_WIDTH, 0, 1280, 1024};
    fake_world_add_output(&world, second, second);
    wm_desktop_outputs_changed(desktop);
    wm_window *window = fake_map_at(desktop, 1, (wm_rect) {2200, 200, 400, 300});
    world.output_count = 1;
    wm_desktop_outputs_changed(desktop);
    wm_point offset = {10, 20};
    wm_request_drag_move(desktop, window, (wm_point) {500, 600}, &offset);
    world.output_count = 2;
    wm_desktop_outputs_changed(desktop);
    CHECK_RECT_EQ(((wm_rect) {490, 580, 400, 300}), fake_client_of(window));
    wm_desktop_destroy(desktop);
}

static void test_drag_move_survives_empty_maximized_window(void)
{
    fake_world world;
    wm_desktop *desktop = start(&world);
    wm_window *window = fake_map(desktop, 1, small);
    world.output_count = 0;
    fake_world_add_output(&world, (wm_rect) {0, 0, FAKE_SCREEN_WIDTH, FAKE_SCREEN_HEIGHT},
                          (wm_rect) {0, 0, 0, 20});
    wm_desktop_outputs_changed(desktop);
    wm_request_state(desktop, window, &(wm_state_change) {WM_STATE_MAXIMIZED, 0});
    CHECK(wm_window_current_view(window).maximized);
    CHECK_INT_EQ(0, fake_client_of(window).width);
    wm_point offset = {10, 20};
    wm_request_drag_move(desktop, window, (wm_point) {500, 600}, &offset);
    CHECK_INT_EQ(10, offset.x);
    CHECK_INT_EQ(20, offset.y);
    CHECK(!wm_window_current_view(window).maximized);
    wm_desktop_destroy(desktop);
}

static const check_case CASES[] = {
    {"minimize_sends_no_configure", test_minimize_sends_no_configure},
    {"refused_maximize_still_answers", test_refused_maximize_still_answers},
    {"maximize_directions_are_absolute", test_maximize_directions_are_absolute},
    {"appearance_presents_each_window_once", test_appearance_presents_each_window_once},
    {"workspace_request_moves_window", test_workspace_request_moves_window},
    {"workspace_request_unsticks_window", test_workspace_request_unsticks_window},
    {"workspace_request_out_of_range_is_ignored",
     test_workspace_request_out_of_range_is_ignored},
    {"configure_keeps_dock_where_asked", test_configure_keeps_dock_where_asked},
    {"configure_without_monitors_keeps_position",
     test_configure_without_monitors_keeps_position},
    {"drag_move_follows_pointer", test_drag_move_follows_pointer},
    {"drag_move_restores_maximized_window", test_drag_move_restores_maximized_window},
    {"drag_move_untiles_window", test_drag_move_untiles_window},
    {"drag_move_keeps_scaled_offset", test_drag_move_keeps_scaled_offset},
    {"drag_move_ignores_fullscreen_window", test_drag_move_ignores_fullscreen_window},
    {"drag_move_ignores_unmovable_window", test_drag_move_ignores_unmovable_window},
    {"drag_move_waits_for_move_session", test_drag_move_waits_for_move_session},
    {"dragged_window_stays_after_output_returns", test_dragged_window_stays_after_output_returns},
    {"drag_move_survives_empty_maximized_window", test_drag_move_survives_empty_maximized_window},
};

int main(void)
{
    return check_run(CASES, sizeof(CASES) / sizeof(CASES[0]));
}
