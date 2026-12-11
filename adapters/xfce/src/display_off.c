#include "display_off.h"

#include <string.h>

enum {
    MS_PER_MINUTE = 60000,
    LONGEST_MINUTES = 35000,
};

static const char enabled_key[] = "dpms-enabled";
static const char presentation_key[] = "presentation-mode";
static const char ac_off_key[] = "dpms-on-ac-off";
static const char battery_off_key[] = "dpms-on-battery-off";

const char display_off_prefix[] = "/xfce4-power-manager/";

uint32_t display_off_ms_from(const setting_source *settings, bool battery)
{
    if (!setting_source_bool(settings, enabled_key, true) ||
        setting_source_bool(settings, presentation_key, false)) {
        return 0;
    }
    int minutes = battery ? setting_source_int(settings, battery_off_key, 10)
                          : setting_source_int(settings, ac_off_key, 15);
    if (minutes <= 0) {
        return 0;
    }
    return (uint32_t) (minutes < LONGEST_MINUTES ? minutes : LONGEST_MINUTES) * MS_PER_MINUTE;
}

bool display_off_key(const char *key)
{
    return strcmp(key, enabled_key) == 0 || strcmp(key, presentation_key) == 0 ||
           strcmp(key, ac_off_key) == 0 || strcmp(key, battery_off_key) == 0;
}
