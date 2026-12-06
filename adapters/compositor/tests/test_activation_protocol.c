#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_seat.h>

#include "activation_test_client.h"
#include "check.h"
#include "shell/activation_protocol.h"

enum {
    PUMP_ROUNDS = 4,
    TRUST_NONE = -1,
};

typedef struct fixture {
    struct wl_display *display;
    struct wl_event_loop *loop;
    struct wlr_seat *seat;
    activation_protocol *protocol;
    struct wl_client *server_client;
    activation_test_client *client;
    uint32_t input_serial;
    uint32_t other_app_serial;
    int issued_count;
    char issued_name[64];
    int trust;
} fixture;

static void require(bool ok, const char *what)
{
    if (!ok) {
        fprintf(stderr, "cannot create %s\n", what);
        abort();
    }
}

static void handle_issued(void *self, const char *name)
{
    fixture *f = self;
    f->issued_count++;
    snprintf(f->issued_name, sizeof(f->issued_name), "%s", name);
}

static void handle_activate(void *self, const activation_request *request)
{
    fixture *f = self;
    f->trust = (int) request->trust;
}

static bool handle_is_input_serial(void *self, uint32_t serial)
{
    const fixture *f = self;
    return serial == f->input_serial || serial == f->other_app_serial;
}

static void pump(fixture *f)
{
    for (int i = 0; i < PUMP_ROUNDS; i++) {
        activation_test_client_flush(f->client);
        wl_event_loop_dispatch(f->loop, 0);
        wl_display_flush_clients(f->display);
        activation_test_client_read(f->client);
    }
}

static void setup(fixture *f)
{
    memset(f, 0, sizeof(*f));
    f->trust = TRUST_NONE;
    f->display = wl_display_create();
    require(f->display != NULL, "display");
    f->loop = wl_display_get_event_loop(f->display);
    require(wlr_compositor_create(f->display, 6, NULL) != NULL, "compositor");
    f->seat = wlr_seat_create(f->display, "seat0");
    require(f->seat != NULL, "seat");
    f->protocol = activation_protocol_create(
        f->display,
        &(activation_request_handler){f, handle_issued, handle_activate, handle_is_input_serial});
    require(f->protocol != NULL, "activation protocol");
    int fds[2];
    require(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds) == 0, "socket pair");
    f->server_client = wl_client_create(f->display, fds[0]);
    require(f->server_client != NULL, "server client");
    f->client = activation_test_client_connect(fds[1]);
    require(f->client != NULL, "client");
    pump(f);
    require(activation_test_client_ready(f->client), "client globals");
    struct wlr_seat_client *seat_client = wlr_seat_client_for_wl_client(f->seat, f->server_client);
    require(seat_client != NULL, "seat client");
    f->input_serial = wlr_seat_client_next_serial(seat_client);
    f->other_app_serial = wl_display_next_serial(f->display);
}

static void teardown(fixture *f)
{
    activation_test_client_destroy(f->client);
    wl_client_destroy(f->server_client);
    activation_protocol_destroy(f->protocol);
    wlr_seat_destroy(f->seat);
    wl_display_destroy(f->display);
}

static void request(fixture *f, bool with_serial, uint32_t serial, bool lost_surface)
{
    activation_test_client_request_token(f->client, with_serial, serial, lost_surface);
    pump(f);
    CHECK(activation_test_client_token(f->client)[0] != '\0');
    activation_test_client_activate(f->client);
    pump(f);
}

static void test_token_from_input_starts_a_launch(void)
{
    fixture f;
    setup(&f);
    request(&f, true, f.input_serial, false);
    CHECK_INT_EQ(1, f.issued_count);
    CHECK(strcmp(f.issued_name, activation_test_client_token(f.client)) == 0);
    CHECK_INT_EQ(ACTIVATION_TOKEN_TRUSTED, f.trust);
    teardown(&f);
}

static void test_token_without_serial_is_not_a_launch(void)
{
    fixture f;
    setup(&f);
    request(&f, false, 0, false);
    CHECK_INT_EQ(0, f.issued_count);
    CHECK_INT_EQ(ACTIVATION_TOKEN_UNTRUSTED, f.trust);
    teardown(&f);
}

static void test_serial_that_is_not_input_is_not_a_launch(void)
{
    fixture f;
    setup(&f);
    struct wlr_seat_client *seat_client = wlr_seat_client_for_wl_client(f.seat, f.server_client);
    request(&f, true, wlr_seat_client_next_serial(seat_client), false);
    CHECK_INT_EQ(0, f.issued_count);
    CHECK_INT_EQ(ACTIVATION_TOKEN_UNTRUSTED, f.trust);
    teardown(&f);
}

static void test_input_sent_to_another_app_is_not_a_launch(void)
{
    fixture f;
    setup(&f);
    request(&f, true, f.other_app_serial, false);
    CHECK_INT_EQ(0, f.issued_count);
    CHECK_INT_EQ(ACTIVATION_TOKEN_UNTRUSTED, f.trust);
    teardown(&f);
}

static void test_closed_launcher_surface_still_starts_a_launch(void)
{
    fixture f;
    setup(&f);
    request(&f, true, f.input_serial, true);
    CHECK_INT_EQ(1, f.issued_count);
    CHECK_INT_EQ(ACTIVATION_TOKEN_UNTRUSTED, f.trust);
    teardown(&f);
}

int main(void)
{
    static const check_case cases[] = {
        {"token_from_input_starts_a_launch", test_token_from_input_starts_a_launch},
        {"token_without_serial_is_not_a_launch", test_token_without_serial_is_not_a_launch},
        {"serial_that_is_not_input_is_not_a_launch",
         test_serial_that_is_not_input_is_not_a_launch},
        {"input_sent_to_another_app_is_not_a_launch",
         test_input_sent_to_another_app_is_not_a_launch},
        {"closed_launcher_surface_still_starts_a_launch",
         test_closed_launcher_surface_still_starts_a_launch},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
