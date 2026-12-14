#include <errno.h>
#include <glib.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include "session_bus.h"

static bool runtime_bus_free(void);
static bool socket_free(const char *path);
static GPid spawn_bus(const char *listen_arg);
static void die_with_parent(gpointer data);
static bool export_address(int output_fd);

GPid app_session_bus_start(void)
{
    const char *current = g_getenv("DBUS_SESSION_BUS_ADDRESS");

    if (current && *current) {
        return 0;
    }
    return spawn_bus(runtime_bus_free() ? "--address=unix:runtime=yes;unix:tmpdir=/tmp" : NULL);
}

void app_session_bus_stop(GPid bus)
{
    if (bus > 0) {
        kill(bus, SIGTERM);
        g_spawn_close_pid(bus);
    }
}

static bool runtime_bus_free(void)
{
    const char *runtime = g_getenv("XDG_RUNTIME_DIR");

    if (!runtime || !*runtime) {
        return false;
    }

    gchar *path = g_build_filename(runtime, "bus", NULL);
    bool unused = socket_free(path);

    g_free(path);
    return unused;
}

static bool socket_free(const char *path)
{
    struct sockaddr_un addr = {.sun_family = AF_UNIX};

    if (strlen(path) >= sizeof(addr.sun_path)) {
        return false;
    }
    strcpy(addr.sun_path, path);

    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);

    if (fd < 0) {
        return false;
    }

    bool unused = connect(fd, (struct sockaddr *) &addr, sizeof(addr)) != 0 &&
                (errno == ECONNREFUSED || errno == ENOENT);

    close(fd);
    return unused;
}

static GPid spawn_bus(const char *listen_arg)
{
    char *argv[] = {"dbus-daemon", "--session", "--nofork", "--print-address=1",
                    (char *) listen_arg, NULL};
    pid_t parent = getpid();
    GError *error = NULL;
    GPid pid = 0;
    int output_fd = -1;

    if (!g_spawn_async_with_pipes(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD,
                                  die_with_parent, &parent, &pid, NULL, &output_fd, NULL, &error)) {
        g_warning("Cannot start a D-Bus session bus: %s", error->message);
        g_error_free(error);
        return 0;
    }
    if (!export_address(output_fd)) {
        g_warning("The D-Bus session bus did not report its address");
        kill(pid, SIGKILL);
        waitpid(pid, NULL, 0);
        return 0;
    }
    return pid;
}

static void die_with_parent(gpointer parent)
{
    prctl(PR_SET_PDEATHSIG, SIGTERM);
    if (getppid() != *(pid_t *) parent) {
        _exit(1);
    }
}

static bool export_address(int output_fd)
{
    char line[512] = "";
    FILE *output = fdopen(output_fd, "r");
    bool read_ok = output && fgets(line, sizeof(line), output) != NULL;

    if (output) {
        fclose(output);
    }
    g_strchomp(line);
    if (!read_ok || line[0] == '\0') {
        return false;
    }
    g_setenv("DBUS_SESSION_BUS_ADDRESS", line, TRUE);
    return true;
}
