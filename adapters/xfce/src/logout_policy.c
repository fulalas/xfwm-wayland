#include "logout_policy.h"

bool logout_waits_for_state(uint32_t manager_state)
{
    enum { MANAGER_STARTUP = 0 };

    return manager_state == MANAGER_STARTUP;
}
