#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_foreign_toplevel_management_v1.h>

#include "check.h"
#include "geometry_test_client.h"
#include "toplevel/foreign_toplevel_private.h"
#include "toplevel/window_geometry.h"

enum {
    PUMP_ROUNDS = 4,
    TIMER_WAIT_MS = 300,
    HELD_FRAME_DEADLINE_MS = 50,
};

struct view {
    wm_window_view state;
    uint32_t place;
    pid_t pid;
};

typedef struct fixture {
    struct wl_display *display;
    struct wl_event_loop *loop;
    compositor *server;
    struct wlr_foreign_toplevel_manager_v1 *wlr_manager;
    foreign_toplevels toplevels;
    toplevel_entry entry;
    view view;
    struct wl_client *server_client;
    geometry_test_client *client;
} fixture;

const wm_window_view *view_state(const view *v)
{
    return &v->state;
}

uint32_t view_stack_place(const view *v)
{
    return v->place;
}

pid_t view_pid(const view *v)
{
    return v->pid;
}

static void require(bool ok, const char *what)
{
    if (!ok) {
        fprintf(stderr, "cannot create %s\n", what);
        abort();
    }
}

static void pump(fixture *f)
{
    for (int i = 0; i < PUMP_ROUNDS; i++) {
        geometry_test_client_flush(f->client);
        wl_event_loop_dispatch(f->loop, 0);
        wl_display_flush_clients(f->display);
        geometry_test_client_read(f->client);
    }
}

static void wait_ms(fixture *f, int ms)
{
    wl_event_loop_dispatch(f->loop, ms);
    pump(f);
}

static void wait_for_timer(fixture *f)
{
    wait_ms(f, TIMER_WAIT_MS);
}

static void setup_version(fixture *f, uint32_t version)
{
    memset(f, 0, sizeof(*f));
    f->display = wl_display_create();
    require(f->display != NULL, "display");
    f->loop = wl_display_get_event_loop(f->display);
    f->server = calloc(1, sizeof(*f->server));
    require(f->server != NULL, "server");
    f->server->display = f->display;
    f->server->loop = f->loop;
    f->wlr_manager = wlr_foreign_toplevel_manager_v1_create(f->display);
    require(f->wlr_manager != NULL, "wlr toplevel manager");
    f->toplevels.server = f->server;
    wl_list_init(&f->toplevels.entries);
    f->toplevels.geometry = window_geometries_create(f->server, &f->toplevels);
    require(f->toplevels.geometry != NULL, "geometry global");
    int fds[2];
    require(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds) == 0, "socket pair");
    f->server_client = wl_client_create(f->display, fds[0]);
    require(f->server_client != NULL, "server client");
    f->client = geometry_test_client_connect(fds[1], version);
    require(f->client != NULL, "client");
    pump(f);
    require(geometry_test_client_ready(f->client), "client globals");
    f->view.state.frame = (wm_rect){10, 20, 300, 200};
    f->view.place = UINT32_MAX;
    f->entry.owner = &f->toplevels;
    f->entry.view = &f->view;
    wl_list_init(&f->entry.xfce_handles);
    wl_list_init(&f->entry.geometry_handles);
    wl_list_insert(&f->toplevels.entries, &f->entry.link);
    f->entry.wlr = wlr_foreign_toplevel_handle_v1_create(f->wlr_manager);
    require(f->entry.wlr != NULL, "toplevel handle");
    f->entry.wlr->data = &f->entry;
    pump(f);
    require(geometry_test_client_has_toplevel(f->client), "client toplevel");
}

static void setup(fixture *f)
{
    setup_version(f, 2);
}

static void close_toplevel(fixture *f)
{
    window_geometries_detach(&f->entry);
    wlr_foreign_toplevel_handle_v1_destroy(f->entry.wlr);
    f->entry.wlr = NULL;
    pump(f);
}

static void teardown(fixture *f)
{
    geometry_test_client_destroy(f->client);
    wl_client_destroy(f->server_client);
    if (f->entry.wlr != NULL) {
        window_geometries_detach(&f->entry);
        wlr_foreign_toplevel_handle_v1_destroy(f->entry.wlr);
    }
    window_geometries_destroy(f->toplevels.geometry);
    wl_display_destroy(f->display);
    free(f->server);
}

