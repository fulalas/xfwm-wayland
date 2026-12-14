#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <unistd.h>
#include <wayland-client.h>
#include <wayland-server-core.h>
#include <wlr/backend/headless.h>
#include <wlr/render/allocator.h>
#include <wlr/render/pixman.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_ext_foreign_toplevel_list_v1.h>
#include <wlr/types/wlr_ext_image_capture_source_v1.h>
#include <wlr/types/wlr_ext_image_copy_capture_v1.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_shm.h>

#include "check.h"
#include "ext-foreign-toplevel-list-v1-client-protocol.h"
#include "ext-image-capture-source-v1-client-protocol.h"
#include "ext-image-copy-capture-v1-client-protocol.h"
#include "output/output.h"
#include "render/scaled_surface.h"
#include "render/scene_buffers.h"
#include "toplevel/window_capture_source.h"
#include "xwayland/xwayland.h"

enum {
    FRAME_WIDTH = 120,
    FRAME_HEIGHT = 80,
    SHADOW = 10,
    PUMP_ROUNDS = 50,
};

struct view {
    struct wlr_surface *surface;
    struct wlr_scene_tree *content;
};

typedef struct client {
    struct wl_display *display;
    struct wl_compositor *compositor;
    struct wl_shm *shm;
    struct ext_foreign_toplevel_list_v1 *list;
    struct ext_foreign_toplevel_handle_v1 *toplevel;
    struct ext_foreign_toplevel_image_capture_source_manager_v1 *sources;
    struct ext_image_copy_capture_manager_v1 *copies;
    struct wl_registry *registry;
    struct wl_surface *surface;
    struct wl_buffer *surface_buffer;
    struct ext_image_copy_capture_session_v1 *session;
    struct ext_image_copy_capture_frame_v1 *frame;
    struct wl_buffer *capture_buffer;
    uint32_t width;
    uint32_t height;
    uint32_t format;
    int ready;
    int failed;
} client;

typedef struct fixture {
    struct wl_display *display;
    struct wl_event_loop *loop;
    struct wlr_backend *backend;
    struct wlr_renderer *renderer;
    struct wlr_allocator *allocator;
    compositor server;
    struct wlr_scene *scene;
    view view;
    window_capture_source *source;
    struct wl_listener new_surface;
    struct wl_listener new_request;
    client client;
} fixture;

struct wlr_surface *view_surface(const view *v)
{
    return v->surface;
}

struct wlr_scene_tree *view_content_tree(const view *v)
{
    return v->content;
}

wm_rect view_shown_frame(const view *v)
{
    (void) v;
    return (wm_rect){0, 0, FRAME_WIDTH, FRAME_HEIGHT};
}

struct wlr_scene_tree *view_mirror_frame(view *v, struct wlr_scene_tree *parent)
{
    (void) v;
    (void) parent;
    return NULL;
}

double outputs_max_scale(const outputs *o)
{
    (void) o;
    return 1.0;
}

struct wlr_scene_tree *xwayland_surface_tree(compositor *server, struct wlr_scene_tree *parent,
                                             struct wlr_surface *surface)
{
    (void) server;
    return wlr_scene_subsurface_tree_create(parent, surface);
}

void scaled_surfaces_refit(struct wlr_scene_tree *tree)
{
    (void) tree;
}

void scene_output_send_frame_done_now(struct wlr_scene_output *scene_output)
{
    (void) scene_output;
}

static void require(bool ok, const char *what)
{
    if (!ok) {
        fprintf(stderr, "cannot create %s\n", what);
        abort();
    }
}

static struct wl_buffer *shm_buffer(struct wl_shm *shm, int width, int height, uint32_t format)
{
    int stride = width * 4;
    size_t size = (size_t) stride * (size_t) height;
    int fd = memfd_create("capture-test", MFD_CLOEXEC);
    require(fd >= 0 && ftruncate(fd, (off_t) size) == 0, "shm file");
    void *pixels = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    require(pixels != MAP_FAILED, "shm map");
    memset(pixels, 0xff, size);
    munmap(pixels, size);
    struct wl_shm_pool *pool = wl_shm_create_pool(shm, fd, (int32_t) size);
    struct wl_buffer *buffer = wl_shm_pool_create_buffer(pool, 0, width, height, stride, format);
    wl_shm_pool_destroy(pool);
    close(fd);
    return buffer;
}

