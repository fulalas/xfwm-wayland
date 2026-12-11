#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_compositor.h>

#include "check.h"
#include "shell/view.h"
#include "toplevel/window_menu.h"
#include "window_menu_test_client.h"

enum {
    PUMP_ROUNDS = 4,
    TEST_PID = 4242,
    SERVICE_LIMIT = 255,
    PATH_LIMIT = 1024,
    HUGE_TEXT = 2030,
};

struct wm_window {
    int unused;
};

struct view {
    struct wlr_surface *surface;
    wm_window *window;
    wm_window_view state;
    pid_t pid;
};

typedef struct fixture {
    struct wl_display *display;
    struct wl_event_loop *loop;
    compositor *server;
    window_menus *menus;
    struct wl_client *server_client;
    window_menu_test_client *client;
    struct wm_window window;
    view view;
} fixture;

wm_window *view_window(const view *v)
{
    return v->window;
}

struct wlr_surface *view_surface(const view *v)
{
    return v->surface;
}

pid_t view_pid(const view *v)
{
    return v->pid;
}

const wm_window_view *view_state(const view *v)
{
    return &v->state;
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
        window_menu_test_client_flush(f->client);
        wl_event_loop_dispatch(f->loop, 0);
        wl_display_flush_clients(f->display);
        window_menu_test_client_read(f->client);
    }
}

static void setup(fixture *f)
{
    memset(f, 0, sizeof(*f));
    f->display = wl_display_create();
    require(f->display != NULL, "display");
    f->loop = wl_display_get_event_loop(f->display);
    require(wlr_compositor_create(f->display, 6, NULL) != NULL, "compositor");
    f->server = calloc(1, sizeof(*f->server));
    require(f->server != NULL, "server");
    f->server->display = f->display;
    f->server->loop = f->loop;
    wl_signal_init(&f->server->view_events.changed);
    wl_signal_init(&f->server->view_events.unmapped);
    f->menus = window_menus_create(f->server);
    require(f->menus != NULL, "window menus");
    int fds[2];
    require(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds) == 0, "socket pair");
    f->server_client = wl_client_create(f->display, fds[0]);
    require(f->server_client != NULL, "server client");
    f->client = window_menu_test_client_connect(fds[1]);
    require(f->client != NULL, "client");
    pump(f);
    require(window_menu_test_client_ready(f->client), "client globals");
    uint32_t id = window_menu_test_client_create_surface(f->client);
    pump(f);
    struct wl_resource *surface = wl_client_get_object(f->server_client, id);
    require(surface != NULL, "surface");
    f->view.surface = wlr_surface_from_resource(surface);
    f->view.window = &f->window;
    f->view.pid = TEST_PID;
    f->view.state.title = "Editor";
    f->view.state.app_id = "org.example.editor";
}

static void teardown(fixture *f)
{
    window_menu_test_client_destroy(f->client);
    wl_client_destroy(f->server_client);
    window_menus_destroy(f->menus);
    free(f->server);
    wl_display_destroy(f->display);
}

static void view_changed(fixture *f)
{
    wl_signal_emit(&f->server->view_events.changed, &f->view);
    pump(f);
}

static void focus(fixture *f)
{
    f->view.state.activated = true;
    view_changed(f);
}

static void attach(fixture *f, const char *service, const char *path)
{
    window_menu_test_client_attach_menu(f->client, service, path);
    pump(f);
}

static const window_menu_test_event *last(const fixture *f)
{
    return window_menu_test_client_last_event(f->client);
}

static char *repeat(char first, char rest, size_t length)
{
    char *text = malloc(length + 1);
    require(text != NULL, "text");
    memset(text, rest, length);
    text[0] = first;
    text[length] = '\0';
    return text;
}

static void test_bind_without_focus_sends_unfocused(void)
{
    fixture f;
    setup(&f);
    CHECK_INT_EQ(1, window_menu_test_client_event_count(f.client));
    CHECK(!last(&f)->focused);
    teardown(&f);
}

static void test_focused_window_menu_reaches_panel(void)
{
    fixture f;
    setup(&f);
    attach(&f, ":1.42", "/MenuBar/1");
    focus(&f);
    CHECK(last(&f)->focused);
    CHECK(strcmp(last(&f)->app_id, "org.example.editor") == 0);
    CHECK(strcmp(last(&f)->title, "Editor") == 0);
    CHECK_INT_EQ(TEST_PID, (int) last(&f)->pid);
    CHECK(strcmp(last(&f)->service, ":1.42") == 0);
    CHECK(strcmp(last(&f)->path, "/MenuBar/1") == 0);
    CHECK_INT_EQ(0, (int) last(&f)->x11_window);
    teardown(&f);
}

static void test_window_without_menu_sends_null_address(void)
{
    fixture f;
    setup(&f);
    focus(&f);
    CHECK(last(&f)->focused);
    CHECK(!last(&f)->has_service);
    CHECK(!last(&f)->has_path);
    teardown(&f);
}

static void test_menu_set_after_focus_is_sent(void)
{
    fixture f;
    setup(&f);
    focus(&f);
    attach(&f, ":1.42", "/MenuBar/1");
    CHECK(strcmp(last(&f)->service, ":1.42") == 0);
    teardown(&f);
}

static void test_invalid_path_is_dropped(void)
{
    fixture f;
    setup(&f);
    attach(&f, ":1.42", "MenuBar");
    focus(&f);
    CHECK(!last(&f)->has_service);
    CHECK(!last(&f)->has_path);
    teardown(&f);
}

static void test_service_at_limit_is_kept(void)
{
    fixture f;
    setup(&f);
    char *service = repeat('a', 'b', SERVICE_LIMIT);
    attach(&f, service, "/MenuBar/1");
    focus(&f);
    CHECK(strcmp(last(&f)->service, service) == 0);
    free(service);
    teardown(&f);
}

