/*
        This program is free software; you can redistribute it and/or modify
        it under the terms of the GNU General Public License as published by
        the Free Software Foundation; either version 2, or (at your option)
        any later version.

        This program is distributed in the hope that it will be useful,
        but WITHOUT ANY WARRANTY; without even the implied warranty of
        MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
        GNU General Public License for more details.

        You should have received a copy of the GNU General Public License
        along with this program; if not, write to the Free Software
        Foundation, Inc., Inc., 51 Franklin Street, Fifth Floor, Boston,
        MA 02110-1301, USA.
 */

#include <string.h>
#include <glib.h>

#include "mysvgparse.h"
#include "mysvgsnap.h"

typedef struct
{
    SvgAxis axis[2];
}
Layout;

typedef struct
{
    gdouble x;
    gdouble y;
    gdouble width;
    gdouble height;
}
Box;

typedef struct
{
    const gchar *start;
    const gchar *end;
    gboolean is_rect;
}
Shape;

typedef struct
{
    const gchar *name;
    const gchar *tag;
    const gchar *end;
}
TagScan;

typedef struct
{
    TagScan rect;
    TagScan path;
}
ShapeScan;

typedef struct
{
    const Layout *layout;
    const gchar *pattern;
    const gchar *arg;
    GString *out;
    gboolean relative;
    gboolean moving;
    gdouble cur[2];
    gdouble seg[2];
    gdouble start[2];
}
PathState;

static gboolean has_group_transform (const gchar *);
static void layout_collect (Layout *, const gchar *, const SvgCanvas *);
static void collect_spans (const gchar *, GArray **);
static void add_box_spans (GArray **, const Box *);
static void layout_free (Layout *);
static gchar *layout_apply (const Layout *, const gchar *);
static void tag_scan_start (TagScan *, const gchar *, const gchar *);
static void tag_scan_update (TagScan *, const gchar *);
static gboolean next_shape (ShapeScan *, const gchar *, Shape *);
static void rewrite_shape (GString *, const Layout *, const Shape *);
static gboolean rewrite_rect (GString *, const Layout *, GArray *);
static gboolean rewrite_path (GString *, const Layout *, GArray *);
static gboolean rect_geometry (GArray *, Box *);
static gboolean is_crisp (GArray *);
static Box map_box (const Layout *, const Box *);
static gchar *map_path (const Layout *, const gchar *);
static const gchar *map_token (PathState *, const gchar *);
static const gchar *map_command (PathState *, const gchar *);
static const gchar *map_number (PathState *, const gchar *);
static gchar next_arg (PathState *);
static const gchar *map_flag (PathState *, const gchar *);
static const gchar *map_value (PathState *, gchar, const gchar *);
static void append_number_attr (GString *, const gchar *, gdouble);
static void append_number (GString *, gdouble);

gchar *
svgSnap (const gchar *data, const SvgCanvas *canvas)
{
    Layout layout;
    gchar *snapped;

    if (has_group_transform (data))
    {
        return g_strdup (data);
    }
    layout_collect (&layout, data, canvas);
    snapped = layout_apply (&layout, data);
    layout_free (&layout);

    return snapped;
}

static gboolean
has_group_transform (const gchar *data)
{
    const gchar *tag, *end;
    GArray *attrs;
    gboolean found;

    found = FALSE;
    for (tag = data; !found && (tag = svgNextElement (tag, &end)); tag = end)
    {
        if (svgTagIs (tag, "<rect") || svgTagIs (tag, "<path"))
        {
            continue;
        }
        attrs = svgTagAttrs (tag, end);
        found = svgAttrGet (attrs, "transform") != NULL;
        svgAttrsFree (attrs);
    }
    return found;
}

static void
layout_collect (Layout *layout, const gchar *data, const SvgCanvas *canvas)
{
    GArray *spans[2];

    spans[0] = g_array_new (FALSE, FALSE, sizeof (SvgSpan));
    spans[1] = g_array_new (FALSE, FALSE, sizeof (SvgSpan));
    collect_spans (data, spans);
    svgAxisBuild (&layout->axis[0], spans[0], &canvas->x);
    svgAxisBuild (&layout->axis[1], spans[1], &canvas->y);
    g_array_free (spans[0], TRUE);
    g_array_free (spans[1], TRUE);
}

