#ifndef XFCE_SESSION_DELEGATE_H
#define XFCE_SESSION_DELEGATE_H

#include "compositor/services.h"

typedef struct session_delegate session_delegate;

session_delegate *session_delegate_create(void);
void session_delegate_destroy(session_delegate *delegate);
void session_delegate_register(session_delegate *delegate, const session_client_request *request);
void session_delegate_release(session_delegate *delegate, void *context, session_client_end end);

#endif
