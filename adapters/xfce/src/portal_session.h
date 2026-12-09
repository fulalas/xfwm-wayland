#ifndef XFCE_PORTAL_SESSION_H
#define XFCE_PORTAL_SESSION_H

#include <gio/gio.h>

typedef struct portal_session {
    char *owner;
    guint registration;
} portal_session;

GVariant *portal_empty_vardict(void);
void portal_return_results(GDBusMethodInvocation *invocation, GVariant *results);
void portal_return_unknown_session(GDBusMethodInvocation *invocation);
void *portal_session_owned(GHashTable *sessions, GDBusMethodInvocation *invocation,
                           const char *path);
GPtrArray *portal_sessions_of(GHashTable *sessions, const char *owner);

#endif
