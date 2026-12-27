#include <libintl.h>
#include <stdio.h>
#include <strings.h>
#include <unistd.h>
#include <wlr/xwayland/xwayland.h>

#include "x11_emulated_mode.h"
#include "x11_motif.h"
#include "output/output.h"
#include "x11_scale.h"
#include "xwayland_shell_private.h"
#include "xwayland_view_private.h"

enum {
    READ_MOTIF,
    READ_STRUT,
    READ_MACHINE,
    READ_TIME_WINDOW,
    READ_USER_TIME,
    READ_OPACITY_LOCK,
    READ_TRANSIENT_FOR,
    READ_EMULATED,
    READ_DESKTOP,
    READ_COUNT,
};

static const char XFWM4_DOMAIN[] = "xfwm4";

typedef struct window_properties {
    xcb_window_t window;
    uint32_t motif[X11_MOTIF_HINT_WORDS];
    uint32_t sides[OLD_STRUT_SIDES];
    uint32_t time_window;
    uint32_t user_time;
    uint32_t locked;
    uint32_t transient_for;
    uint32_t emulated[X11_EMULATED_MODE_WORDS];
    uint32_t desktop;
    char machine[REMOTE_HOST_MAX];
    x11_read reads[READ_COUNT];
} window_properties;

static void prepare_reads(window_properties *properties, const x11_link *link);
static x11_property property_of(xcb_window_t window, xcb_atom_t atom);
static x11_read cardinals(x11_property property, uint32_t *values, uint32_t size);
static uint32_t read_cardinals(const xwayland_view *xv, x11_atom_id atom, uint32_t *values,
                               uint32_t size);
static void apply_motif(xwayland_view *xv, const uint32_t *hints, uint32_t count);
static void apply_old_strut(xwayland_view *xv, const uint32_t *sides, uint32_t count);
static void apply_remote_host(xwayland_view *xv, const char *machine);
static void apply_user_time(xwayland_view *xv, const x11_link *link, const x11_read *reads);
static bool is_group_transient(const x11_link *link, const xwayland_view *xv, const x11_read *read);
static bool monitor_origin(const xwayland_view *xv, wm_point *origin);

void xwayland_view_read_properties(xwayland_view *xv)
{
    const x11_link *link = &xv->server->xwayland->link;
    window_properties properties = {.window = xv->xsurface->window_id};
    const x11_read *reads = properties.reads;
    prepare_reads(&properties, link);
    x11_shape_query shape = x11_link_request_shape(link, properties.window);
    x11_link_read(link, properties.reads, READ_COUNT);
    xv->shaped = x11_link_collect_shape(link, &shape);
    apply_motif(xv, properties.motif, reads[READ_MOTIF].count);
    apply_old_strut(xv, properties.sides, reads[READ_STRUT].count);
    apply_remote_host(xv, properties.machine);
    apply_user_time(xv, link, reads);
    xv->opacity_locked = reads[READ_OPACITY_LOCK].count == 1;
    xv->requested_desktop = reads[READ_DESKTOP].count == 1 ? ewmh_parse_desktop(properties.desktop)
                                                           : (ewmh_desktop){EWMH_DESKTOP_NONE, 0};
    xv->transient_for_group = is_group_transient(link, xv, &reads[READ_TRANSIENT_FOR]);
    xv->emulated_x =
        xwayland_view_pick_emulated_mode(xv, properties.emulated, reads[READ_EMULATED].count);
}

void xwayland_view_refresh_motif(xwayland_view *xv)
{
    uint32_t motif[X11_MOTIF_HINT_WORDS];
    apply_motif(xv, motif, read_cardinals(xv, ATOM_MOTIF_WM_HINTS, motif, X11_MOTIF_HINT_WORDS));
    wm_window *window = xwayland_view_window(xv);
    if (window != NULL) {
        wm_window_set_capabilities(xv->server->desktop, window, xv->motif_capabilities);
    }
}

