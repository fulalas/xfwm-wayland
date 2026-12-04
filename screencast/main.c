#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-client.h>

#include "pick.h"
#include "wlr-foreign-toplevel-management-unstable-v1-client-protocol.h"

enum {
    OUTPUT_NAME_VERSION = 4,
    TOPLEVEL_VERSION = 3,
    MAX_OUTPUTS = 32,
    MAX_WINDOWS = 512,
};

typedef struct state {
    struct zwlr_foreign_toplevel_manager_v1 *manager;
    screencast_output outputs[MAX_OUTPUTS];
    size_t output_count;
    screencast_window windows[MAX_WINDOWS];
    size_t window_count;
} state;

static void on_global(void *data, struct wl_registry *registry, uint32_t name,
                      const char *interface, uint32_t version);
static void on_output_name(void *data, struct wl_output *output, const char *name);
static void on_toplevel(void *data, struct zwlr_foreign_toplevel_manager_v1 *manager,
                        struct zwlr_foreign_toplevel_handle_v1 *toplevel);
static void on_output_enter(void *data, struct zwlr_foreign_toplevel_handle_v1 *toplevel,
                            struct wl_output *output);
static void on_output_leave(void *data, struct zwlr_foreign_toplevel_handle_v1 *toplevel,
                            struct wl_output *output);
static void on_state(void *data, struct zwlr_foreign_toplevel_handle_v1 *toplevel,
                     struct wl_array *states);
static void bind_output(state *state, struct wl_registry *registry, uint32_t name);
static void ignore(void);

static const struct wl_registry_listener registry_listener = {
    .global = on_global,
    .global_remove = (void *) ignore,
};

static const struct wl_output_listener output_listener = {
    .geometry = (void *) ignore,
    .mode = (void *) ignore,
    .done = (void *) ignore,
    .scale = (void *) ignore,
    .name = on_output_name,
    .description = (void *) ignore,
};

static const struct zwlr_foreign_toplevel_manager_v1_listener manager_listener = {
    .toplevel = on_toplevel,
    .finished = (void *) ignore,
};

static const struct zwlr_foreign_toplevel_handle_v1_listener toplevel_listener = {
    .title = (void *) ignore,
    .app_id = (void *) ignore,
    .output_enter = on_output_enter,
    .output_leave = on_output_leave,
    .state = on_state,
    .done = (void *) ignore,
    .closed = (void *) ignore,
    .parent = (void *) ignore,
};

int main(void)
{
    static state state;
    struct wl_display *display = wl_display_connect(NULL);
    const char *name;

    if (!display) {
        return EXIT_FAILURE;
    }
    wl_registry_add_listener(wl_display_get_registry(display), &registry_listener, &state);
    if (wl_display_roundtrip(display) < 0 || wl_display_roundtrip(display) < 0) {
        return EXIT_FAILURE;
    }
    name = screencast_pick(state.outputs, state.output_count, state.windows, state.window_count);
    if (name) {
        printf("Monitor: %s\n", name);
    }
    wl_display_disconnect(display);
    return name ? EXIT_SUCCESS : EXIT_FAILURE;
}

static void on_global(void *data, struct wl_registry *registry, uint32_t name,
                      const char *interface, uint32_t version)
{
    state *state = data;

    if (strcmp(interface, wl_output_interface.name) == 0 && version >= OUTPUT_NAME_VERSION) {
        bind_output(state, registry, name);
    } else if (strcmp(interface, zwlr_foreign_toplevel_manager_v1_interface.name) == 0 &&
               version >= TOPLEVEL_VERSION && !state->manager) {
        state->manager = wl_registry_bind(registry, name, &zwlr_foreign_toplevel_manager_v1_interface,
                                          TOPLEVEL_VERSION);
        zwlr_foreign_toplevel_manager_v1_add_listener(state->manager, &manager_listener, state);
    }
}

static void bind_output(state *state, struct wl_registry *registry, uint32_t name)
{
    screencast_output *entry;
    struct wl_output *output;

    if (state->output_count == MAX_OUTPUTS) {
        return;
    }
    output = wl_registry_bind(registry, name, &wl_output_interface, OUTPUT_NAME_VERSION);
    entry = &state->outputs[state->output_count++];
    entry->id = output;
    wl_output_add_listener(output, &output_listener, entry);
}

static void on_output_name(void *data, struct wl_output *output, const char *name)
{
    screencast_output *entry = data;

    (void) output;
    entry->name = strdup(name);
}

static void on_toplevel(void *data, struct zwlr_foreign_toplevel_manager_v1 *manager,
                        struct zwlr_foreign_toplevel_handle_v1 *toplevel)
{
    state *state = data;

    (void) manager;
    if (state->window_count == MAX_WINDOWS) {
        return;
    }
    zwlr_foreign_toplevel_handle_v1_add_listener(toplevel, &toplevel_listener,
                                                 &state->windows[state->window_count++]);
}

static void on_output_enter(void *data, struct zwlr_foreign_toplevel_handle_v1 *toplevel,
                            struct wl_output *output)
{
    screencast_window *window = data;

    (void) toplevel;
    if (window->output_count < SCREENCAST_WINDOW_OUTPUTS) {
        window->outputs[window->output_count++] = output;
    }
}

static void on_output_leave(void *data, struct zwlr_foreign_toplevel_handle_v1 *toplevel,
                            struct wl_output *output)
{
    screencast_window *window = data;

    (void) toplevel;
    for (size_t i = 0; i < window->output_count; i++) {
        if (window->outputs[i] == output) {
            window->outputs[i] = window->outputs[--window->output_count];
            return;
        }
    }
}

static void on_state(void *data, struct zwlr_foreign_toplevel_handle_v1 *toplevel,
                     struct wl_array *states)
{
    screencast_window *window = data;
    uint32_t *entry;

    (void) toplevel;
    window->focused = false;
    wl_array_for_each(entry, states) {
        if (*entry == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_ACTIVATED) {
            window->focused = true;
        }
    }
}

static void ignore(void)
{
}
