#include "portal_session.h"

enum {
    RESPONSE_SUCCESS = 0,
};

GVariant *portal_empty_vardict(void)
{
    return g_variant_new_array(G_VARIANT_TYPE("{sv}"), NULL, 0);
}

void portal_return_results(GDBusMethodInvocation *invocation, GVariant *results)
{
    g_dbus_method_invocation_return_value(invocation,
                                          g_variant_new("(u@a{sv})", RESPONSE_SUCCESS, results));
}

void portal_return_unknown_session(GDBusMethodInvocation *invocation)
{
    g_dbus_method_invocation_return_error(invocation, G_DBUS_ERROR, G_DBUS_ERROR_ACCESS_DENIED,
                                          "Unknown session");
}

void *portal_session_owned(GHashTable *sessions, GDBusMethodInvocation *invocation,
                           const char *path)
{
    portal_session *session = g_hash_table_lookup(sessions, path);

    if (session == NULL
        || g_strcmp0(session->owner, g_dbus_method_invocation_get_sender(invocation)) != 0) {
        return NULL;
    }
    return session;
}

GPtrArray *portal_sessions_of(GHashTable *sessions, const char *owner)
{
    GPtrArray *paths = g_ptr_array_new_with_free_func(g_free);
    GHashTableIter iter;
    gpointer key;
    gpointer value;

    g_hash_table_iter_init(&iter, sessions);
    while (g_hash_table_iter_next(&iter, &key, &value)) {
        if (g_strcmp0(((const portal_session *) value)->owner, owner) == 0) {
            g_ptr_array_add(paths, g_strdup(key));
        }
    }
    return paths;
}