void xwayland_view_read_old_strut(xwayland_view *xv)
{
    uint32_t sides[OLD_STRUT_SIDES];
    apply_old_strut(xv, sides, read_cardinals(xv, ATOM_NET_WM_STRUT, sides, OLD_STRUT_SIDES));
}

void xwayland_view_read_emulated_mode(xwayland_view *xv)
{
    uint32_t words[X11_EMULATED_MODE_WORDS];
    uint32_t count = read_cardinals(xv, ATOM_XWAYLAND_RANDR_EMU_MONITOR_RECTS, words,
                                    X11_EMULATED_MODE_WORDS);
    wm_rect rect = xwayland_view_pick_emulated_mode(xv, words, count);
    if (!wm_rect_equals(&rect, &xv->emulated_x)) {
        xv->emulated_x = rect;
        xwayland_view_apply_fullscreen_area(xv);
    }
}

wm_rect xwayland_view_pick_emulated_mode(const xwayland_view *xv, const uint32_t *words,
                                         uint32_t count)
{
    wm_point monitor;
    if (!monitor_origin(xv, &monitor)) {
        return (wm_rect){0, 0, 0, 0};
    }
    return x11_emulated_mode_pick(words, count, monitor);
}

void xwayland_view_apply_fullscreen_area(xwayland_view *xv)
{
    wm_window *window = xwayland_view_window(xv);
    if (window == NULL) {
        return;
    }
    wm_point monitor;
    if (!monitor_origin(xv, &monitor) || monitor.x != xv->emulated_x.x ||
        monitor.y != xv->emulated_x.y) {
        xv->emulated_x = (wm_rect){0, 0, 0, 0};
    }
    wm_rect area = x11_scale_rect_from_x(xwayland_view_scale(xv), xv->emulated_x);
    wm_window_set_fullscreen_area(xv->server->desktop, window,
                                  wm_rect_is_empty(&area) ? NULL : &area);
}

static bool monitor_origin(const xwayland_view *xv, wm_point *origin)
{
    double scale = xwayland_view_scale(xv);
    wm_rect logical = x11_scale_rect_from_x(scale, xv->known_x);
    output *o = outputs_for_rect(xv->server->outputs, &logical);
    if (o == NULL) {
        return false;
    }
    wm_rect monitor = x11_scale_rect_to_x(scale, output_full(o));
    *origin = (wm_point){monitor.x, monitor.y};
    return true;
}

char *xwayland_view_remote_title(const xwayland_view *xv)
{
    if (xv->remote_host[0] == '\0') {
        return NULL;
    }
    const char *title = xv->xsurface->title != NULL ? xv->xsurface->title : "";
    char *text = NULL;
    if (asprintf(&text, dgettext(XFWM4_DOMAIN, "%s (on %s)"), title, xv->remote_host) < 0) {
        return NULL;
    }
    return text;
}

static void prepare_reads(window_properties *p, const x11_link *link)
{
    xcb_window_t window = p->window;
    x11_read *reads = p->reads;
    reads[READ_MOTIF] = cardinals(property_of(window, x11_link_atom(link, ATOM_MOTIF_WM_HINTS)),
                                  p->motif, X11_MOTIF_HINT_WORDS);
    reads[READ_STRUT] = cardinals(property_of(window, x11_link_atom(link, ATOM_NET_WM_STRUT)),
                                  p->sides, OLD_STRUT_SIDES);
    reads[READ_MACHINE] = (x11_read){property_of(window, XCB_ATOM_WM_CLIENT_MACHINE),
                                     X11_READ_TEXT, p->machine, sizeof(p->machine), 0};
    reads[READ_TIME_WINDOW] = cardinals(
        property_of(window, x11_link_atom(link, ATOM_NET_WM_USER_TIME_WINDOW)), &p->time_window, 1);
    reads[READ_USER_TIME] = cardinals(
        property_of(window, x11_link_atom(link, ATOM_NET_WM_USER_TIME)), &p->user_time, 1);
    reads[READ_OPACITY_LOCK] = cardinals(
        property_of(window, x11_link_atom(link, ATOM_NET_WM_WINDOW_OPACITY_LOCKED)), &p->locked, 1);
    reads[READ_TRANSIENT_FOR] =
        cardinals(property_of(window, XCB_ATOM_WM_TRANSIENT_FOR), &p->transient_for, 1);
    reads[READ_EMULATED] = cardinals(
        property_of(window, x11_link_atom(link, ATOM_XWAYLAND_RANDR_EMU_MONITOR_RECTS)),
        p->emulated, X11_EMULATED_MODE_WORDS);
    reads[READ_DESKTOP] =
        cardinals(property_of(window, x11_link_atom(link, ATOM_NET_WM_DESKTOP)), &p->desktop, 1);
}

