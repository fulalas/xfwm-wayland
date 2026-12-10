#include "remote_desktop_portal.h"

#include <sys/socket.h>

#include "check.h"
#include "portal_session.h"

static const char object_path[] = "/org/freedesktop/portal/desktop";
static const char backend_xml[] =
    "<node>"
    "  <interface name='org.freedesktop.impl.portal.ScreenCast'>"
    "    <method name='CreateSession'>"
    "      <arg type='o' name='handle' direction='in'/>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='s' name='app_id' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='u' name='response' direction='out'/>"
    "      <arg type='a{sv}' name='results' direction='out'/>"
    "    </method>"
    "  </interface>"
    "</node>";

enum {
    RESPONSE_CANCELLED = 1,
};

typedef struct fixture {
    GDBusConnection *portal_side;
    GDBusConnection *client_side;
    GDBusNodeInfo *backend;
    guint backend_id;
    remote_desktop_portal *portal;
} fixture;

typedef struct call_result {
    GVariant *reply;
    GError *error;
    gint left;
} call_result;

static gint connecting;
static gint call_left;
static gint backend_left;
static bool backend_answers;
static GDBusMethodInvocation *held_call;

static void on_active(void *self, bool active)
{
    (void) self;
    (void) active;
}

static void on_input(void *self, const remote_input_event *event)
{
    (void) self;
    (void) event;
}

static void answer_cancelled(GDBusMethodInvocation *invocation)
{
    g_dbus_method_invocation_return_value(
        invocation, g_variant_new("(u@a{sv})", RESPONSE_CANCELLED, portal_empty_vardict()));
}

static void on_backend_call(GDBusConnection *connection, const char *sender, const char *path,
                            const char *interface, const char *method, GVariant *parameters,
                            GDBusMethodInvocation *invocation, gpointer data)
{
    (void) connection;
    (void) sender;
    (void) path;
    (void) interface;
    (void) method;
    (void) parameters;
    (void) data;
    if (backend_answers) {
        answer_cancelled(invocation);
    } else {
        held_call = invocation;
    }
    g_atomic_int_set(&backend_left, 0);
}

static void on_call_freed(gpointer data, GObject *message)
{
    (void) data;
    (void) message;
    g_atomic_int_set(&call_left, 0);
    g_main_context_wakeup(NULL);
}

static GDBusMessage *watch_portal_call(GDBusConnection *connection, GDBusMessage *message,
                                       gboolean incoming, gpointer data)
{
    (void) connection;
    (void) data;
    if (incoming && g_dbus_message_get_message_type(message) == G_DBUS_MESSAGE_TYPE_METHOD_CALL
        && g_strcmp0(g_dbus_message_get_interface(message),
                     "org.freedesktop.impl.portal.RemoteDesktop")
               == 0) {
        g_object_weak_ref(G_OBJECT(message), on_call_freed, NULL);
    }
    return message;
}

static gboolean on_timeout(gpointer data)
{
    *(bool *) data = true;
    return G_SOURCE_REMOVE;
}

static bool wait_for(gint *left)
{
    bool expired = false;
    guint timer = g_timeout_add_seconds(2, on_timeout, &expired);

    while (g_atomic_int_get(left) != 0 && !expired) {
        g_main_context_iteration(NULL, TRUE);
    }
    if (!expired) {
        g_source_remove(timer);
    }
    return g_atomic_int_get(left) == 0;
}

static void on_connected(GObject *source, GAsyncResult *result, gpointer data)
{
    (void) source;
    GDBusConnection **slot = data;
    *slot = g_dbus_connection_new_finish(result, NULL);
    g_atomic_int_add(&connecting, -1);
}

static void connection_on(int fd, GDBusConnectionFlags flags, const char *guid,
                          GDBusConnection **slot)
{
    GSocket *socket = g_socket_new_from_fd(fd, NULL);
    GSocketConnection *stream = g_socket_connection_factory_create_connection(socket);

    g_dbus_connection_new(G_IO_STREAM(stream), guid, flags, NULL, NULL, on_connected, slot);
    g_object_unref(stream);
    g_object_unref(socket);
}

