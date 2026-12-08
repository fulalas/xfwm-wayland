#include "input_resolve.h"

#include <glib.h>

#include "input_text.h"

enum {
    DEFAULT_REPEAT_DELAY_MS = 500,
    DEFAULT_REPEAT_RATE = 20,
    DEFAULT_CURSOR_SIZE = 24,
};

static const char default_cursor_theme[] = "default";

static void copy_text(const setting_source *source, const char *key, char *target);
static void copy_options(const setting_source *layout, const system_keymap *system,
                         char *target);
static bool replaced(const char *option, const char *prefix, const char *setting);
static void copy_system(const system_keymap *system, system_keymap_field field, char *target);

keyboard_prefs input_keyboard_prefs_from(const keyboard_sources *sources)
{
    keyboard_prefs prefs = {
        .numlock = setting_source_bool(&sources->keyboards, "Numlock", false),
    };

    prefs.repeat_delay_ms =
        setting_source_int(&sources->keyboards, "KeyRepeat/Delay", DEFAULT_REPEAT_DELAY_MS);
    prefs.repeat_rate =
        setting_source_int(&sources->keyboards, "KeyRepeat/Rate", DEFAULT_REPEAT_RATE);
    if (!setting_source_bool(&sources->keyboards, "KeyRepeat", true)) {
        prefs.repeat_rate = 0;
    }
    copy_text(&sources->layout, "XkbLayout", prefs.layout);
    if (prefs.layout[0] == '\0') {
        copy_system(sources->system, SYSTEM_KEYMAP_LAYOUT, prefs.layout);
        copy_system(sources->system, SYSTEM_KEYMAP_VARIANT, prefs.variant);
        copy_system(sources->system, SYSTEM_KEYMAP_MODEL, prefs.model);
        copy_system(sources->system, SYSTEM_KEYMAP_OPTIONS, prefs.options);
        return prefs;
    }
    copy_text(&sources->layout, "XkbVariant", prefs.variant);
    copy_text(&sources->layout, "XkbModel", prefs.model);
    if (prefs.model[0] == '\0') {
        copy_system(sources->system, SYSTEM_KEYMAP_MODEL, prefs.model);
    }
    copy_options(&sources->layout, sources->system, prefs.options);
    return prefs;
}

cursor_prefs input_cursor_prefs_from(const cursor_sources *sources)
{
    const char *theme = setting_source_lookup(&sources->xsettings, "Gtk/CursorThemeName");
    int size = setting_source_int(&sources->xsettings, "Gtk/CursorThemeSize", 0);
    cursor_prefs prefs = { .size = size };

    if (!theme || *theme == '\0') {
        theme = setting_source_lookup(&sources->environment, "XCURSOR_THEME");
    }
    if (prefs.size <= 0) {
        prefs.size = setting_source_int(&sources->environment, "XCURSOR_SIZE", 0);
    }
    if (prefs.size <= 0) {
        prefs.size = DEFAULT_CURSOR_SIZE;
    }
    g_strlcpy(prefs.theme, theme && *theme ? theme : default_cursor_theme, sizeof(prefs.theme));
    return prefs;
}

static void copy_text(const setting_source *source, const char *key, char *target)
{
    const char *text = setting_source_lookup(source, key);

    g_strlcpy(target, text ? text : "", PREFS_TEXT_MAX);
}

static void copy_options(const setting_source *layout, const system_keymap *system,
                         char *target)
{
    const char *group = setting_source_lookup(layout, "XkbOptions/Group");
    const char *compose = setting_source_lookup(layout, "XkbOptions/Compose");
    const char *system_options = system != NULL ? system->fields[SYSTEM_KEYMAP_OPTIONS] : NULL;
    char **options = g_strsplit(system_options ? system_options : "", ",", -1);
    GPtrArray *parts = g_ptr_array_new();

    for (char **option = options; *option; option++) {
        if (!replaced(*option, "grp:", group) && !replaced(*option, "compose:", compose)) {
            g_ptr_array_add(parts, *option);
        }
    }
    g_ptr_array_add(parts, (char *) (group ? group : ""));
    g_ptr_array_add(parts, (char *) (compose ? compose : ""));
    g_ptr_array_add(parts, NULL);
    input_join_options((const char *const *) parts->pdata, target, PREFS_TEXT_MAX);
    g_ptr_array_free(parts, TRUE);
    g_strfreev(options);
}

static bool replaced(const char *option, const char *prefix, const char *setting)
{
    return setting && *setting && g_str_has_prefix(option, prefix);
}

static void copy_system(const system_keymap *system, system_keymap_field field, char *target)
{
    const char *text = system != NULL ? system->fields[field] : NULL;

    g_strlcpy(target, text ? text : "", PREFS_TEXT_MAX);
}
