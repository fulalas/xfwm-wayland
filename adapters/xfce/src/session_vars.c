#include "session_vars.h"

#include <glib.h>

const session_variable session_vars_defaults[] = {
    { "XDG_CURRENT_DESKTOP", "XFCE" },
    { "XDG_SESSION_DESKTOP", "xfce" },
    { "DESKTOP_SESSION", "xfce" },
    { "XDG_MENU_PREFIX", "xfce-" },
    { "QT_QPA_PLATFORM", "wayland;xcb" },
    { "MOZ_GTK_TITLEBAR_DECORATION", "none" },
    { NULL, NULL },
};

static const char *const display_names[] = {
    "WAYLAND_DISPLAY",
    "DISPLAY",
    "XDG_SESSION_TYPE",
    "XDG_CONFIG_DIRS",
    "XDG_DATA_DIRS",
    NULL,
};

static const char systemd_option[] = "--systemd";

static void add_if_set(GPtrArray *argv, const session_lookup *lookup, const char *name);

char **session_vars_activation_argv(const char *tool, const session_lookup *lookup)
{
    GPtrArray *argv = g_ptr_array_new();

    g_ptr_array_add(argv, g_strdup(tool));
    g_ptr_array_add(argv, g_strdup(systemd_option));
    for (size_t i = 0; display_names[i]; i++) {
        add_if_set(argv, lookup, display_names[i]);
    }
    for (size_t i = 0; session_vars_defaults[i].name; i++) {
        add_if_set(argv, lookup, session_vars_defaults[i].name);
    }
    g_ptr_array_add(argv, NULL);
    return (char **) g_ptr_array_free(argv, FALSE);
}

static void add_if_set(GPtrArray *argv, const session_lookup *lookup, const char *name)
{
    const char *value = lookup->get(lookup->self, name);

    if (value && *value) {
        g_ptr_array_add(argv, g_strdup(name));
    }
}
