#include <string.h>

#include "app_id_trim.h"
#include "check.h"

static bool trims_to(const char *app_id, const char *expected)
{
    char name[64];

    strcpy(name, app_id);
    return app_id_trim(name) && strcmp(name, expected) == 0;
}

static void test_drops_last_dash_part(void)
{
    CHECK(trims_to("thunderbird-default", "thunderbird"));
    CHECK(trims_to("firefox-default-release", "firefox-default"));
}

static void test_drops_last_underscore_part(void)
{
    CHECK(trims_to("betterbird_work", "betterbird"));
    CHECK(trims_to("my-app_profile", "my-app"));
    CHECK(trims_to("my_app-profile", "my_app"));
}

static void test_keeps_names_without_separator(void)
{
    char plain[] = "thunderbird";
    char leading[] = "-default";

    CHECK(!app_id_trim(plain));
    CHECK(!app_id_trim(leading));
}

int main(void)
{
    const check_case cases[] = {
        {"drops_last_dash_part", test_drops_last_dash_part},
        {"drops_last_underscore_part", test_drops_last_underscore_part},
        {"keeps_names_without_separator", test_keeps_names_without_separator},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
