#include <glib.h>
#include <glib/gstdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include "check.h"
#include "session_bus.h"

#define BASE_ARGS "args:--session --nofork --print-address=1"
#define RUNTIME_ARGS BASE_ARGS " --address=unix:runtime=yes;unix:tmpdir=/tmp"

typedef struct bus_dir {
    gchar *dir;
    gchar *path;
    gchar *daemon;
    gchar *old_path_env;
} bus_dir;

static bus_dir bus_dir_new(void)
{
    bus_dir bus = {.dir = g_dir_make_tmp("session-bus-XXXXXX", NULL)};
    gchar *path_env;

    CHECK(bus.dir != NULL);
    bus.path = g_build_filename(bus.dir, "bus", NULL);
    bus.daemon = g_build_filename(bus.dir, "dbus-daemon", NULL);
    CHECK(g_file_set_contents(bus.daemon, "#!/bin/sh\necho \"args:$*\"\nexec sleep 30\n", -1,
                              NULL));
    CHECK(g_chmod(bus.daemon, 0700) == 0);
    bus.old_path_env = g_strdup(g_getenv("PATH"));
    path_env = g_strconcat(bus.dir, ":", bus.old_path_env, NULL);
    g_setenv("PATH", path_env, TRUE);
    g_free(path_env);
    g_unsetenv("DBUS_SESSION_BUS_ADDRESS");
    g_setenv("XDG_RUNTIME_DIR", bus.dir, TRUE);
    return bus;
}

static int bus_dir_listen(const bus_dir *bus)
{
    struct sockaddr_un addr = {.sun_family = AF_UNIX};
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);

    CHECK(strlen(bus->path) < sizeof(addr.sun_path));
    strcpy(addr.sun_path, bus->path);
    CHECK(fd >= 0);
    CHECK(bind(fd, (struct sockaddr *) &addr, sizeof(addr)) == 0);
    CHECK(listen(fd, 4) == 0);
    return fd;
}

static void bus_dir_free(bus_dir *bus)
{
    g_unlink(bus->daemon);
    g_unlink(bus->path);
    g_rmdir(bus->dir);
    g_setenv("PATH", bus->old_path_env, TRUE);
    g_unsetenv("DBUS_SESSION_BUS_ADDRESS");
    g_unsetenv("XDG_RUNTIME_DIR");
    g_free(bus->old_path_env);
    g_free(bus->daemon);
    g_free(bus->path);
    g_free(bus->dir);
}

static void expect_bus(const char *args)
{
    GPid pid = app_session_bus_start();

    CHECK(pid > 0);
    CHECK(g_strcmp0(g_getenv("DBUS_SESSION_BUS_ADDRESS"), args) == 0);
    app_session_bus_stop(pid);
    CHECK(waitpid(pid, NULL, 0) == pid);
}

static void test_keeps_existing_address(void)
{
    bus_dir bus = bus_dir_new();

    g_setenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/elsewhere", TRUE);
    CHECK(app_session_bus_start() == 0);
    CHECK(g_strcmp0(g_getenv("DBUS_SESSION_BUS_ADDRESS"), "unix:path=/elsewhere") == 0);
    bus_dir_free(&bus);
}

static void test_private_bus_without_runtime_dir(void)
{
    bus_dir bus = bus_dir_new();

    g_unsetenv("XDG_RUNTIME_DIR");
    expect_bus(BASE_ARGS);
    bus_dir_free(&bus);
}

static void test_first_session_takes_runtime_path_over_dead_socket(void)
{
    bus_dir bus = bus_dir_new();

    close(bus_dir_listen(&bus));
    expect_bus(RUNTIME_ARGS);
    bus_dir_free(&bus);
}

static void test_second_session_gets_own_bus(void)
{
    bus_dir bus = bus_dir_new();
    int fd = bus_dir_listen(&bus);

    expect_bus(BASE_ARGS);
    close(fd);
    bus_dir_free(&bus);
}

int main(void)
{
    const check_case cases[] = {
        {"keeps_existing_address", test_keeps_existing_address},
        {"private_bus_without_runtime_dir", test_private_bus_without_runtime_dir},
        {"first_session_takes_runtime_path_over_dead_socket",
         test_first_session_takes_runtime_path_over_dead_socket},
        {"second_session_gets_own_bus", test_second_session_gets_own_bus},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