static void
collect_spans (const gchar *data, GArray **spans)
{
    const gchar *p, *tag, *end;
    GArray *attrs;
    Box box;

    p = data;
    while ((tag = svgNextTag (p, "<rect", &end)))
    {
        attrs = svgTagAttrs (tag, end);
        if (*(end - 1) == '/' && rect_geometry (attrs, &box))
        {
            add_box_spans (spans, &box);
        }
        svgAttrsFree (attrs);
        p = end + 1;
    }
}

static void
add_box_spans (GArray **spans, const Box *box)
{
    SvgSpan span;

    span.pos = box->x;
    span.len = box->width;
    g_array_append_val (spans[0], span);
    span.pos = box->y;
    span.len = box->height;
    g_array_append_val (spans[1], span);
}

static void
layout_free (Layout *layout)
{
    svgAxisFree (&layout->axis[0]);
    svgAxisFree (&layout->axis[1]);
}

static gchar *
layout_apply (const Layout *layout, const gchar *data)
{
    GString *out;
    const gchar *p;
    ShapeScan scan;
    Shape shape;

    out = g_string_new (NULL);
    p = data;
    tag_scan_start (&scan.rect, "<rect", p);
    tag_scan_start (&scan.path, "<path", p);
    while (next_shape (&scan, p, &shape))
    {
        g_string_append_len (out, p, shape.start - p);
        rewrite_shape (out, layout, &shape);
        p = shape.end + 1;
    }
    g_string_append (out, p);

    return g_string_free (out, FALSE);
}

static void
tag_scan_start (TagScan *scan, const gchar *name, const gchar *p)
{
    scan->name = name;
    scan->tag = svgNextTag (p, name, &scan->end);
}

static void
tag_scan_update (TagScan *scan, const gchar *p)
{
    if (scan->tag && scan->tag < p)
    {
        scan->tag = svgNextTag (p, scan->name, &scan->end);
    }
}

static gboolean
next_shape (ShapeScan *scan, const gchar *p, Shape *shape)
{
    const TagScan *rect, *path;

    tag_scan_update (&scan->rect, p);
    tag_scan_update (&scan->path, p);
    rect = &scan->rect;
    path = &scan->path;
    if (!rect->tag && !path->tag)
    {
        return FALSE;
    }
    shape->is_rect = rect->tag && (!path->tag || rect->tag < path->tag);
    shape->start = shape->is_rect ? rect->tag : path->tag;
    shape->end = shape->is_rect ? rect->end : path->end;
    return TRUE;
}

static void
rewrite_shape (GString *out, const Layout *layout, const Shape *shape)
{
    GArray *attrs;
    gboolean closed, done;

    closed = (*(shape->end - 1) == '/');
    attrs = svgTagAttrs (shape->start, closed ? shape->end - 1 : shape->end);
    if (shape->is_rect)
    {
        done = closed && rewrite_rect (out, layout, attrs);
    }
    else
    {
        done = rewrite_path (out, layout, attrs);
    }
    svgAttrsFree (attrs);
    if (!done)
    {
        g_string_append_len (out, shape->start, shape->end - shape->start + 1);
        return;
    }
    g_string_append (out, closed ? "/>" : ">");
}

static gboolean
rewrite_rect (GString *out, const Layout *layout, GArray *attrs)
{
    static const gchar *const skip[] = { "x", "y", "width", "height", NULL };
    Box box;

    if (!rect_geometry (attrs, &box))
    {
        return FALSE;
    }
    box = map_box (layout, &box);
    g_string_append (out, "<rect");
    svgAppendAttrs (out, attrs, skip);
    append_number_attr (out, "x", box.x);
    append_number_attr (out, "y", box.y);
    append_number_attr (out, "width", box.width);
    append_number_attr (out, "height", box.height);

    return TRUE;
}

static gboolean
rewrite_path (GString *out, const Layout *layout, GArray *attrs)
{
    static const gchar *const skip[] = { "d", NULL };
    const gchar *d;
    gchar *mapped;

    d = svgAttrGet (attrs, "d");
    if (!d || svgAttrGet (attrs, "transform") || !(mapped = map_path (layout, d)))
    {
        return FALSE;
    }
    g_string_append (out, "<path");
    svgAppendAttrs (out, attrs, skip);
    g_string_append_printf (out, " d=\"%s\"", mapped);
    g_free (mapped);

    return TRUE;
}

static gboolean
rect_geometry (GArray *attrs, Box *box)
{
    if (!is_crisp (attrs))
    {
        return FALSE;
    }
    return svgAttrNumber (attrs, "x", &box->x) && svgAttrNumber (attrs, "y", &box->y) &&
           svgAttrNumber (attrs, "width", &box->width) && svgAttrNumber (attrs, "height", &box->height) &&
           box->width > 0 && box->height > 0 && !svgAttrGet (attrs, "transform");
}

