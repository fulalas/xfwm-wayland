#include "remote_desktop_calls.h"

typedef bool (*event_reader)(GVariant *parameters, remote_input_event *event);

typedef struct notify_method {
    const char *name;
    uint32_t device;
    remote_input_kind kind;
    event_reader read;
} notify_method;

static bool read_motion(GVariant *parameters, remote_input_event *event);
static bool read_absolute(GVariant *parameters, remote_input_event *event);
static bool read_axis(GVariant *parameters, remote_input_event *event);
static bool read_steps(GVariant *parameters, remote_input_event *event);
static bool read_code_state(GVariant *parameters, remote_input_event *event);
static const char *stream_output(GVariant *streams, uint32_t node);

static const notify_method methods[] = {
    { "NotifyPointerMotion", REMOTE_DEVICE_POINTER, REMOTE_INPUT_MOTION, read_motion },
    { "NotifyPointerMotionAbsolute", REMOTE_DEVICE_POINTER, REMOTE_INPUT_MOTION_ABSOLUTE,
      read_absolute },
    { "NotifyPointerButton", REMOTE_DEVICE_POINTER, REMOTE_INPUT_BUTTON, read_code_state },
    { "NotifyPointerAxis", REMOTE_DEVICE_POINTER, REMOTE_INPUT_AXIS, read_axis },
    { "NotifyPointerAxisDiscrete", REMOTE_DEVICE_POINTER, REMOTE_INPUT_AXIS_DISCRETE,
      read_steps },
    { "NotifyKeyboardKeycode", REMOTE_DEVICE_KEYBOARD, REMOTE_INPUT_KEYCODE, read_code_state },
    { "NotifyKeyboardKeysym", REMOTE_DEVICE_KEYBOARD, REMOTE_INPUT_KEYSYM, read_code_state },
};

uint32_t remote_desktop_devices(GVariant *options)
{
    guint32 types = REMOTE_DEVICES_AVAILABLE;

    if (options != NULL) {
        g_variant_lookup(options, "types", "u", &types);
    }
    return types & REMOTE_DEVICES_AVAILABLE;
}

GVariant *remote_desktop_streams(GVariant *results)
{
    return results ? g_variant_lookup_value(results, "streams", G_VARIANT_TYPE("a(ua{sv})"))
                   : NULL;
}

GVariant *remote_desktop_start_results(GVariant *streams, uint32_t devices)
{
    GVariantBuilder results;

    g_variant_builder_init(&results, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&results, "{sv}", "devices", g_variant_new_uint32(devices));
    if (streams != NULL) {
        g_variant_builder_add(&results, "{sv}", "streams", streams);
    }
    return g_variant_builder_end(&results);
}

bool remote_desktop_event(const char *method, GVariant *parameters, uint32_t devices,
                          GVariant *streams, remote_input_event *event)
{
    for (size_t i = 0; i < G_N_ELEMENTS(methods); i++) {
        if (g_strcmp0(method, methods[i].name) != 0) {
            continue;
        }
        *event = (remote_input_event) { .kind = methods[i].kind };
        if (!(devices & methods[i].device) || !methods[i].read(parameters, event)) {
            return false;
        }
        if (event->kind == REMOTE_INPUT_MOTION_ABSOLUTE) {
            event->output = stream_output(streams, event->code);
            return event->output != NULL;
        }
        return true;
    }
    return false;
}

static bool read_motion(GVariant *parameters, remote_input_event *event)
{
    g_variant_get(parameters, "(&oa{sv}dd)", NULL, NULL, &event->x, &event->y);
    return true;
}

static bool read_absolute(GVariant *parameters, remote_input_event *event)
{
    g_variant_get(parameters, "(&oa{sv}udd)", NULL, NULL, &event->code, &event->x, &event->y);
    return true;
}

static bool read_axis(GVariant *parameters, remote_input_event *event)
{
    GVariant *options = NULL;
    gboolean finish = FALSE;

    g_variant_get(parameters, "(&o@a{sv}dd)", NULL, &options, &event->x, &event->y);
    g_variant_lookup(options, "finish", "b", &finish);
    g_variant_unref(options);
    event->finish = finish;
    return true;
}

static bool read_steps(GVariant *parameters, remote_input_event *event)
{
    static const remote_input_axis axes[] = { REMOTE_AXIS_VERTICAL, REMOTE_AXIS_HORIZONTAL };
    guint32 axis = 0;

    g_variant_get(parameters, "(&oa{sv}ui)", NULL, NULL, &axis, &event->steps);
    if (axis >= G_N_ELEMENTS(axes)) {
        return false;
    }
    event->code = axes[axis];
    return true;
}

static bool read_code_state(GVariant *parameters, remote_input_event *event)
{
    gint32 code = 0;
    guint32 state = 0;

    g_variant_get(parameters, "(&oa{sv}iu)", NULL, NULL, &code, &state);
    event->code = (uint32_t) code;
    event->pressed = state != 0;
    return code > 0;
}

static const char *stream_output(GVariant *streams, uint32_t node)
{
    gsize count = streams ? g_variant_n_children(streams) : 0;

    for (gsize i = 0; i < count; i++) {
        guint32 id = 0;
        GVariant *properties = NULL;
        const char *name = NULL;
        g_variant_get_child(streams, i, "(u@a{sv})", &id, &properties);
        if (id != node) {
            g_variant_unref(properties);
            continue;
        }
        g_variant_lookup(properties, "mapping_id", "&s", &name);
        g_variant_unref(properties);
        return name;
    }
    return NULL;
}
