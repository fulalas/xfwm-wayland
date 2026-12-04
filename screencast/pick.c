#include "pick.h"

static const char *name_of(const screencast_output *outputs, size_t output_count, const void *id);
static const char *focused_output(const screencast_output *outputs, size_t output_count,
                                  const screencast_window *window);

const char *screencast_pick(const screencast_output *outputs, size_t output_count,
                            const screencast_window *windows, size_t window_count)
{
    for (size_t i = 0; i < window_count; i++) {
        const char *name = focused_output(outputs, output_count, &windows[i]);
        if (name) {
            return name;
        }
    }
    for (size_t i = 0; i < output_count; i++) {
        if (outputs[i].name) {
            return outputs[i].name;
        }
    }
    return NULL;
}

static const char *focused_output(const screencast_output *outputs, size_t output_count,
                                  const screencast_window *window)
{
    if (!window->focused) {
        return NULL;
    }
    for (size_t i = 0; i < window->output_count; i++) {
        const char *name = name_of(outputs, output_count, window->outputs[i]);
        if (name) {
            return name;
        }
    }
    return NULL;
}

static const char *name_of(const screencast_output *outputs, size_t output_count, const void *id)
{
    for (size_t i = 0; i < output_count; i++) {
        if (outputs[i].id == id) {
            return outputs[i].name;
        }
    }
    return NULL;
}
