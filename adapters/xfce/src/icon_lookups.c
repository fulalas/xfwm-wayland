#include "icon_lookups.h"

#include <gio/gio.h>
#include <string.h>

#include "dispatcher.h"
#include "icon_cache.h"
#include "icon_surface.h"

enum {
    ANSWERS_READY = 1,
    KNOWN_PATHS_MAX = 256,
};

typedef struct icon_pending {
    unsigned id;
    int size;
    void (*done)(void *context, cairo_surface_t *icon);
    void *context;
    char *key;
    char *known_path;
    char *decode_path;
} icon_pending;

typedef struct decode_job {
    char *path;
    int size;
} decode_job;

struct icon_lookups {
    GQueue pending;
    GQueue answered;
    GQueue decoding;
    GCancellable *cancel;
    unsigned next_id;
    icon_cache *cache;
    GHashTable *paths;
    dispatcher *answers;
};

static icon_pending *new_pending(icon_lookups *lookups, const icon_request *request);
static void free_pending(void *data);
static const char *known_path(icon_lookups *lookups, const char *key);
static void remember_path(icon_lookups *lookups, icon_pending *pending, const char *path);
static void forget_key(void *data, void *unused);
static void cancel_in(GQueue *queue, void *context);
static icon_pending *take_pending(icon_lookups *lookups, unsigned id);
static void on_answers_ready(void *self, unsigned flags);
static void complete(icon_lookups *lookups, icon_pending *pending, const char *path);
static void finish(icon_pending *pending, cairo_surface_t *icon);
static bool decoding(const icon_lookups *lookups, const char *path, int size);
static void start_decode(icon_lookups *lookups, const char *path, int size);
static void decode_in_thread(GTask *task, void *source, void *data, GCancellable *cancel);
static void on_decoded(GObject *source, GAsyncResult *result, void *data);
static icon_pending *take_decoded(icon_lookups *lookups, const decode_job *job);
static void free_job(void *data);
static void destroy_surface(void *surface);

icon_lookups *icon_lookups_create(void)
{
    icon_lookups *lookups = g_new0(icon_lookups, 1);
    dispatch_target target = { .self = lookups, .run = on_answers_ready };

    g_queue_init(&lookups->pending);
    g_queue_init(&lookups->answered);
    g_queue_init(&lookups->decoding);
    lookups->cancel = g_cancellable_new();
    lookups->cache = icon_cache_create();
    lookups->paths = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    lookups->answers = dispatcher_create(&target);
    return lookups;
}

void icon_lookups_destroy(icon_lookups *lookups)
{
    dispatcher_destroy(lookups->answers);
    g_cancellable_cancel(lookups->cancel);
    g_object_unref(lookups->cancel);
    g_queue_clear_full(&lookups->pending, free_pending);
    g_queue_clear_full(&lookups->answered, free_pending);
    g_queue_clear_full(&lookups->decoding, free_pending);
    g_hash_table_destroy(lookups->paths);
    icon_cache_destroy(lookups->cache);
    g_free(lookups);
}

unsigned icon_lookups_add(icon_lookups *lookups, const icon_request *request)
{
    icon_pending *pending = new_pending(lookups, request);
    const char *path = known_path(lookups, pending->key);

    if (!path) {
        g_queue_push_tail(&lookups->pending, pending);
        return pending->id;
    }
    pending->known_path = g_strdup(path);
    g_queue_push_tail(&lookups->answered, pending);
    dispatcher_post(lookups->answers, ANSWERS_READY);
    return ICON_LOOKUP_KNOWN;
}

void icon_lookups_cancel(icon_lookups *lookups, void *context)
{
    cancel_in(&lookups->pending, context);
    cancel_in(&lookups->answered, context);
    cancel_in(&lookups->decoding, context);
}

bool icon_lookups_pending(const icon_lookups *lookups, unsigned id)
{
    for (GList *link = lookups->pending.head; link; link = link->next) {
        if (((const icon_pending *) link->data)->id == id) {
            return true;
        }
    }
    return false;
}

void icon_lookups_finish(icon_lookups *lookups, unsigned id, const char *path)
{
    icon_pending *pending = take_pending(lookups, id);

    if (!pending) {
        return;
    }
    remember_path(lookups, pending, path);
    complete(lookups, pending, path);
}

void icon_lookups_forget_paths(icon_lookups *lookups)
{
    g_hash_table_remove_all(lookups->paths);
    g_queue_foreach(&lookups->pending, forget_key, NULL);
}

static icon_pending *new_pending(icon_lookups *lookups, const icon_request *request)
{
    icon_pending *pending = g_new0(icon_pending, 1);

    *pending = (icon_pending) {
        .id = ++lookups->next_id,
        .size = request->size,
        .done = request->done,
        .context = request->context,
        .key = g_strdup_printf("%d\t%s\t%s", request->size,
                               request->app_id ? request->app_id : "",
                               request->icon_name ? request->icon_name : ""),
    };
    return pending;
}