static void pump(fixture *f)
{
    for (int i = 0; i < PUMP_ROUNDS; i++) {
        wl_display_flush(f->client.display);
        wl_event_loop_dispatch(f->loop, 0);
        wl_display_flush_clients(f->display);
        if (wl_display_prepare_read(f->client.display) == 0) {
            wl_display_read_events(f->client.display);
        }
        wl_display_dispatch_pending(f->client.display);
    }
}

static void handle_toplevel(void *data, struct ext_foreign_toplevel_list_v1 *list,
                            struct ext_foreign_toplevel_handle_v1 *toplevel)
{
    (void) list;
    ((client *) data)->toplevel = toplevel;
}

static void handle_list_finished(void *data, struct ext_foreign_toplevel_list_v1 *list)
{
    (void) data;
    (void) list;
}

static const struct ext_foreign_toplevel_list_v1_listener list_listener = {
    .toplevel = handle_toplevel,
    .finished = handle_list_finished,
};

static void handle_global(void *data, struct wl_registry *registry, uint32_t name,
                          const char *interface, uint32_t version)
{
    (void) version;
    client *c = data;
    if (strcmp(interface, wl_compositor_interface.name) == 0) {
        c->compositor = wl_registry_bind(registry, name, &wl_compositor_interface, 4);
    } else if (strcmp(interface, wl_shm_interface.name) == 0) {
        c->shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
    } else if (strcmp(interface, ext_foreign_toplevel_list_v1_interface.name) == 0) {
        c->list = wl_registry_bind(registry, name, &ext_foreign_toplevel_list_v1_interface, 1);
        ext_foreign_toplevel_list_v1_add_listener(c->list, &list_listener, c);
    } else if (strcmp(interface,
                      ext_foreign_toplevel_image_capture_source_manager_v1_interface.name) == 0) {
        c->sources = wl_registry_bind(
            registry, name, &ext_foreign_toplevel_image_capture_source_manager_v1_interface, 1);
    } else if (strcmp(interface, ext_image_copy_capture_manager_v1_interface.name) == 0) {
        c->copies =
            wl_registry_bind(registry, name, &ext_image_copy_capture_manager_v1_interface, 1);
    }
}

static void handle_global_remove(void *data, struct wl_registry *registry, uint32_t name)
{
    (void) data;
    (void) registry;
    (void) name;
}

static const struct wl_registry_listener registry_listener = {
    .global = handle_global,
    .global_remove = handle_global_remove,
};

static void frame_transform(void *data, struct ext_image_copy_capture_frame_v1 *frame,
                            uint32_t transform)
{
    (void) data;
    (void) frame;
    (void) transform;
}

static void frame_damage(void *data, struct ext_image_copy_capture_frame_v1 *frame, int32_t x,
                         int32_t y, int32_t width, int32_t height)
{
    (void) data;
    (void) frame;
    (void) x;
    (void) y;
    (void) width;
    (void) height;
}

static void frame_time(void *data, struct ext_image_copy_capture_frame_v1 *frame, uint32_t hi,
                       uint32_t lo, uint32_t nsec)
{
    (void) data;
    (void) frame;
    (void) hi;
    (void) lo;
    (void) nsec;
}

static void frame_ready(void *data, struct ext_image_copy_capture_frame_v1 *frame)
{
    (void) frame;
    ((client *) data)->ready++;
}

static void frame_failed(void *data, struct ext_image_copy_capture_frame_v1 *frame,
                         uint32_t reason)
{
    (void) frame;
    (void) reason;
    ((client *) data)->failed++;
}

static const struct ext_image_copy_capture_frame_v1_listener frame_listener = {
    .transform = frame_transform,
    .damage = frame_damage,
    .presentation_time = frame_time,
    .ready = frame_ready,
    .failed = frame_failed,
};

static void session_buffer_size(void *data, struct ext_image_copy_capture_session_v1 *session,
                                uint32_t width, uint32_t height)
{
    (void) session;
    client *c = data;
    c->width = width;
    c->height = height;
}

static void session_shm_format(void *data, struct ext_image_copy_capture_session_v1 *session,
                               uint32_t format)
{
    (void) session;
    ((client *) data)->format = format;
}

static void session_dmabuf_device(void *data, struct ext_image_copy_capture_session_v1 *session,
                                  struct wl_array *device)
{
    (void) data;
    (void) session;
    (void) device;
}