static x11_property property_of(xcb_window_t window, xcb_atom_t atom)
{
    return (x11_property){window, atom, XCB_ATOM_ANY};
}

static x11_read cardinals(x11_property property, uint32_t *values, uint32_t size)
{
    return (x11_read){property, X11_READ_CARDINALS, values, size, 0};
}

static uint32_t read_cardinals(const xwayland_view *xv, x11_atom_id atom, uint32_t *values,
                               uint32_t size)
{
    const x11_link *link = &xv->server->xwayland->link;
    x11_property property = property_of(xv->xsurface->window_id, x11_link_atom(link, atom));
    x11_read read = cardinals(property, values, size);
    x11_link_read(link, &read, 1);
    return read.count;
}

static void apply_motif(xwayland_view *xv, const uint32_t *hints, uint32_t count)
{
    xv->motif_capabilities = x11_motif_capabilities(hints, count);
    if (xv->shaped) {
        xv->motif_capabilities &= ~(uint32_t) WM_CAP_DECORATED;
    }
}

static void apply_old_strut(xwayland_view *xv, const uint32_t *sides, uint32_t count)
{
    xv->has_old_strut = count == OLD_STRUT_SIDES;
    if (xv->has_old_strut) {
        xv->old_strut = (xcb_ewmh_wm_strut_partial_t){
            .left = sides[0], .right = sides[1], .top = sides[2], .bottom = sides[3],
            .left_end_y = INT32_MAX, .right_end_y = INT32_MAX,
            .top_end_x = INT32_MAX, .bottom_end_x = INT32_MAX,
        };
    }
}

static void apply_remote_host(xwayland_view *xv, const char *machine)
{
    char local[REMOTE_HOST_MAX] = "";
    bool remote = machine[0] != '\0' && gethostname(local, sizeof(local) - 1) == 0 &&
                  strcasecmp(machine, local) != 0;
    snprintf(xv->remote_host, sizeof(xv->remote_host), "%s", remote ? machine : "");
}

static void apply_user_time(xwayland_view *xv, const x11_link *link, const x11_read *reads)
{
    x11_read time = reads[READ_USER_TIME];
    if (reads[READ_TIME_WINDOW].count == 1) {
        time.property.window = *(const uint32_t *) reads[READ_TIME_WINDOW].data;
        x11_link_read(link, &time, 1);
    }
    xv->has_user_time = time.count == 1;
    xv->user_time = xv->has_user_time ? *(const uint32_t *) time.data : 0;
}

static bool is_group_transient(const x11_link *link, const xwayland_view *xv, const x11_read *read)
{
    xcb_connection_t *connection = x11_link_connection(link);
    xcb_window_t group;
    if (read->count != 1 || !xwayland_window_group_of(xv->xsurface, &group) || connection == NULL) {
        return false;
    }
    uint32_t transient_for = *(const uint32_t *) read->data;
    return transient_for == XCB_NONE || transient_for == x11_link_root(connection);
}
