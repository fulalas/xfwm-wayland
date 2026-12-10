#include "remote_desktop_portal.h"

#include "name_watches.h"
#include "portal_session.h"
#include "remote_desktop_calls.h"

static const char object_path[] = "/org/freedesktop/portal/desktop";
static const char remote_interface[] = "org.freedesktop.impl.portal.RemoteDesktop";
static const char screencast_interface[] = "org.freedesktop.impl.portal.ScreenCast";
static const char session_interface[] = "org.freedesktop.impl.portal.Session";
static const char capture_bus_name[] = "org.freedesktop.impl.portal.desktop.wlr";

enum {
    REMOTE_VERSION = 1,
    SCREENCAST_VERSION = 5,
    SESSION_VERSION = 1,
    SOURCE_TYPES = 1 | 2,
    CURSOR_MODES = 1 | 2,
    RESPONSE_SUCCESS = 0,
    RESPONSE_OTHER = 2,
};

static const char introspection[] =
    "<node>"
    "  <interface name='org.freedesktop.impl.portal.RemoteDesktop'>"
    "    <method name='CreateSession'>"
    "      <arg type='o' name='handle' direction='in'/>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='s' name='app_id' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='u' name='response' direction='out'/>"
    "      <arg type='a{sv}' name='results' direction='out'/>"
    "    </method>"
    "    <method name='SelectDevices'>"
    "      <arg type='o' name='handle' direction='in'/>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='s' name='app_id' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='u' name='response' direction='out'/>"
    "      <arg type='a{sv}' name='results' direction='out'/>"
    "    </method>"
    "    <method name='Start'>"
    "      <arg type='o' name='handle' direction='in'/>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='s' name='app_id' direction='in'/>"
    "      <arg type='s' name='parent_window' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='u' name='response' direction='out'/>"
    "      <arg type='a{sv}' name='results' direction='out'/>"
    "    </method>"
    "    <method name='NotifyPointerMotion'>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='d' name='dx' direction='in'/>"
    "      <arg type='d' name='dy' direction='in'/>"
    "    </method>"
    "    <method name='NotifyPointerMotionAbsolute'>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='u' name='stream' direction='in'/>"
    "      <arg type='d' name='x' direction='in'/>"
    "      <arg type='d' name='y' direction='in'/>"
    "    </method>"
    "    <method name='NotifyPointerButton'>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='i' name='button' direction='in'/>"
    "      <arg type='u' name='state' direction='in'/>"
    "    </method>"
    "    <method name='NotifyPointerAxis'>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='d' name='dx' direction='in'/>"
    "      <arg type='d' name='dy' direction='in'/>"
    "    </method>"
    "    <method name='NotifyPointerAxisDiscrete'>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='u' name='axis' direction='in'/>"
    "      <arg type='i' name='steps' direction='in'/>"
    "    </method>"
    "    <method name='NotifyKeyboardKeycode'>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='i' name='keycode' direction='in'/>"
    "      <arg type='u' name='state' direction='in'/>"
    "    </method>"
    "    <method name='NotifyKeyboardKeysym'>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='i' name='keysym' direction='in'/>"
    "      <arg type='u' name='state' direction='in'/>"
    "    </method>"
    "    <property name='AvailableDeviceTypes' type='u' access='read'/>"
    "    <property name='version' type='u' access='read'/>"
    "  </interface>"
    "  <interface name='org.freedesktop.impl.portal.ScreenCast'>"
    "    <method name='CreateSession'>"
    "      <arg type='o' name='handle' direction='in'/>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='s' name='app_id' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='u' name='response' direction='out'/>"
    "      <arg type='a{sv}' name='results' direction='out'/>"
    "    </method>"
    "    <method name='SelectSources'>"
    "      <arg type='o' name='handle' direction='in'/>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='s' name='app_id' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='u' name='response' direction='out'/>"
    "      <arg type='a{sv}' name='results' direction='out'/>"
    "    </method>"
    "    <method name='Start'>"
    "      <arg type='o' name='handle' direction='in'/>"
    "      <arg type='o' name='session_handle' direction='in'/>"
    "      <arg type='s' name='app_id' direction='in'/>"
    "      <arg type='s' name='parent_window' direction='in'/>"
    "      <arg type='a{sv}' name='options' direction='in'/>"
    "      <arg type='u' name='response' direction='out'/>"
    "      <arg type='a{sv}' name='results' direction='out'/>"
    "    </method>"
    "    <property name='AvailableSourceTypes' type='u' access='read'/>"
    "    <property name='AvailableCursorModes' type='u' access='read'/>"
    "    <property name='version' type='u' access='read'/>"
    "  </interface>"
    "  <interface name='org.freedesktop.impl.portal.Session'>"
    "    <method name='Close'/>"
    "    <signal name='Closed'/>"
    "    <property name='version' type='u' access='read'/>"
    "  </interface>"
    "</node>";