static void session_dmabuf_format(void *data, struct ext_image_copy_capture_session_v1 *session,
                                  uint32_t format, struct wl_array *modifiers)
{
    (void) data;
    (void) session;
    (void) format;
    (void) modifiers;
}

static void session_done(void *data, struct ext_image_copy_capture_session_v1 *session)
{
    client *c = data;
    if (c->frame != NULL) {
        return;
    }
    c->capture_buffer = shm_buffer(c->shm, (int) c->width, (int) c->height, c->format);
    c->frame = ext_image_copy_capture_session_v1_create_frame(session);
    ext_image_copy_capture_frame_v1_add_listener(c->frame, &frame_listener, c);
    ext_image_copy_capture_frame_v1_attach_buffer(c->frame, c->capture_buffer);
    ext_image_copy_capture_frame_v1_damage_buffer(c->frame, 0, 0, (int32_t) c->width,
                                                  (int32_t) c->height);
    ext_image_copy_capture_frame_v1_capture(c->frame);
}

static void session_stopped(void *data, struct ext_image_copy_capture_session_v1 *session)
{
    (void) data;
    (void) session;
}

static const struct ext_image_copy_capture_session_v1_listener session_listener = {
    .buffer_size = session_buffer_size,
    .shm_format = session_shm_format,
    .dmabuf_device = session_dmabuf_device,
    .dmabuf_format = session_dmabuf_format,
    .done = session_done,
    .stopped = session_stopped,
};

static void handle_new_surface(struct wl_listener *listener, void *data)
{
    fixture *f = wl_container_of(listener, f, new_surface);
    f->view.surface = data;
}

static void handle_new_request(struct wl_listener *listener, void *data)
{
    fixture *f = wl_container_of(listener, f, new_request);
    struct wlr_ext_foreign_toplevel_image_capture_source_manager_v1_request *request = data;
    if (f->source == NULL) {
        f->source = window_capture_source_create(&f->server, &f->view, 1);
    }
    wlr_ext_foreign_toplevel_image_capture_source_manager_v1_request_accept(
        request, f->source != NULL ? window_capture_source_base(f->source) : NULL);
}

static void repaint(fixture *f)
{
    wl_surface_damage_buffer(f->client.surface, 0, 0, INT32_MAX, INT32_MAX);
    wl_surface_commit(f->client.surface);
    pump(f);
}

static void setup(fixture *f, int shadow)
{
    memset(f, 0, sizeof(*f));
    f->display = wl_display_create();
    require(f->display != NULL, "display");
    f->loop = wl_display_get_event_loop(f->display);
    f->backend = wlr_headless_backend_create(f->loop);
    f->renderer = wlr_pixman_renderer_create();
    require(f->backend != NULL && f->renderer != NULL, "backend and renderer");
    f->allocator = wlr_allocator_autocreate(f->backend, f->renderer);
    require(f->allocator != NULL, "allocator");
    f->server.display = f->display;
    f->server.loop = f->loop;
    f->server.renderer = f->renderer;
    f->server.allocator = f->allocator;
    wl_signal_init(&f->server.view_events.changed);
    struct wlr_compositor *wlr_compositor = wlr_compositor_create(f->display, 6, f->renderer);
    require(wlr_compositor != NULL &&
                wlr_shm_create_with_renderer(f->display, 1, f->renderer) != NULL,
            "compositor globals");
    f->new_surface.notify = handle_new_surface;
    wl_signal_add(&wlr_compositor->events.new_surface, &f->new_surface);
    struct wlr_ext_foreign_toplevel_list_v1 *list =
        wlr_ext_foreign_toplevel_list_v1_create(f->display, 1);
    struct wlr_ext_foreign_toplevel_image_capture_source_manager_v1 *sources =
        wlr_ext_foreign_toplevel_image_capture_source_manager_v1_create(f->display, 1);
    require(list != NULL && sources != NULL &&
                wlr_ext_image_copy_capture_manager_v1_create(f->display, 1) != NULL,
            "capture globals");
    f->new_request.notify = handle_new_request;
    wl_signal_add(&sources->events.new_request, &f->new_request);
    struct wlr_ext_foreign_toplevel_handle_v1_state state = {.title = "app", .app_id = "app"};
    require(wlr_ext_foreign_toplevel_handle_v1_create(list, &state) != NULL, "toplevel");

    int fds[2];
    require(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds) == 0, "socket pair");
    require(wl_client_create(f->display, fds[0]) != NULL, "server client");
    client *c = &f->client;
    c->display = wl_display_connect_to_fd(fds[1]);
    require(c->display != NULL, "client");
    c->registry = wl_display_get_registry(c->display);
    wl_registry_add_listener(c->registry, &registry_listener, c);
    pump(f);
    require(c->compositor != NULL && c->shm != NULL && c->toplevel != NULL && c->sources != NULL &&
                c->copies != NULL,
            "client globals");
    c->surface = wl_compositor_create_surface(c->compositor);
    pump(f);
    require(f->view.surface != NULL, "surface");

    f->scene = wlr_scene_create();
    f->view.content = wlr_scene_tree_create(&f->scene->tree);
    struct wlr_scene_tree *surface_tree =
        wlr_scene_subsurface_tree_create(f->view.content, f->view.surface);
    require(f->scene != NULL && f->view.content != NULL && surface_tree != NULL, "scene");
    wlr_scene_node_set_position(&surface_tree->node, -shadow, -shadow);
    c->surface_buffer = shm_buffer(c->shm, FRAME_WIDTH + 2 * shadow, FRAME_HEIGHT + 2 * shadow,
                                   WL_SHM_FORMAT_ARGB8888);
    wl_surface_attach(c->surface, c->surface_buffer, 0, 0);
    repaint(f);
    wlr_surface_map(f->view.surface);
}