static void set_place(fixture *f, uint32_t place)
{
    f->view.place = place;
}

static void restack(fixture *f)
{
    window_geometries_publish(&f->entry);
    pump(f);
}

static void move_to(fixture *f, int x, int y)
{
    f->view.state.frame.x = x;
    f->view.state.frame.y = y;
    window_geometries_publish(&f->entry);
    pump(f);
}

static void follow(fixture *f)
{
    geometry_test_client_follow(f->client);
    pump(f);
}

static const geometry_test_events *events(const fixture *f)
{
    return geometry_test_client_events(f->client);
}

static void test_follow_sends_frame_and_place(void)
{
    fixture f;
    setup(&f);
    set_place(&f, 3);
    follow(&f);
    CHECK_INT_EQ(1, events(&f)->geometry_count);
    CHECK_INT_EQ(10, events(&f)->x);
    CHECK_INT_EQ(20, events(&f)->y);
    CHECK_INT_EQ(300, (int) events(&f)->width);
    CHECK_INT_EQ(200, (int) events(&f)->height);
    CHECK_INT_EQ(1, events(&f)->stacking_count);
    CHECK_INT_EQ(3, (int) events(&f)->place);
    teardown(&f);
}

static void test_unknown_place_is_sent_once_known(void)
{
    fixture f;
    setup(&f);
    follow(&f);
    CHECK_INT_EQ(0, events(&f)->stacking_count);
    set_place(&f, 1);
    restack(&f);
    CHECK_INT_EQ(1, events(&f)->stacking_count);
    CHECK_INT_EQ(1, (int) events(&f)->place);
    teardown(&f);
}

static void test_place_change_is_sent_once(void)
{
    fixture f;
    setup(&f);
    set_place(&f, 0);
    follow(&f);
    set_place(&f, 2);
    restack(&f);
    restack(&f);
    CHECK_INT_EQ(2, events(&f)->stacking_count);
    CHECK_INT_EQ(2, (int) events(&f)->place);
    teardown(&f);
}

static void test_first_move_is_sent_at_once(void)
{
    fixture f;
    setup(&f);
    follow(&f);
    move_to(&f, 50, 60);
    CHECK_INT_EQ(2, events(&f)->geometry_count);
    CHECK_INT_EQ(50, events(&f)->x);
    CHECK_INT_EQ(60, events(&f)->y);
    teardown(&f);
}

static void test_burst_sends_last_frame_later(void)
{
    fixture f;
    setup(&f);
    follow(&f);
    move_to(&f, 50, 60);
    move_to(&f, 51, 61);
    move_to(&f, 52, 62);
    CHECK_INT_EQ(2, events(&f)->geometry_count);
    wait_ms(&f, HELD_FRAME_DEADLINE_MS);
    CHECK_INT_EQ(3, events(&f)->geometry_count);
    CHECK_INT_EQ(52, events(&f)->x);
    CHECK_INT_EQ(62, events(&f)->y);
    teardown(&f);
}

static void test_long_drag_sends_each_held_frame(void)
{
    fixture f;
    setup(&f);
    follow(&f);
    move_to(&f, 50, 60);
    move_to(&f, 51, 61);
    wait_for_timer(&f);
    CHECK_INT_EQ(3, events(&f)->geometry_count);
    move_to(&f, 52, 62);
    CHECK_INT_EQ(3, events(&f)->geometry_count);
    wait_for_timer(&f);
    CHECK_INT_EQ(4, events(&f)->geometry_count);
    CHECK_INT_EQ(52, events(&f)->x);
    wait_for_timer(&f);
    move_to(&f, 53, 63);
    CHECK_INT_EQ(5, events(&f)->geometry_count);
    teardown(&f);
}

static void test_moves_after_quiet_time_are_sent_at_once(void)
{
    fixture f;
    setup(&f);
    follow(&f);
    move_to(&f, 50, 60);
    wait_for_timer(&f);
    move_to(&f, 70, 80);
    CHECK_INT_EQ(3, events(&f)->geometry_count);
    CHECK_INT_EQ(70, events(&f)->x);
    teardown(&f);
}