static void test_service_over_limit_is_dropped(void)
{
    fixture f;
    setup(&f);
    char *service = repeat('a', 'b', SERVICE_LIMIT + 1);
    attach(&f, service, "/MenuBar/1");
    focus(&f);
    CHECK(!last(&f)->has_service);
    CHECK(!last(&f)->has_path);
    free(service);
    teardown(&f);
}

static void test_path_at_limit_is_kept(void)
{
    fixture f;
    setup(&f);
    char *path = repeat('/', 'm', PATH_LIMIT);
    attach(&f, ":1.42", path);
    focus(&f);
    CHECK(strcmp(last(&f)->path, path) == 0);
    free(path);
    teardown(&f);
}

static void test_path_over_limit_is_dropped(void)
{
    fixture f;
    setup(&f);
    char *path = repeat('/', 'm', PATH_LIMIT + 1);
    attach(&f, ":1.42", path);
    focus(&f);
    CHECK(!last(&f)->has_service);
    CHECK(!last(&f)->has_path);
    free(path);
    teardown(&f);
}

static void test_huge_address_keeps_panel_connected(void)
{
    fixture f;
    setup(&f);
    char *service = repeat('a', 'b', HUGE_TEXT);
    char *path = repeat('/', 'm', HUGE_TEXT);
    attach(&f, service, path);
    focus(&f);
    CHECK(last(&f)->focused);
    CHECK(!last(&f)->has_service);
    free(service);
    free(path);
    teardown(&f);
}

static void test_title_change_is_sent(void)
{
    fixture f;
    setup(&f);
    focus(&f);
    int before = window_menu_test_client_event_count(f.client);
    f.view.state.title = "Editor - notes.txt";
    view_changed(&f);
    CHECK_INT_EQ(before + 1, window_menu_test_client_event_count(f.client));
    CHECK(strcmp(last(&f)->title, "Editor - notes.txt") == 0);
    teardown(&f);
}

static void test_app_id_change_is_sent(void)
{
    fixture f;
    setup(&f);
    focus(&f);
    f.view.state.app_id = "org.example.viewer";
    view_changed(&f);
    CHECK(strcmp(last(&f)->app_id, "org.example.viewer") == 0);
    teardown(&f);
}

static void test_unchanged_names_send_nothing(void)
{
    fixture f;
    setup(&f);
    focus(&f);
    int before = window_menu_test_client_event_count(f.client);
    view_changed(&f);
    CHECK_INT_EQ(before, window_menu_test_client_event_count(f.client));
    teardown(&f);
}

static void test_newer_menu_on_same_surface_wins(void)
{
    fixture f;
    setup(&f);
    attach(&f, ":1.42", "/MenuBar/1");
    attach(&f, ":1.43", "/MenuBar/2");
    focus(&f);
    CHECK(strcmp(last(&f)->service, ":1.43") == 0);
    CHECK(strcmp(last(&f)->path, "/MenuBar/2") == 0);
    teardown(&f);
}

static void test_released_menu_clears_address(void)
{
    fixture f;
    setup(&f);
    attach(&f, ":1.42", "/MenuBar/1");
    focus(&f);
    window_menu_test_client_release_menu(f.client);
    pump(&f);
    CHECK(last(&f)->focused);
    CHECK(!last(&f)->has_service);
    teardown(&f);
}

static void test_deactivated_window_sends_unfocused(void)
{
    fixture f;
    setup(&f);
    focus(&f);
    f.view.state.activated = false;
    view_changed(&f);
    CHECK(!last(&f)->focused);
    teardown(&f);
}

static void test_unmapped_focused_window_sends_unfocused(void)
{
    fixture f;
    setup(&f);
    focus(&f);
    wl_signal_emit(&f.server->view_events.unmapped, &f.view);
    pump(&f);
    CHECK(!last(&f)->focused);
    teardown(&f);
}

static void test_window_focused_while_mapping_is_sent(void)
{
    fixture f;
    setup(&f);
    f.view.window = NULL;
    focus(&f);
    CHECK(last(&f)->focused);
    CHECK(strcmp(last(&f)->app_id, "org.example.editor") == 0);
    teardown(&f);
}

int main(void)
{
    static const check_case cases[] = {
        {"bind_without_focus_sends_unfocused", test_bind_without_focus_sends_unfocused},
        {"focused_window_menu_reaches_panel", test_focused_window_menu_reaches_panel},
        {"window_without_menu_sends_null_address", test_window_without_menu_sends_null_address},
        {"menu_set_after_focus_is_sent", test_menu_set_after_focus_is_sent},
        {"invalid_path_is_dropped", test_invalid_path_is_dropped},
        {"service_at_limit_is_kept", test_service_at_limit_is_kept},
        {"service_over_limit_is_dropped", test_service_over_limit_is_dropped},
        {"path_at_limit_is_kept", test_path_at_limit_is_kept},
        {"path_over_limit_is_dropped", test_path_over_limit_is_dropped},
        {"huge_address_keeps_panel_connected", test_huge_address_keeps_panel_connected},
        {"title_change_is_sent", test_title_change_is_sent},
        {"app_id_change_is_sent", test_app_id_change_is_sent},
        {"unchanged_names_send_nothing", test_unchanged_names_send_nothing},
        {"newer_menu_on_same_surface_wins", test_newer_menu_on_same_surface_wins},
        {"released_menu_clears_address", test_released_menu_clears_address},
        {"deactivated_window_sends_unfocused", test_deactivated_window_sends_unfocused},
        {"unmapped_focused_window_sends_unfocused", test_unmapped_focused_window_sends_unfocused},
        {"window_focused_while_mapping_is_sent", test_window_focused_while_mapping_is_sent},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
