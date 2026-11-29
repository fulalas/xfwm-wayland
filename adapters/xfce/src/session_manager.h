#ifndef XFCE_SESSION_MANAGER_H
#define XFCE_SESSION_MANAGER_H

#include <stdbool.h>

extern const char session_manager_name[];
extern const char session_manager_path[];

bool session_manager_unavailable(const char *remote_error);
bool session_manager_refused(const char *remote_error);

#endif
