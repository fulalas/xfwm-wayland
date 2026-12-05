#ifndef XFCE_PROPERTY_TABLE_H
#define XFCE_PROPERTY_TABLE_H

#include <glib-object.h>
#include <stdbool.h>

static inline void property_value_free(gpointer data)
{
    g_value_unset(data);
    g_free(data);
}

static inline GHashTable *property_table_new(void)
{
    return g_hash_table_new_full(g_str_hash, g_str_equal, NULL, property_value_free);
}

static inline GValue *property_table_add(GHashTable *table, const char *key, GType type)
{
    GValue *value = g_new0(GValue, 1);

    g_value_init(value, type);
    g_hash_table_insert(table, (char *) key, value);
    return value;
}

static inline void add_text(GHashTable *table, const char *key, const char *text)
{
    g_value_set_string(property_table_add(table, key, G_TYPE_STRING), text);
}

static inline void add_int(GHashTable *table, const char *key, int number)
{
    g_value_set_int(property_table_add(table, key, G_TYPE_INT), number);
}

static inline void add_uint(GHashTable *table, const char *key, unsigned number)
{
    g_value_set_uint(property_table_add(table, key, G_TYPE_UINT), number);
}

static inline void add_bool(GHashTable *table, const char *key, bool on)
{
    g_value_set_boolean(property_table_add(table, key, G_TYPE_BOOLEAN), on);
}

#endif
