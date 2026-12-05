#include "session_delegate.h"

#include <gio/gio.h>

#include "session_manager.h"

static const char delegate_interface[] = "org.xfce.Session.ManagerDelegate";

enum {
    ANSWER_TIMEOUT_MS = 800,
};

struct session_delegate {
    GHashTable *clients;
    bool refused;
};

typedef struct delegate_client {
    session_delegate *delegate;
    session_client_request request;
    GDBusConnection *bus;
    char *handle;
    guint answer_timer;
    bool answered;
    bool detached;
    session_client_end end;
} delegate_client;

static void on_register_bus(GObject *source, GAsyncResult *result, gpointer data);
static void on_registered(GObject *source, GAsyncResult *result, gpointer data);
static gboolean on_answer_timeout(gpointer data);
static bool registration_dropped(delegate_client *client, GError *error);
static void answer(delegate_client *client, session_client_status status,
                   session_client_reason reason);
static const char *reason_name(session_client_reason reason);
static session_client_reason reason_of(const char *text);
static session_client_status status_of(const char *text);
static void report_error(session_delegate *delegate, GError *error);
static void client_detach(delegate_client *client, session_client_end end);
static void client_drop(delegate_client *client);
static void send_end_notice(const delegate_client *client);

session_delegate *session_delegate_create(void)
{
    session_delegate *delegate = g_new0(session_delegate, 1);

    delegate->clients = g_hash_table_new(g_direct_hash, g_direct_equal);
    return delegate;
}

void session_delegate_destroy(session_delegate *delegate)
{
    GHashTableIter iter;
    gpointer client;

    if (!delegate) {
        return;
    }
    g_hash_table_iter_init(&iter, delegate->clients);
    while (g_hash_table_iter_next(&iter, NULL, &client)) {
        client_detach(client, SESSION_CLIENT_FORGOTTEN);
    }
    g_hash_table_destroy(delegate->clients);
    g_free(delegate);
}

void session_delegate_register(session_delegate *delegate, const session_client_request *request)
{
    if (!delegate || delegate->refused) {
        request->done(request->context, SESSION_CLIENT_UNMANAGED, request->reason);
        return;
    }
    delegate_client *client = g_new0(delegate_client, 1);

    client->delegate = delegate;
    client->request = *request;
    client->request.id = g_strdup(request->id);
    g_hash_table_insert(delegate->clients, request->context, client);
    client->answer_timer = g_timeout_add(ANSWER_TIMEOUT_MS, on_answer_timeout, client);
    g_bus_get(G_BUS_TYPE_SESSION, NULL, on_register_bus, client);
}

void session_delegate_release(session_delegate *delegate, void *context, session_client_end end)
{
    gpointer client = NULL;

    if (delegate && g_hash_table_steal_extended(delegate->clients, context, NULL, &client)) {
        client_detach(client, end);
    }
}

static void on_register_bus(GObject *source, GAsyncResult *result, gpointer data)
{
    delegate_client *client = data;
    GError *error = NULL;

    (void) source;
    client->bus = g_bus_get_finish(result, &error);
    if (registration_dropped(client, error)) {
        return;
    }
    if (client->detached) {
        client_drop(client);
        return;
    }
    g_dbus_connection_call(client->bus, session_manager_name, session_manager_path,
                           delegate_interface, "RegisterClient",
                           g_variant_new("(sus)", client->request.id, client->request.pid,
                                         reason_name(client->request.reason)),
                           G_VARIANT_TYPE("(oss)"), G_DBUS_CALL_FLAGS_NO_AUTO_START, -1, NULL,
                           on_registered, client);
}

static void on_registered(GObject *source, GAsyncResult *result, gpointer data)
{
    delegate_client *client = data;
    GError *error = NULL;
    GVariant *reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), result, &error);
    const char *reason = NULL;
    const char *status = NULL;

    if (registration_dropped(client, error)) {
        return;
    }
    g_variant_get(reply, "(o&s&s)", &client->handle, &reason, &status);
    if (client->detached) {
        client_drop(client);
    } else if (!client->answered) {
        answer(client, status_of(status), reason_of(reason));
    }
    g_variant_unref(reply);
}