typedef enum forwarded_call {
    FORWARD_CREATE_SCREENCAST,
    FORWARD_CREATE_REMOTE,
    FORWARD_SELECT_SOURCES,
    FORWARD_START_SCREENCAST,
    FORWARD_START_REMOTE,
} forwarded_call;

typedef enum remote_state {
    REMOTE_IDLE,
    REMOTE_STARTING,
    REMOTE_STARTED,
} remote_state;

typedef struct capture_session {
    portal_session base;
    guint closed_signal;
    bool remote;
    bool sources_selected;
    remote_state state;
    uint32_t devices;
    GVariant *streams;
} capture_session;

struct remote_desktop_portal {
    remote_desktop_listener listener;
    GDBusNodeInfo *node;
    GDBusConnection *connection;
    GCancellable *cancellable;
    GHashTable *sessions;
    GHashTable *creating;
    GHashTable *owner_watches;
    guint remote_registration;
    guint screencast_registration;
    unsigned started;
};

typedef struct pending_call {
    remote_desktop_portal *portal;
    GDBusMethodInvocation *invocation;
    forwarded_call kind;
    char *session;
} pending_call;

static void on_method(GDBusConnection *connection, const char *sender, const char *path,
                      const char *interface, const char *method, GVariant *parameters,
                      GDBusMethodInvocation *invocation, gpointer data);
static GVariant *on_get_property(GDBusConnection *connection, const char *sender,
                                 const char *path, const char *interface, const char *property,
                                 GError **error, gpointer data);
static void on_session_method(GDBusConnection *connection, const char *sender, const char *path,
                              const char *interface, const char *method, GVariant *parameters,
                              GDBusMethodInvocation *invocation, gpointer data);
static void on_screencast_method(remote_desktop_portal *portal, const char *method,
                                 GVariant *parameters, GDBusMethodInvocation *invocation);
static void on_remote_method(remote_desktop_portal *portal, const char *method,
                             GVariant *parameters, GDBusMethodInvocation *invocation);
static guint register_interface(remote_desktop_portal *portal, const char *path,
                                const char *interface, const GDBusInterfaceVTable *vtable,
                                GError **error);
static void create_session(remote_desktop_portal *portal, GVariant *parameters,
                           GDBusMethodInvocation *invocation, forwarded_call kind);
static void select_devices(remote_desktop_portal *portal, GVariant *parameters,
                           GDBusMethodInvocation *invocation);
static void start_remote(remote_desktop_portal *portal, GVariant *parameters,
                         GDBusMethodInvocation *invocation);
static void notify_input(remote_desktop_portal *portal, const char *method, GVariant *parameters,
                         GDBusMethodInvocation *invocation);
static void forward(remote_desktop_portal *portal, const char *method, GVariant *parameters,
                    GDBusMethodInvocation *invocation, forwarded_call kind);
static void on_forwarded(GObject *source, GAsyncResult *result, gpointer data);
static GVariant *finish_forward(pending_call *call, capture_session *session, GVariant *results);
static bool add_session(remote_desktop_portal *portal, const char *path, const char *owner,
                        bool remote);
static GVariant *finish_remote_start(remote_desktop_portal *portal, capture_session *session,
                                     GVariant *screencast_results);
static capture_session *session_of(remote_desktop_portal *portal, GVariant *parameters,
                                   guint index, GDBusMethodInvocation *invocation);
