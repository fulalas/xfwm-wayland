#include "display_store.h"

#include "display_choice.h"
#include "display_plan.h"
#include "display_table.h"
#include "display_write.h"
#include "xfconf_source.h"

static const char active_profile_property[] = "/ActiveProfile";

static void replace_default_profile(XfconfChannel *channel, const display_set *current,
                                    const GPtrArray *writes);
static void reset_output(XfconfChannel *channel, const char *connector);
static void store(XfconfChannel *channel, const profile_write *write);

display_plan display_store_load(XfconfChannel *channel, const display_set *connected)
{
    xfconf_source *source = xfconf_source_create(channel, "");
    display_plan plan = display_profile_plan(xfconf_source_table(source), connected);

    xfconf_source_destroy(source);
    return plan;
}

void display_store_save(XfconfChannel *channel, const display_set *current)
{
    GPtrArray *writes;
    xfconf_source *source;

    if (!channel) {
        return;
    }
    writes = display_profile_writes(current);
    source = xfconf_source_create(channel, "");
    if (!display_profile_is_saved(xfconf_source_table(source), writes)) {
        replace_default_profile(channel, current, writes);
    }
    xfconf_source_destroy(source);
    g_ptr_array_unref(writes);
}

static void replace_default_profile(XfconfChannel *channel, const display_set *current,
                                    const GPtrArray *writes)
{
    for (size_t i = 0; i < current->count; i++) {
        reset_output(channel, current->displays[i].identity.connector);
    }
    for (guint i = 0; i < writes->len; i++) {
        store(channel, g_ptr_array_index(writes, i));
    }
    xfconf_channel_set_string(channel, active_profile_property, display_default_profile);
}

static void reset_output(XfconfChannel *channel, const char *connector)
{
    display_key key = { .profile = display_default_profile, .connector = connector };
    char *root = display_key_text(&key);

    xfconf_channel_reset_property(channel, root, TRUE);
    g_free(root);
}

static void store(XfconfChannel *channel, const profile_write *write)
{
    gint32 number = (gint32) g_ascii_strtoll(write->text, NULL, 10);

    switch (write->kind) {
    case PROFILE_VALUE_BOOL:
        xfconf_channel_set_bool(channel, write->key, g_strcmp0(write->text, "true") == 0);
        break;
    case PROFILE_VALUE_INT:
        xfconf_channel_set_int(channel, write->key, number);
        break;
    case PROFILE_VALUE_DOUBLE:
        xfconf_channel_set_double(channel, write->key, g_ascii_strtod(write->text, NULL));
        break;
    default:
        xfconf_channel_set_string(channel, write->key, write->text);
        break;
    }
}