static gboolean on_answer_timeout(gpointer data)
{
    delegate_client *client = data;

    client->answer_timer = 0;
    g_warning("The Xfce session manager takes too long to register a session client");
    answer(client, SESSION_CLIENT_CREATED, client->request.reason);
    return G_SOURCE_REMOVE;
}

static bool registration_dropped(delegate_client *client, GError *error)
{
    if (!error) {
        return false;
    }
    if (client->detached) {
        g_error_free(error);
        client_drop(client);
        return true;
    }
    session_client_request request = client->request;
    bool answered = client->answered;

    report_error(client->delegate, error);
    g_hash_table_remove(client->delegate->clients, request.context);
    client_drop(client);
    if (!answered) {
        request.done(request.context, SESSION_CLIENT_UNMANAGED, request.reason);
    }
    return true;
}

static void answer(delegate_client *client, session_client_status status,
                   session_client_reason reason)
{
    g_clear_handle_id(&client->answer_timer, g_source_remove);
    client->answered = true;
    client->request.done(client->request.context, status, reason);
}

static const char *reason_name(session_client_reason reason)
{
    switch (reason) {
    case SESSION_CLIENT_RECOVER:
        return "recover";
    case SESSION_CLIENT_SESSION_RESTORE:
        return "session_restore";
    default:
        return "launch";
    }
}

static session_client_reason reason_of(const char *text)
{
    if (g_strcmp0(text, "recover") == 0) {
        return SESSION_CLIENT_RECOVER;
    }
    return g_strcmp0(text, "session_restore") == 0 ? SESSION_CLIENT_SESSION_RESTORE
                                                    : SESSION_CLIENT_LAUNCH;
}

static session_client_status status_of(const char *text)
{
    bool resumed = g_strcmp0(text, "restored") == 0 || g_strcmp0(text, "replaced") == 0;

    return resumed ? SESSION_CLIENT_RESTORED : SESSION_CLIENT_CREATED;
}

static void report_error(session_delegate *delegate, GError *error)
{
    gchar *remote = g_dbus_error_get_remote_error(error);

    if (session_manager_unavailable(remote)) {
        g_debug("No Xfce session manager delegate: %s", error->message);
    } else if (session_manager_refused(remote)) {
        if (!delegate->refused) {
            g_warning("The Xfce session manager refused session clients, it must be started "
                      "directly by xfwm-wayland: %s", error->message);
        }
        delegate->refused = true;
    } else {
        g_warning("Cannot register a session client with the Xfce session manager: %s",
                  error->message);
    }
    g_free(remote);
    g_error_free(error);
}

static void client_detach(delegate_client *client, session_client_end end)
{
    client->end = end;
    g_clear_handle_id(&client->answer_timer, g_source_remove);
    if (client->handle) {
        client_drop(client);
    } else {
        client->detached = true;
    }
}

static void client_drop(delegate_client *client)
{
    if (client->handle) {
        send_end_notice(client);
    }
    g_clear_handle_id(&client->answer_timer, g_source_remove);
    g_clear_object(&client->bus);
    g_free((char *) client->request.id);
    g_free(client->handle);
    g_free(client);
}

static void send_end_notice(const delegate_client *client)
{
    const char *method = NULL;

    if (client->end == SESSION_CLIENT_REMOVED) {
        method = "RemoveClient";
    } else if (client->end == SESSION_CLIENT_DISCONNECTED) {
        method = "ClientDisconnected";
    }
    if (method) {
        g_dbus_connection_call(client->bus, session_manager_name, session_manager_path,
                               delegate_interface, method, g_variant_new("(o)", client->handle),
                               NULL, G_DBUS_CALL_FLAGS_NO_AUTO_START, -1, NULL, NULL, NULL);
    }
}
