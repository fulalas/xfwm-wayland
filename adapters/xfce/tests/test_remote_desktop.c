#include "remote_desktop_calls.h"

#include <string.h>

#include "check.h"

static const char session[] = "/org/freedesktop/portal/desktop/session/1_1/a";

static GVariant *no_options(void)
{
    return g_variant_new_array(G_VARIANT_TYPE("{sv}"), NULL, 0);
}

static GVariant *stream_list(void)
{
    GVariantBuilder streams;
    GVariantBuilder first;
    GVariantBuilder second;

    g_variant_builder_init(&first, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&first, "{sv}", "mapping_id", g_variant_new_string("DP-1"));
    g_variant_builder_init(&second, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&second, "{sv}", "mapping_id", g_variant_new_string("HDMI-A-1"));
    g_variant_builder_init(&streams, G_VARIANT_TYPE("a(ua{sv})"));
    g_variant_builder_add(&streams, "(ua{sv})", 41, &first);
    g_variant_builder_add(&streams, "(ua{sv})", 57, &second);
    return g_variant_ref_sink(g_variant_builder_end(&streams));
}

static bool convert(const char *method, GVariant *parameters, uint32_t devices,
                    GVariant *streams, remote_input_event *event)
{
    GVariant *owned = g_variant_ref_sink(parameters);
    bool converted = remote_desktop_event(method, owned, devices, streams, event);

    g_variant_unref(owned);
    return converted;
}

static uint32_t devices_of(GVariant *options)
{
    GVariant *owned = g_variant_ref_sink(options);
    uint32_t devices = remote_desktop_devices(owned);

    g_variant_unref(owned);
    return devices;
}

static void test_devices_default_to_all(void)
{
    GVariantBuilder options;

    CHECK_INT_EQ(REMOTE_DEVICES_AVAILABLE, remote_desktop_devices(NULL));
    CHECK_INT_EQ(REMOTE_DEVICES_AVAILABLE, devices_of(no_options()));
    g_variant_builder_init(&options, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&options, "{sv}", "types", g_variant_new_uint32(2 | 4));
    CHECK_INT_EQ(REMOTE_DEVICE_POINTER, devices_of(g_variant_builder_end(&options)));
}

static void test_motion_and_buttons(void)
{
    remote_input_event event;

    CHECK(convert("NotifyPointerMotion", g_variant_new("(o@a{sv}dd)", session, no_options(), 3.5,
                                                       -2.0),
                  REMOTE_DEVICES_AVAILABLE, NULL, &event));
    CHECK_INT_EQ(REMOTE_INPUT_MOTION, event.kind);
    CHECK_DOUBLE_NEAR(3.5, event.x, 1e-9);
    CHECK_DOUBLE_NEAR(-2.0, event.y, 1e-9);
    CHECK(convert("NotifyPointerButton", g_variant_new("(o@a{sv}iu)", session, no_options(), 272,
                                                       1),
                  REMOTE_DEVICES_AVAILABLE, NULL, &event));
    CHECK_INT_EQ(REMOTE_INPUT_BUTTON, event.kind);
    CHECK_INT_EQ(272, event.code);
    CHECK(event.pressed);
    CHECK(!convert("NotifyPointerButton",
                   g_variant_new("(o@a{sv}iu)", session, no_options(), -1, 1),
                   REMOTE_DEVICES_AVAILABLE, NULL, &event));
}

static void test_absolute_motion_finds_stream_output(void)
{
    GVariant *streams = stream_list();
    remote_input_event event;

    CHECK(convert("NotifyPointerMotionAbsolute",
                  g_variant_new("(o@a{sv}udd)", session, no_options(), 57, 10.0, 20.0),
                  REMOTE_DEVICES_AVAILABLE, streams, &event));
    CHECK_INT_EQ(REMOTE_INPUT_MOTION_ABSOLUTE, event.kind);
    CHECK(strcmp(event.output, "HDMI-A-1") == 0);
    CHECK_DOUBLE_NEAR(10.0, event.x, 1e-9);
    CHECK(!convert("NotifyPointerMotionAbsolute",
                   g_variant_new("(o@a{sv}udd)", session, no_options(), 99, 1.0, 1.0),
                   REMOTE_DEVICES_AVAILABLE, streams, &event));
    CHECK(!convert("NotifyPointerMotionAbsolute",
                   g_variant_new("(o@a{sv}udd)", session, no_options(), 41, 1.0, 1.0),
                   REMOTE_DEVICES_AVAILABLE, NULL, &event));
    g_variant_unref(streams);
}