static void free_pending(void *data)
{
    icon_pending *pending = data;

    g_free(pending->key);
    g_free(pending->known_path);
    g_free(pending->decode_path);
    g_free(pending);
}

static const char *known_path(icon_lookups *lookups, const char *key)
{
    const char *path = g_hash_table_lookup(lookups->paths, key);

    return path && g_file_test(path, G_FILE_TEST_EXISTS) ? path : NULL;
}

static void remember_path(icon_lookups *lookups, icon_pending *pending, const char *path)
{
    if (!pending->key || !path || !*path) {
        return;
    }
    if (g_hash_table_size(lookups->paths) >= KNOWN_PATHS_MAX) {
        g_hash_table_remove_all(lookups->paths);
    }
    g_hash_table_insert(lookups->paths, g_steal_pointer(&pending->key), g_strdup(path));
}

static void forget_key(void *data, void *unused)
{
    icon_pending *pending = data;

    (void) unused;
    g_clear_pointer(&pending->key, g_free);
}

static void cancel_in(GQueue *queue, void *context)
{
    GList *link = queue->head;

    while (link) {
        GList *next = link->next;
        icon_pending *pending = link->data;
        if (pending->context == context) {
            free_pending(pending);
            g_queue_delete_link(queue, link);
        }
        link = next;
    }
}

static icon_pending *take_pending(icon_lookups *lookups, unsigned id)
{
    for (GList *link = lookups->pending.head; link; link = link->next) {
        icon_pending *pending = link->data;
        if (pending->id == id) {
            g_queue_delete_link(&lookups->pending, link);
            return pending;
        }
    }
    return NULL;
}

static void on_answers_ready(void *self, unsigned flags)
{
    icon_lookups *lookups = self;
    icon_pending *pending;

    (void) flags;
    while ((pending = g_queue_pop_head(&lookups->answered))) {
        complete(lookups, pending, pending->known_path);
    }
}

static void complete(icon_lookups *lookups, icon_pending *pending, const char *path)
{
    cairo_surface_t *icon;
    bool started;

    if (!path || !*path || pending->size <= 0) {
        finish(pending, NULL);
        return;
    }
    icon = icon_cache_lookup(lookups->cache, path, pending->size);
    if (icon) {
        finish(pending, icon);
        cairo_surface_destroy(icon);
        return;
    }
    started = decoding(lookups, path, pending->size);
    pending->decode_path = g_strdup(path);
    g_queue_push_tail(&lookups->decoding, pending);
    if (!started) {
        start_decode(lookups, path, pending->size);
    }
}

static void finish(icon_pending *pending, cairo_surface_t *icon)
{
    pending->done(pending->context, icon);
    free_pending(pending);
}

static bool decoding(const icon_lookups *lookups, const char *path, int size)
{
    for (GList *link = lookups->decoding.head; link; link = link->next) {
        const icon_pending *pending = link->data;
        if (pending->size == size && strcmp(pending->decode_path, path) == 0) {
            return true;
        }
    }
    return false;
}

static void start_decode(icon_lookups *lookups, const char *path, int size)
{
    decode_job *job = g_new(decode_job, 1);
    GTask *task = g_task_new(NULL, lookups->cancel, on_decoded, lookups);

    *job = (decode_job) { g_strdup(path), size };
    g_task_set_task_data(task, job, free_job);
    g_task_run_in_thread(task, decode_in_thread);
    g_object_unref(task);
}

static void decode_in_thread(GTask *task, void *source, void *data, GCancellable *cancel)
{
    const decode_job *job = data;

    (void) source;
    (void) cancel;
    g_task_return_pointer(task, icon_surface_load(job->path, job->size), destroy_surface);
}

static void on_decoded(GObject *source, GAsyncResult *result, void *data)
{
    GTask *task = G_TASK(result);
    icon_lookups *lookups = data;
    const decode_job *job = g_task_get_task_data(task);
    cairo_surface_t *icon;
    icon_pending *pending;

    (void) source;
    if (g_cancellable_is_cancelled(g_task_get_cancellable(task))) {
        return;
    }
    icon = g_task_propagate_pointer(task, NULL);
    if (icon) {
        icon_cache_store(lookups->cache, job->path, job->size, icon);
    }
    while ((pending = take_decoded(lookups, job))) {
        finish(pending, icon);
    }
    destroy_surface(icon);
}

static icon_pending *take_decoded(icon_lookups *lookups, const decode_job *job)
{
    for (GList *link = lookups->decoding.head; link; link = link->next) {
        icon_pending *pending = link->data;
        if (pending->size == job->size && strcmp(pending->decode_path, job->path) == 0) {
            g_queue_delete_link(&lookups->decoding, link);
            return pending;
        }
    }
    return NULL;
}

static void free_job(void *data)
{
    decode_job *job = data;

    g_free(job->path);
    g_free(job);
}

static void destroy_surface(void *surface)
{
    if (surface) {
        cairo_surface_destroy(surface);
    }
}
