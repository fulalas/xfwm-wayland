#include <glib.h>
#include <string.h>

#include "check.h"
#include "pick.h"

static int left;
static int right;

static const screencast_output outputs[] = {
    { &left, "DP-1" },
    { &right, "HDMI-A-1" },
};
static const size_t output_count = sizeof(outputs) / sizeof(outputs[0]);

static void test_picks_output_of_focused_window(void)
{
    const screencast_window windows[] = {
        { false, { &right, &left }, 2 },
        { true, { &right }, 1 },
    };

    CHECK(strcmp(screencast_pick(outputs, output_count, windows, 2), "HDMI-A-1") == 0);
}

static void test_picks_first_output_of_spanning_window(void)
{
    const screencast_window windows[] = { { true, { &right, &left }, 2 } };

    CHECK(strcmp(screencast_pick(outputs, output_count, windows, 1), "HDMI-A-1") == 0);
}

static void test_falls_back_to_first_output_without_focus(void)
{
    const screencast_window windows[] = { { false, { &right }, 1 } };

    CHECK(strcmp(screencast_pick(outputs, output_count, windows, 1), "DP-1") == 0);
    CHECK(strcmp(screencast_pick(outputs, output_count, NULL, 0), "DP-1") == 0);
}

static void test_falls_back_when_window_output_is_unknown(void)
{
    const screencast_window windows[] = { { true, { &output_count }, 1 } };

    CHECK(strcmp(screencast_pick(outputs, output_count, windows, 1), "DP-1") == 0);
}

static void test_skips_outputs_without_name(void)
{
    const screencast_output unnamed[] = { { &left, NULL }, { &right, "HDMI-A-1" } };
    const screencast_window windows[] = { { true, { &left }, 1 } };

    CHECK(strcmp(screencast_pick(unnamed, 2, windows, 1), "HDMI-A-1") == 0);
}

static void test_picks_nothing_without_outputs(void)
{
    CHECK(screencast_pick(NULL, 0, NULL, 0) == NULL);
}

static void test_portal_config_runs_chooser(void)
{
    GKeyFile *conf = g_key_file_new();
    char *type;
    char *cmd;

    CHECK(g_key_file_load_from_file(conf, PORTAL_CONFIG, G_KEY_FILE_NONE, NULL));
    type = g_key_file_get_string(conf, "screencast", "chooser_type", NULL);
    cmd = g_key_file_get_string(conf, "screencast", "chooser_cmd", NULL);
    CHECK(g_strcmp0(type, "simple") == 0);
    CHECK(g_strcmp0(cmd, CHOOSER_PATH) == 0);
    g_free(type);
    g_free(cmd);
    g_key_file_free(conf);
}

int main(void)
{
    static const check_case cases[] = {
        { "picks_output_of_focused_window", test_picks_output_of_focused_window },
        { "picks_first_output_of_spanning_window", test_picks_first_output_of_spanning_window },
        { "falls_back_to_first_output_without_focus",
          test_falls_back_to_first_output_without_focus },
        { "falls_back_when_window_output_is_unknown",
          test_falls_back_when_window_output_is_unknown },
        { "skips_outputs_without_name", test_skips_outputs_without_name },
        { "picks_nothing_without_outputs", test_picks_nothing_without_outputs },
        { "portal_config_runs_chooser", test_portal_config_runs_chooser },
    };

    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