static void close_session(remote_desktop_portal *portal, const char *path, bool close_capture_too);
static void close_capture(remote_desktop_portal *portal, const char *path);
static void on_capture_closed(GDBusConnection *connection, const char *sender, const char *path,
                              const char *interface, const char *signal, GVariant *parameters,
                              gpointer data);
static void on_owner_vanished(GDBusConnection *connection, const char *name, gpointer data);
static void set_started(remote_desktop_portal *portal, bool started);
static void session_free(gpointer data);
static void pending_free(pending_call *call);

static const GDBusInterfaceVTable portal_vtable = { on_method, on_get_property, NULL, { 0 } };
static const GDBusInterfaceVTable session_vtable = { on_session_method, on_get_property, NULL,
                                                     { 0 } };

remote_desktop_portal *remote_desktop_portal_create(const remote_desktop_listener *listener)
{
    remote_desktop_portal *portal = g_new0(remote_desktop_portal, 1);

    portal->listener = *listener;
    portal->node = g_dbus_node_info_new_for_xml(introspection, NULL);
    portal->cancellable = g_cancellable_new();
    portal->sessions = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, session_free);
    portal->creating = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    portal->owner_watches = name_watches_new();
    return portal;
}

void remote_desktop_portal_destroy(remote_desktop_portal *portal)
{
    if (portal == NULL) {
        return;
    }
    g_cancellable_cancel(portal->cancellable);
    GHashTableIter sessions;
    gpointer value;
    g_hash_table_iter_init(&sessions, portal->sessions);
    while (g_hash_table_iter_next(&sessions, NULL, &value)) {
        const capture_session *session = value;
        g_dbus_connection_signal_unsubscribe(portal->connection, session->closed_signal);
        g_dbus_connection_unregister_object(portal->connection, session->base.registration);
    }
    g_hash_table_destroy(portal->sessions);
    g_hash_table_destroy(portal->creating);
    g_hash_table_destroy(portal->owner_watches);
    if (portal->connection != NULL) {
        g_dbus_connection_unregister_object(portal->connection, portal->remote_registration);
        g_dbus_connection_unregister_object(portal->connection, portal->screencast_registration);
    }
    g_clear_object(&portal->connection);
    g_object_unref(portal->cancellable);
    g_dbus_node_info_unref(portal->node);
    g_free(portal);
}

void remote_desktop_portal_attach(void *self, GDBusConnection *connection)
{
    remote_desktop_portal *portal = self;
    GError *error = NULL;

    portal->connection = g_object_ref(connection);
    portal->remote_registration = register_interface(portal, object_path, remote_interface,
                                                     &portal_vtable, &error);
    if (portal->remote_registration != 0) {
        portal->screencast_registration = register_interface(portal, object_path,
                                                             screencast_interface, &portal_vtable,
                                                             &error);
    }
    if (error != NULL) {
        g_warning("Cannot register the remote desktop portal: %s", error->message);
        g_error_free(error);
    }
}

static void on_method(GDBusConnection *connection, const char *sender, const char *path,
                      const char *interface, const char *method, GVariant *parameters,
                      GDBusMethodInvocation *invocation, gpointer data)
{
    (void) connection;
    (void) sender;
    (void) path;
    remote_desktop_portal *portal = data;

    if (g_strcmp0(interface, screencast_interface) == 0) {
        on_screencast_method(portal, method, parameters, invocation);
    } else {
        on_remote_method(portal, method, parameters, invocation);
    }
}

static GVariant *on_get_property(GDBusConnection *connection, const char *sender,
                                 const char *path, const char *interface, const char *property,
                                 GError **error, gpointer data)
{
    (void) connection;
    (void) sender;
    (void) path;
    (void) error;
    (void) data;
    guint32 value = SESSION_VERSION;

    if (g_strcmp0(interface, remote_interface) == 0) {
        value = g_strcmp0(property, "version") == 0 ? REMOTE_VERSION : REMOTE_DEVICES_AVAILABLE;
    } else if (g_strcmp0(interface, screencast_interface) == 0) {
        if (g_strcmp0(property, "AvailableSourceTypes") == 0) {
            value = SOURCE_TYPES;
        } else if (g_strcmp0(property, "AvailableCursorModes") == 0) {
            value = CURSOR_MODES;
        } else {
            value = SCREENCAST_VERSION;
        }
    }
    return g_variant_new_uint32(value);
}