static bool connect_pair(fixture *f)
{
    int fds[2];

    if (socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0) {
        return false;
    }
    char *guid = g_dbus_generate_guid();
    g_atomic_int_set(&connecting, 2);
    connection_on(fds[0],
                  G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_SERVER
                      | G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_ALLOW_ANONYMOUS,
                  guid, &f->portal_side);
    connection_on(fds[1], G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT, NULL, &f->client_side);
    g_free(guid);
    return wait_for(&connecting) && f->portal_side != NULL && f->client_side != NULL;
}

static bool open_fixture(fixture *f)
{
    static const GDBusInterfaceVTable backend_vtable = {on_backend_call, NULL, NULL, {0}};
    remote_desktop_listener listener = {NULL, on_active, on_input};
    bool opened = connect_pair(f);

    if (opened) {
        f->backend = g_dbus_node_info_new_for_xml(backend_xml, NULL);
        f->backend_id = g_dbus_connection_register_object(f->client_side, object_path,
                                                          f->backend->interfaces[0],
                                                          &backend_vtable, NULL, NULL, NULL);
        f->portal = remote_desktop_portal_create(&listener);
        g_dbus_connection_add_filter(f->portal_side, watch_portal_call, NULL, NULL);
        remote_desktop_portal_attach(f->portal, f->portal_side);
        opened = f->backend_id != 0;
    }
    CHECK(opened);
    return opened;
}

static void close_fixture(fixture *f)
{
    remote_desktop_portal_destroy(f->portal);
    if (f->backend_id != 0) {
        g_dbus_connection_unregister_object(f->client_side, f->backend_id);
    }
    if (f->backend != NULL) {
        g_dbus_node_info_unref(f->backend);
    }
    if (f->client_side != NULL) {
        g_dbus_connection_close_sync(f->client_side, NULL, NULL);
        g_object_unref(f->client_side);
    }
    g_clear_object(&f->portal_side);
}

static void on_replied(GObject *source, GAsyncResult *result, gpointer data)
{
    call_result *call = data;
    call->reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), result, &call->error);
    g_atomic_int_set(&call->left, 0);
}

static void create_session(fixture *f, call_result *call)
{
    g_dbus_connection_call(
        f->client_side, NULL, object_path, "org.freedesktop.impl.portal.RemoteDesktop",
        "CreateSession",
        g_variant_new("(oos@a{sv})", "/org/freedesktop/portal/desktop/request/1_1/a",
                      "/org/freedesktop/portal/desktop/session/1_1/a", "app",
                      portal_empty_vardict()),
        G_VARIANT_TYPE("(ua{sv})"), G_DBUS_CALL_FLAGS_NONE, -1, NULL, on_replied, call);
}

static void clear_result(call_result *call)
{
    if (call->reply != NULL) {
        g_variant_unref(call->reply);
    }
    g_clear_error(&call->error);
}

static void test_forwarded_call_is_freed(void)
{
    fixture f = {0};
    call_result call = {NULL, NULL, 1};

    backend_answers = true;
    g_atomic_int_set(&call_left, 1);
    if (open_fixture(&f)) {
        create_session(&f, &call);
        CHECK(wait_for(&call.left));
        CHECK(call.reply != NULL);
        if (call.reply != NULL) {
            guint32 response = 0;
            g_variant_get(call.reply, "(u@a{sv})", &response, NULL);
            CHECK_INT_EQ(RESPONSE_CANCELLED, response);
        }
        CHECK(wait_for(&call_left));
    }
    clear_result(&call);
    close_fixture(&f);
}

static void test_closing_portal_answers_pending_call(void)
{
    fixture f = {0};
    call_result call = {NULL, NULL, 1};

    backend_answers = false;
    held_call = NULL;
    g_atomic_int_set(&backend_left, 1);
    g_atomic_int_set(&call_left, 1);
    if (open_fixture(&f)) {
        create_session(&f, &call);
        CHECK(wait_for(&backend_left));
        remote_desktop_portal_destroy(f.portal);
        f.portal = NULL;
        CHECK(wait_for(&call.left));
        CHECK(call.error != NULL);
        CHECK(wait_for(&call_left));
    }
    if (held_call != NULL) {
        answer_cancelled(held_call);
    }
    clear_result(&call);
    close_fixture(&f);
}

int main(void)
{
    static const check_case cases[] = {
        {"forwarded_call_is_freed", test_forwarded_call_is_freed},
        {"closing_portal_answers_pending_call", test_closing_portal_answers_pending_call},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