static void test_unchanged_frame_sends_nothing(void)
{
    fixture f;
    setup(&f);
    set_place(&f, 0);
    follow(&f);
    window_geometries_publish(&f.entry);
    restack(&f);
    wait_for_timer(&f);
    CHECK_INT_EQ(1, events(&f)->geometry_count);
    CHECK_INT_EQ(1, events(&f)->stacking_count);
    teardown(&f);
}

static void test_closed_toplevel_stops_events(void)
{
    fixture f;
    setup(&f);
    follow(&f);
    close_toplevel(&f);
    f.view.state.frame.x = 99;
    set_place(&f, 4);
    window_geometries_publish(&f.entry);
    restack(&f);
    wait_for_timer(&f);
    CHECK_INT_EQ(1, events(&f)->geometry_count);
    CHECK_INT_EQ(0, events(&f)->stacking_count);
    teardown(&f);
}

static void test_follow_after_close_gets_no_events(void)
{
    fixture f;
    setup(&f);
    set_place(&f, 0);
    close_toplevel(&f);
    follow(&f);
    CHECK_INT_EQ(0, events(&f)->geometry_count);
    CHECK_INT_EQ(0, events(&f)->stacking_count);
    teardown(&f);
}

static void test_destroyed_object_is_forgotten(void)
{
    fixture f;
    setup(&f);
    follow(&f);
    geometry_test_client_unfollow(f.client);
    pump(&f);
    CHECK(wl_list_empty(&f.entry.geometry_handles));
    move_to(&f, 5, 5);
    CHECK_INT_EQ(1, events(&f)->geometry_count);
    teardown(&f);
}

static void test_follow_sends_process_first(void)
{
    fixture f;
    setup(&f);
    f.view.pid = 4321;
    follow(&f);
    CHECK_INT_EQ(1, events(&f)->process_count);
    CHECK_INT_EQ(4321, (int) events(&f)->pid);
    CHECK(events(&f)->process_first);
    move_to(&f, 50, 60);
    restack(&f);
    CHECK_INT_EQ(1, events(&f)->process_count);
    teardown(&f);
}

static void test_unknown_process_is_not_sent(void)
{
    fixture f;
    setup(&f);
    follow(&f);
    CHECK_INT_EQ(0, events(&f)->process_count);
    CHECK_INT_EQ(1, events(&f)->geometry_count);
    teardown(&f);
}

static void test_version_1_client_gets_no_process(void)
{
    fixture f;
    setup_version(&f, 1);
    f.view.pid = 4321;
    follow(&f);
    CHECK_INT_EQ(0, events(&f)->process_count);
    CHECK_INT_EQ(1, events(&f)->geometry_count);
    teardown(&f);
}

int main(void)
{
    static const check_case cases[] = {
        {"follow_sends_frame_and_place", test_follow_sends_frame_and_place},
        {"unknown_place_is_sent_once_known", test_unknown_place_is_sent_once_known},
        {"place_change_is_sent_once", test_place_change_is_sent_once},
        {"first_move_is_sent_at_once", test_first_move_is_sent_at_once},
        {"burst_sends_last_frame_later", test_burst_sends_last_frame_later},
        {"long_drag_sends_each_held_frame", test_long_drag_sends_each_held_frame},
        {"moves_after_quiet_time_are_sent_at_once", test_moves_after_quiet_time_are_sent_at_once},
        {"unchanged_frame_sends_nothing", test_unchanged_frame_sends_nothing},
        {"closed_toplevel_stops_events", test_closed_toplevel_stops_events},
        {"follow_after_close_gets_no_events", test_follow_after_close_gets_no_events},
        {"destroyed_object_is_forgotten", test_destroyed_object_is_forgotten},
        {"follow_sends_process_first", test_follow_sends_process_first},
        {"unknown_process_is_not_sent", test_unknown_process_is_not_sent},
        {"version_1_client_gets_no_process", test_version_1_client_gets_no_process},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