static void on_session_method(GDBusConnection *connection, const char *sender, const char *path,
                              const char *interface, const char *method, GVariant *parameters,
                              GDBusMethodInvocation *invocation, gpointer data)
{
    (void) connection;
    (void) sender;
    (void) interface;
    (void) parameters;
    remote_desktop_portal *portal = data;

    if (g_strcmp0(method, "Close") == 0
        && portal_session_owned(portal->sessions, invocation, path) != NULL) {
        close_session(portal, path, true);
    }
    g_dbus_method_invocation_return_value(invocation, NULL);
}

static void on_screencast_method(remote_desktop_portal *portal, const char *method,
                                 GVariant *parameters, GDBusMethodInvocation *invocation)
{
    if (g_strcmp0(method, "CreateSession") == 0) {
        create_session(portal, parameters, invocation, FORWARD_CREATE_SCREENCAST);
        return;
    }
    capture_session *session = session_of(portal, parameters, 1, invocation);
    if (session == NULL) {
        return;
    }
    if (g_strcmp0(method, "SelectSources") == 0) {
        forward(portal, method, parameters, invocation, FORWARD_SELECT_SOURCES);
    } else if (session->remote) {
        g_dbus_method_invocation_return_error(invocation, G_DBUS_ERROR,
                                              G_DBUS_ERROR_ACCESS_DENIED,
                                              "Remote desktop sessions start on RemoteDesktop");
    } else {
        forward(portal, method, parameters, invocation, FORWARD_START_SCREENCAST);
    }
}

static void on_remote_method(remote_desktop_portal *portal, const char *method,
                             GVariant *parameters, GDBusMethodInvocation *invocation)
{
    if (g_strcmp0(method, "CreateSession") == 0) {
        create_session(portal, parameters, invocation, FORWARD_CREATE_REMOTE);
    } else if (g_strcmp0(method, "SelectDevices") == 0) {
        select_devices(portal, parameters, invocation);
    } else if (g_strcmp0(method, "Start") == 0) {
        start_remote(portal, parameters, invocation);
    } else {
        notify_input(portal, method, parameters, invocation);
    }
}

static guint register_interface(remote_desktop_portal *portal, const char *path,
                                const char *interface, const GDBusInterfaceVTable *vtable,
                                GError **error)
{
    GDBusInterfaceInfo *info = g_dbus_node_info_lookup_interface(portal->node, interface);

    return g_dbus_connection_register_object(portal->connection, path, info, vtable, portal,
                                             NULL, error);
}

static void create_session(remote_desktop_portal *portal, GVariant *parameters,
                           GDBusMethodInvocation *invocation, forwarded_call kind)
{
    const char *path = NULL;

    g_variant_get_child(parameters, 1, "&o", &path);
    if (g_hash_table_contains(portal->sessions, path)
        || !g_hash_table_add(portal->creating, g_strdup(path))) {
        g_dbus_method_invocation_return_error(invocation, G_DBUS_ERROR,
                                              G_DBUS_ERROR_INVALID_ARGS, "Session exists");
        return;
    }
    forward(portal, "CreateSession", parameters, invocation, kind);
}

static void select_devices(remote_desktop_portal *portal, GVariant *parameters,
                           GDBusMethodInvocation *invocation)
{
    capture_session *session = session_of(portal, parameters, 1, invocation);
    GVariant *options = NULL;

    if (session == NULL) {
        return;
    }
    g_variant_get_child(parameters, 3, "@a{sv}", &options);
    session->devices = remote_desktop_devices(options);
    g_variant_unref(options);
    portal_return_results(invocation, portal_empty_vardict());
}

static void start_remote(remote_desktop_portal *portal, GVariant *parameters,
                         GDBusMethodInvocation *invocation)
{
    capture_session *session = session_of(portal, parameters, 1, invocation);

    if (session == NULL) {
        return;
    }
    if (!session->remote || session->state != REMOTE_IDLE) {
        g_dbus_method_invocation_return_error(invocation, G_DBUS_ERROR,
                                              G_DBUS_ERROR_ACCESS_DENIED, "Cannot start");
    } else if (session->sources_selected) {
        session->state = REMOTE_STARTING;
        forward(portal, "Start", parameters, invocation, FORWARD_START_REMOTE);
    } else {
        portal_return_results(invocation, finish_remote_start(portal, session, NULL));
    }
}