static gboolean
is_crisp (GArray *attrs)
{
    const gchar *render, *style;

    render = svgAttrGet (attrs, "shape-rendering");
    style = svgAttrGet (attrs, "style");
    return (render && !strcmp (render, "crispEdges")) || (style && strstr (style, "crispEdges"));
}

static Box
map_box (const Layout *layout, const Box *box)
{
    Box mapped;

    mapped.x = svgAxisMap (&layout->axis[0], box->x);
    mapped.y = svgAxisMap (&layout->axis[1], box->y);
    mapped.width = svgAxisMap (&layout->axis[0], box->x + box->width) - mapped.x;
    mapped.height = svgAxisMap (&layout->axis[1], box->y + box->height) - mapped.y;

    return mapped;
}

static gchar *
map_path (const Layout *layout, const gchar *d)
{
    PathState state = { .layout = layout };
    const gchar *p;

    state.out = g_string_new (NULL);
    p = d;
    while (p && *p)
    {
        p = map_token (&state, p);
    }
    if (!p)
    {
        g_string_free (state.out, TRUE);
        return NULL;
    }
    return g_string_free (state.out, FALSE);
}

static const gchar *
map_token (PathState *state, const gchar *p)
{
    if (g_ascii_isspace (*p) || *p == ',')
    {
        return p + 1;
    }
    if (g_ascii_isalpha (*p))
    {
        return map_command (state, p);
    }
    return map_number (state, p);
}

static const gchar *
map_command (PathState *state, const gchar *p)
{
    static const gchar commands[] = "MLHVCSQTAZ";
    static const gchar *const patterns[] = { "xy", "xy", "x", "y", "xyxyxy", "xyxy", "xyxy", "xy", "nnnffxy", "" };
    const gchar *c;

    c = strchr (commands, g_ascii_toupper (*p));
    if (!c)
    {
        return NULL;
    }
    state->pattern = state->arg = patterns[c - commands];
    state->relative = g_ascii_islower (*p);
    state->moving = (*c == 'M');
    if (*c == 'Z')
    {
        state->cur[0] = state->start[0];
        state->cur[1] = state->start[1];
    }
    state->seg[0] = state->cur[0];
    state->seg[1] = state->cur[1];
    g_string_append_c (state->out, *c);

    return p + 1;
}

static const gchar *
map_number (PathState *state, const gchar *p)
{
    gchar arg;

    if (!state->pattern || !*state->pattern)
    {
        return NULL;
    }
    arg = next_arg (state);
    if (!g_ascii_isalpha (state->out->str[state->out->len - 1]))
    {
        g_string_append_c (state->out, ' ');
    }
    if (arg == 'f')
    {
        return map_flag (state, p);
    }
    return map_value (state, arg, p);
}

static gchar
next_arg (PathState *state)
{
    if (!*state->arg)
    {
        state->arg = state->pattern;
        state->seg[0] = state->cur[0];
        state->seg[1] = state->cur[1];
    }
    return *state->arg++;
}

static const gchar *
map_flag (PathState *state, const gchar *p)
{
    if (*p != '0' && *p != '1')
    {
        return NULL;
    }
    g_string_append_c (state->out, *p);

    return p + 1;
}

static const gchar *
map_value (PathState *state, gchar arg, const gchar *p)
{
    gchar *end;
    gdouble v;

    v = g_ascii_strtod (p, &end);
    if (end == p)
    {
        return NULL;
    }
    if (arg != 'n')
    {
        if (state->relative)
        {
            v += state->seg[arg == 'y'];
        }
        state->cur[arg == 'y'] = v;
        if (state->moving && !*state->arg)
        {
            state->start[0] = state->cur[0];
            state->start[1] = state->cur[1];
            state->moving = FALSE;
        }
        v = svgAxisMap (&state->layout->axis[arg == 'y'], v);
    }
    append_number (state->out, v);

    return end;
}

static void
append_number_attr (GString *out, const gchar *name, gdouble v)
{
    g_string_append_printf (out, " %s=\"", name);
    append_number (out, v);
    g_string_append_c (out, '"');
}

static void
append_number (GString *out, gdouble v)
{
    gchar buf[G_ASCII_DTOSTR_BUF_SIZE];

    g_string_append (out, g_ascii_dtostr (buf, sizeof (buf), v));
}
