#include <string.h>

#include "check.h"
#include "xwayland/x11_bus_name.h"

static const char machine[] = "0123456789abcdef0123456789ABCDEF";

static void test_reads_machine_id_with_newline(void)
{
    char id[X11_BUS_MACHINE_ID_LENGTH + 1];
    CHECK(x11_bus_machine_id("0123456789abcdef0123456789ABCDEF\n", id));
    CHECK(strcmp(id, machine) == 0);
}

static void test_trims_whitespace_like_libdbus(void)
{
    char id[X11_BUS_MACHINE_ID_LENGTH + 1];
    CHECK(x11_bus_machine_id(" 0123456789abcdef0123456789ABCDEF \r\n", id));
    CHECK(strcmp(id, machine) == 0);
}

static void test_rejects_bad_machine_ids(void)
{
    char id[X11_BUS_MACHINE_ID_LENGTH + 1];
    CHECK(!x11_bus_machine_id(NULL, id));
    CHECK(!x11_bus_machine_id("", id));
    CHECK(!x11_bus_machine_id("0123456789abcdef", id));
    CHECK(!x11_bus_machine_id("0123456789abcdef0123456789abcdefff", id));
    CHECK(!x11_bus_machine_id("0123456789abcdef0123456789abcdeg", id));
    CHECK(!x11_bus_machine_id("0123456789abcdef0123456789abcdef\njunk", id));
}

static void test_builds_dbus_launch_selection_name(void)
{
    char name[128];
    CHECK(x11_bus_selection_name("guest", machine, name, sizeof(name)));
    CHECK(strcmp(name, "_DBUS_SESSION_BUS_SELECTION_guest_0123456789abcdef0123456789ABCDEF") ==
          0);
}

static void test_rejects_missing_parts_and_short_buffers(void)
{
    char name[16];
    CHECK(!x11_bus_selection_name("", machine, name, sizeof(name)));
    CHECK(!x11_bus_selection_name("guest", "", name, sizeof(name)));
    CHECK(!x11_bus_selection_name("guest", machine, name, sizeof(name)));
}

int main(void)
{
    const check_case cases[] = {
        {"reads_machine_id_with_newline", test_reads_machine_id_with_newline},
        {"trims_whitespace_like_libdbus", test_trims_whitespace_like_libdbus},
        {"rejects_bad_machine_ids", test_rejects_bad_machine_ids},
        {"builds_dbus_launch_selection_name", test_builds_dbus_launch_selection_name},
        {"rejects_missing_parts_and_short_buffers", test_rejects_missing_parts_and_short_buffers},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