static void notify_input(remote_desktop_portal *portal, const char *method, GVariant *parameters,
                         GDBusMethodInvocation *invocation)
{
    capture_session *session = session_of(portal, parameters, 0, invocation);
    remote_input_event event;

    if (session == NULL) {
        return;
    }
    if (session->state == REMOTE_STARTED
        && remote_desktop_event(method, parameters, session->devices, session->streams, &event)) {
        portal->listener.input(portal->listener.self, &event);
    }
    g_dbus_method_invocation_return_value(invocation, NULL);
}

static void forward(remote_desktop_portal *portal, const char *method, GVariant *parameters,
                    GDBusMethodInvocation *invocation, forwarded_call kind)
{
    pending_call *call = g_new0(pending_call, 1);

    call->portal = portal;
    call->invocation = g_object_ref(invocation);
    call->kind = kind;
    g_variant_get_child(parameters, 1, "o", &call->session);
    g_dbus_connection_call(portal->connection, capture_bus_name, object_path,
                           screencast_interface, method, parameters, G_VARIANT_TYPE("(ua{sv})"),
                           G_DBUS_CALL_FLAGS_NONE, G_MAXINT, portal->cancellable, on_forwarded,
                           call);
}

static void on_forwarded(GObject *source, GAsyncResult *result, gpointer data)
{
    pending_call *call = data;
    GError *error = NULL;
    GVariant *reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), result, &error);

    if (g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
        g_error_free(error);
        g_dbus_method_invocation_return_error_literal(call->invocation, G_DBUS_ERROR,
                                                      G_DBUS_ERROR_FAILED, "The portal closed");
        pending_free(call);
        return;
    }
    if (call->kind == FORWARD_CREATE_SCREENCAST || call->kind == FORWARD_CREATE_REMOTE) {
        g_hash_table_remove(call->portal->creating, call->session);
    }
    capture_session *session = g_hash_table_lookup(call->portal->sessions, call->session);
    if (session != NULL && call->kind == FORWARD_START_REMOTE) {
        session->state = REMOTE_IDLE;
    }
    if (reply == NULL) {
        g_dbus_error_strip_remote_error(error);
        g_dbus_method_invocation_take_error(call->invocation, error);
    } else {
        guint32 response = 0;
        GVariant *results = NULL;
        g_variant_get(reply, "(u@a{sv})", &response, &results);
        GVariant *answer = response == RESPONSE_SUCCESS ? finish_forward(call, session, results)
                                                        : NULL;
        g_dbus_method_invocation_return_value(call->invocation, answer != NULL ? answer : reply);
        g_variant_unref(results);
        g_variant_unref(reply);
    }
    pending_free(call);
}

static GVariant *finish_forward(pending_call *call, capture_session *session, GVariant *results)
{
    remote_desktop_portal *portal = call->portal;

    switch (call->kind) {
    case FORWARD_CREATE_SCREENCAST:
    case FORWARD_CREATE_REMOTE:
        if (!add_session(portal, call->session,
                         g_dbus_method_invocation_get_sender(call->invocation),
                         call->kind == FORWARD_CREATE_REMOTE)) {
            return g_variant_new("(u@a{sv})", RESPONSE_OTHER, results);
        }
        break;
    case FORWARD_SELECT_SOURCES:
        if (session != NULL) {
            session->sources_selected = true;
        }
        break;
    case FORWARD_START_REMOTE:
    case FORWARD_START_SCREENCAST:
        if (session == NULL) {
            return g_variant_new("(u@a{sv})", RESPONSE_OTHER, portal_empty_vardict());
        }
        if (call->kind == FORWARD_START_REMOTE) {
            return g_variant_new("(u@a{sv})", RESPONSE_SUCCESS,
                                 finish_remote_start(portal, session, results));
        }
        break;
    }
    return NULL;
}

