#include <stdlib.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_power_management_v1.h>

#include "input/idle.h"
#include "util/listener.h"
#include "output.h"
#include "output_power.h"
#include "output_setting.h"

struct output_power {
    compositor *server;
    struct wl_listener set_mode;
};

static void handle_set_mode(struct wl_listener *listener, void *data);

output_power *output_power_create(compositor *server)
{
    output_power *p = calloc(1, sizeof(*p));
    if (p == NULL) {
        return NULL;
    }
    p->server = server;
    listener_connect(&p->set_mode, &server->globals.output_power->events.set_mode,
                     handle_set_mode);
    return p;
}

void output_power_destroy(output_power *p)
{
    listener_disconnect(&p->set_mode);
    free(p);
}

static void handle_set_mode(struct wl_listener *listener, void *data)
{
    output_power *p = wl_container_of(listener, p, set_mode);
    const struct wlr_output_power_v1_set_mode_event *event = data;
    output *o = output_from_wlr(event->output);
    if (o == NULL) {
        return;
    }
    output_power_set(p->server, o, event->mode == ZWLR_OUTPUT_POWER_V1_MODE_ON);
    if (event->mode == ZWLR_OUTPUT_POWER_V1_MODE_ON) {
        idle_activity(p->server->idle);
    }
}

void output_power_set(compositor *server, output *o, bool on)
{
    if (!output_is_active(o) || output_wlr(o)->enabled == on) {
        return;
    }
    output_commit_enabled(o, on);
    outputs_announce_change(server->outputs);
}