static void test_scrolling(void)
{
    GVariantBuilder options;
    remote_input_event event;

    g_variant_builder_init(&options, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&options, "{sv}", "finish", g_variant_new_boolean(TRUE));
    CHECK(convert("NotifyPointerAxis",
                  g_variant_new("(oa{sv}dd)", session, &options, 0.0, 0.0),
                  REMOTE_DEVICES_AVAILABLE, NULL, &event));
    CHECK_INT_EQ(REMOTE_INPUT_AXIS, event.kind);
    CHECK(event.finish);
    CHECK(convert("NotifyPointerAxis", g_variant_new("(o@a{sv}dd)", session, no_options(), 0.0,
                                                     4.0),
                  REMOTE_DEVICES_AVAILABLE, NULL, &event));
    CHECK(!event.finish);
    CHECK_DOUBLE_NEAR(4.0, event.y, 1e-9);
    CHECK(convert("NotifyPointerAxisDiscrete",
                  g_variant_new("(o@a{sv}ui)", session, no_options(), 1, -2),
                  REMOTE_DEVICES_AVAILABLE, NULL, &event));
    CHECK_INT_EQ(REMOTE_INPUT_AXIS_DISCRETE, event.kind);
    CHECK_INT_EQ(REMOTE_AXIS_HORIZONTAL, event.code);
    CHECK_INT_EQ(-2, event.steps);
    CHECK(!convert("NotifyPointerAxisDiscrete",
                   g_variant_new("(o@a{sv}ui)", session, no_options(), 2, 1),
                   REMOTE_DEVICES_AVAILABLE, NULL, &event));
}

static void test_keys(void)
{
    remote_input_event event;

    CHECK(convert("NotifyKeyboardKeycode",
                  g_variant_new("(o@a{sv}iu)", session, no_options(), 30, 1),
                  REMOTE_DEVICES_AVAILABLE, NULL, &event));
    CHECK_INT_EQ(REMOTE_INPUT_KEYCODE, event.kind);
    CHECK_INT_EQ(30, event.code);
    CHECK(event.pressed);
    CHECK(convert("NotifyKeyboardKeysym",
                  g_variant_new("(o@a{sv}iu)", session, no_options(), 0x41, 0),
                  REMOTE_DEVICES_AVAILABLE, NULL, &event));
    CHECK_INT_EQ(REMOTE_INPUT_KEYSYM, event.kind);
    CHECK_INT_EQ(0x41, event.code);
    CHECK(!event.pressed);
}

static void test_devices_not_granted_are_ignored(void)
{
    remote_input_event event;

    CHECK(!convert("NotifyKeyboardKeycode",
                   g_variant_new("(o@a{sv}iu)", session, no_options(), 30, 1),
                   REMOTE_DEVICE_POINTER, NULL, &event));
    CHECK(!convert("NotifyPointerMotion",
                   g_variant_new("(o@a{sv}dd)", session, no_options(), 1.0, 1.0),
                   REMOTE_DEVICE_KEYBOARD, NULL, &event));
    CHECK(!convert("NotifyTouchDown",
                   g_variant_new("(o@a{sv}uudd)", session, no_options(), 41, 0, 1.0, 1.0),
                   REMOTE_DEVICES_AVAILABLE, NULL, &event));
}

static void test_start_results(void)
{
    GVariant *streams = stream_list();
    GVariant *results = g_variant_ref_sink(remote_desktop_start_results(streams, 3));
    guint32 devices = 0;
    GVariant *copied = remote_desktop_streams(results);

    CHECK(g_variant_lookup(results, "devices", "u", &devices));
    CHECK_INT_EQ(3, devices);
    CHECK(copied != NULL && g_variant_equal(copied, streams));
    g_variant_unref(copied);
    g_variant_unref(results);
    results = g_variant_ref_sink(remote_desktop_start_results(NULL, 1));
    CHECK(remote_desktop_streams(results) == NULL);
    CHECK(remote_desktop_streams(NULL) == NULL);
    g_variant_unref(results);
    g_variant_unref(streams);
}

int main(void)
{
    static const check_case cases[] = {
        {"devices_default_to_all", test_devices_default_to_all},
        {"motion_and_buttons", test_motion_and_buttons},
        {"absolute_motion_finds_stream_output", test_absolute_motion_finds_stream_output},
        {"scrolling", test_scrolling},
        {"keys", test_keys},
        {"devices_not_granted_are_ignored", test_devices_not_granted_are_ignored},
        {"start_results", test_start_results},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