static void client_destroy(client *c)
{
    if (c->frame != NULL) {
        ext_image_copy_capture_frame_v1_destroy(c->frame);
    }
    if (c->capture_buffer != NULL) {
        wl_buffer_destroy(c->capture_buffer);
    }
    if (c->session != NULL) {
        ext_image_copy_capture_session_v1_destroy(c->session);
    }
    wl_surface_destroy(c->surface);
    wl_buffer_destroy(c->surface_buffer);
    ext_image_copy_capture_manager_v1_destroy(c->copies);
    ext_foreign_toplevel_image_capture_source_manager_v1_destroy(c->sources);
    ext_foreign_toplevel_handle_v1_destroy(c->toplevel);
    ext_foreign_toplevel_list_v1_destroy(c->list);
    wl_shm_destroy(c->shm);
    wl_compositor_destroy(c->compositor);
    wl_registry_destroy(c->registry);
    wl_display_disconnect(c->display);
}

static void teardown(fixture *f)
{
    client_destroy(&f->client);
    wl_display_destroy_clients(f->display);
    if (f->source != NULL) {
        window_capture_source_destroy(f->source);
    }
    wlr_scene_node_destroy(&f->scene->tree.node);
    wl_list_remove(&f->new_surface.link);
    wl_list_remove(&f->new_request.link);
    wlr_allocator_destroy(f->allocator);
    wlr_renderer_destroy(f->renderer);
    wlr_backend_destroy(f->backend);
    wl_display_destroy(f->display);
}

static void start_capture(fixture *f)
{
    client *c = &f->client;
    struct ext_image_capture_source_v1 *source =
        ext_foreign_toplevel_image_capture_source_manager_v1_create_source(c->sources,
                                                                           c->toplevel);
    c->session = ext_image_copy_capture_manager_v1_create_session(c->copies, source, 0);
    ext_image_copy_capture_session_v1_add_listener(c->session, &session_listener, c);
    ext_image_capture_source_v1_destroy(source);
    pump(f);
}

static void check_capture(int shadow)
{
    fixture f;
    setup(&f, shadow);
    start_capture(&f);
    repaint(&f);
    CHECK_INT_EQ(FRAME_WIDTH, (int) f.client.width);
    CHECK_INT_EQ(FRAME_HEIGHT, (int) f.client.height);
    CHECK_INT_EQ(0, f.client.failed);
    CHECK_INT_EQ(1, f.client.ready);
    teardown(&f);
}

static void test_window_with_shadow_is_copied(void)
{
    check_capture(SHADOW);
}

static void test_window_exactly_filling_the_capture_is_copied(void)
{
    check_capture(0);
}

int main(void)
{
    const check_case cases[] = {
        {"window_with_shadow_is_copied", test_window_with_shadow_is_copied},
        {"window_exactly_filling_the_capture_is_copied",
         test_window_exactly_filling_the_capture_is_copied},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