static bool add_session(remote_desktop_portal *portal, const char *path, const char *owner,
                        bool remote)
{
    capture_session *session = g_new0(capture_session, 1);
    GError *error = NULL;

    session->base.registration = register_interface(portal, path, session_interface,
                                                    &session_vtable, &error);
    if (session->base.registration == 0) {
        g_warning("Cannot register a screen sharing session: %s", error->message);
        g_error_free(error);
        g_free(session);
        close_capture(portal, path);
        return false;
    }
    session->base.owner = g_strdup(owner);
    session->remote = remote;
    session->devices = REMOTE_DEVICES_AVAILABLE;
    session->closed_signal = g_dbus_connection_signal_subscribe(
        portal->connection, capture_bus_name, session_interface, "Closed", path, NULL,
        G_DBUS_SIGNAL_FLAGS_NONE, on_capture_closed, portal, NULL);
    g_hash_table_replace(portal->sessions, g_strdup(path), session);
    name_watches_add(portal->owner_watches, portal->connection, owner, on_owner_vanished,
                     portal);
    return true;
}

static GVariant *finish_remote_start(remote_desktop_portal *portal, capture_session *session,
                                     GVariant *screencast_results)
{
    session->streams = remote_desktop_streams(screencast_results);
    session->state = REMOTE_STARTED;
    set_started(portal, true);
    return remote_desktop_start_results(session->streams, session->devices);
}

static capture_session *session_of(remote_desktop_portal *portal, GVariant *parameters,
                                   guint index, GDBusMethodInvocation *invocation)
{
    const char *path = NULL;

    g_variant_get_child(parameters, index, "&o", &path);
    capture_session *session = portal_session_owned(portal->sessions, invocation, path);
    if (session == NULL) {
        portal_return_unknown_session(invocation);
    }
    return session;
}

static void close_session(remote_desktop_portal *portal, const char *path, bool close_capture_too)
{
    capture_session *session = g_hash_table_lookup(portal->sessions, path);

    if (session == NULL) {
        return;
    }
    if (close_capture_too) {
        close_capture(portal, path);
    }
    g_dbus_connection_signal_unsubscribe(portal->connection, session->closed_signal);
    g_dbus_connection_unregister_object(portal->connection, session->base.registration);
    bool started = session->state == REMOTE_STARTED;
    g_hash_table_remove(portal->sessions, path);
    if (started) {
        remote_input_event release = { .kind = REMOTE_INPUT_RELEASE };
        portal->listener.input(portal->listener.self, &release);
        set_started(portal, false);
    }
}

static void close_capture(remote_desktop_portal *portal, const char *path)
{
    g_dbus_connection_call(portal->connection, capture_bus_name, path, session_interface, "Close",
                           NULL, NULL, G_DBUS_CALL_FLAGS_NONE, -1, NULL, NULL, NULL);
}

static void on_capture_closed(GDBusConnection *connection, const char *sender, const char *path,
                              const char *interface, const char *signal, GVariant *parameters,
                              gpointer data)
{
    (void) sender;
    (void) interface;
    (void) signal;
    (void) parameters;
    remote_desktop_portal *portal = data;

    g_dbus_connection_emit_signal(connection, NULL, path, session_interface, "Closed", NULL,
                                  NULL);
    close_session(portal, path, false);
}

static void on_owner_vanished(GDBusConnection *connection, const char *name, gpointer data)
{
    (void) connection;
    remote_desktop_portal *portal = data;
    GPtrArray *orphans = portal_sessions_of(portal->sessions, name);

    for (guint i = 0; i < orphans->len; i++) {
        close_session(portal, g_ptr_array_index(orphans, i), true);
    }
    g_ptr_array_unref(orphans);
    g_hash_table_remove(portal->owner_watches, name);
}

static void set_started(remote_desktop_portal *portal, bool started)
{
    bool was_active = portal->started > 0;

    portal->started = started ? portal->started + 1 : portal->started - 1;
    if (was_active != (portal->started > 0)) {
        portal->listener.active(portal->listener.self, portal->started > 0);
    }
}

static void session_free(gpointer data)
{
    capture_session *session = data;

    if (session->streams != NULL) {
        g_variant_unref(session->streams);
    }
    g_free(session->base.owner);
    g_free(session);
}

static void pending_free(pending_call *call)
{
    g_object_unref(call->invocation);
    g_free(call->session);
    g_free(call);
}
