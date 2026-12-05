#include "display_off.h"

#include <glib.h>
#include <string.h>

enum {
    MS_PER_MINUTE = 60000,
    LONGEST_MINUTES = 35000,
};

typedef struct display_times {
    const char *sleep_key;
    int sleep_minutes;
    const char *off_key;
    int off_minutes;
} display_times;

static const display_times ac_times = { "dpms-on-ac-sleep", 10, "dpms-on-ac-off", 15 };
static const display_times battery_times = { "dpms-on-battery-sleep", 5, "dpms-on-battery-off",
                                             10 };

const char display_off_prefix[] = "/xfce4-power-manager/";

static int earliest(int sleep_minutes, int off_minutes);

uint32_t display_off_ms_from(const setting_source *settings, bool battery)
{
    const display_times *times = battery ? &battery_times : &ac_times;
    if (!setting_source_bool(settings, "dpms-enabled", true) ||
        setting_source_bool(settings, "presentation-mode", false)) {
        return 0;
    }
    int sleep_minutes = setting_source_int(settings, times->sleep_key, times->sleep_minutes);
    int off_minutes = setting_source_int(settings, times->off_key, times->off_minutes);
    int minutes = earliest(sleep_minutes, off_minutes);
    return (uint32_t) (minutes < LONGEST_MINUTES ? minutes : LONGEST_MINUTES) * MS_PER_MINUTE;
}

bool display_off_key(const char *key)
{
    return g_str_has_prefix(key, "dpms") || strcmp(key, "presentation-mode") == 0;
}

static int earliest(int sleep_minutes, int off_minutes)
{
    if (sleep_minutes <= 0) {
        return off_minutes > 0 ? off_minutes : 0;
    }
    if (off_minutes <= 0) {
        return sleep_minutes;
    }
    return sleep_minutes < off_minutes ? sleep_minutes : off_minutes;
}
