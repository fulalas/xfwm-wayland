#include "theme_image.h"

#include <stdint.h>
#include <string.h>

#include <glib.h>

#include "image_limits.h"
#include "mysvg.h"

static const char *const overlay_extensions[] = { "png", "gif", "jpg", "bmp" };
static const char *const raster_extensions[] = { "xpm", "png", "gif", "jpg", "bmp" };
static const char *const piece_suffixes[] = { "-active", "-inactive", "-prelight", "-pressed",
                                              "-stretch" };
static const char svg_extension[] = "svg";

enum {
    OPAQUE = 0xFF,
    SVG_KEEP_ALPHA = 0xE0,
    RED_SHIFT = 16,
    GREEN_SHIFT = 8,
    ALPHA_SHIFT = 24,
    RGBA_CHANNELS = 4,
    RED_CHANNEL = 0,
    GREEN_CHANNEL = 1,
    BLUE_CHANNEL = 2,
    ALPHA_CHANNEL = 3,
};

static bool is_piece(const char *file, const char *dot);
static bool is_raster(const char *extension);
static bool has_svg_twin(const char *dir, const char *file, const char *dot);
static cairo_surface_t *load_bitmap(const theme_image_source *source, const char *name);
static cairo_surface_t *load_svg(const theme_image_source *source, const char *name);
static xfwmColorSymbol *svg_colors(const xpm_symbols *symbols);
static void cut_out_surface(cairo_surface_t *surface);
static uint32_t cut_out_svg_pixel(uint32_t pixel);
static uint32_t unpremultiply(uint32_t pixel, uint32_t alpha, int shift);
static cairo_surface_t *surface_from_pixbuf(const GdkPixbuf *pixbuf);
static GdkPixbuf *load_xpm(const theme_image_source *source, const char *name);
static GdkPixbuf *load_overlay(const char *dir, const char *name);
static GdkPixbuf *load_overlay_file(const char *path);
static GdkPixbuf *compose(GdkPixbuf *base, GdkPixbuf *overlay);
static void copy_row(const GdkPixbuf *pixbuf, int y, uint32_t *dest);
static uint32_t cut_out_pixel(const guchar *pixel, int channels);

bool appearance_theme_images_scalable(const char *dir)
{
    GDir *entries = g_dir_open(dir, 0, NULL);
    bool has_svg = false;
    bool twins = true;

    for (const char *file; twins && entries != NULL && (file = g_dir_read_name(entries));) {
        const char *dot = strrchr(file, '.');
        if (dot == NULL || !is_piece(file, dot)) {
            continue;
        }
        if (strcmp(dot + 1, svg_extension) == 0) {
            has_svg = true;
        } else if (is_raster(dot + 1)) {
            twins = has_svg_twin(dir, file, dot);
        }
    }
    if (entries != NULL) {
        g_dir_close(entries);
    }
    return has_svg && twins;
}

static bool is_piece(const char *file, const char *dot)
{
    size_t length = (size_t) (dot - file);

    for (size_t i = 0; i < G_N_ELEMENTS(piece_suffixes); i++) {
        size_t suffix = strlen(piece_suffixes[i]);
        if (length >= suffix && strncmp(dot - suffix, piece_suffixes[i], suffix) == 0) {
            return true;
        }
    }
    return false;
}

static bool is_raster(const char *extension)
{
    for (size_t i = 0; i < G_N_ELEMENTS(raster_extensions); i++) {
        if (strcmp(extension, raster_extensions[i]) == 0) {
            return true;
        }
    }
    return false;
}

static bool has_svg_twin(const char *dir, const char *file, const char *dot)
{
    char *svg = g_strdup_printf("%.*s.%s", (int) (dot - file), file, svg_extension);
    char *path = g_build_filename(dir, svg, NULL);
    bool found = g_file_test(path, G_FILE_TEST_IS_REGULAR);

    g_free(path);
    g_free(svg);
    return found;
}

cairo_surface_t *appearance_theme_image_load(const theme_image_source *source, const char *name)
{
    cairo_surface_t *svg = source->scale > 0.0 ? load_svg(source, name) : NULL;

    return svg != NULL ? svg : load_bitmap(source, name);
}

static cairo_surface_t *load_bitmap(const theme_image_source *source, const char *name)
{
    GdkPixbuf *base = load_xpm(source, name);
    GdkPixbuf *image = compose(base, load_overlay(source->dir, name));

    if (image == NULL) {
        return NULL;
    }
    cairo_surface_t *surface = surface_from_pixbuf(image);
    g_object_unref(image);
    return surface;
}

static cairo_surface_t *load_svg(const theme_image_source *source, const char *name)
{
    char *file = g_strdup_printf("%s.%s", name, svg_extension);
    char *path = g_build_filename(source->dir, file, NULL);
    xfwmColorSymbol *colors = svg_colors(source->symbols);
    cairo_surface_t *surface = g_file_test(path, G_FILE_TEST_IS_REGULAR)
                                   ? xfwmSvgLoad(path, colors, source->scale)
                                   : NULL;
    if (surface != NULL) {
        cut_out_surface(surface);
    }
    g_free(colors);
    g_free(path);
    g_free(file);
    return surface;
}

static xfwmColorSymbol *svg_colors(const xpm_symbols *symbols)
{
    size_t count = symbols != NULL ? symbols->count : 0;
    xfwmColorSymbol *colors = g_new0(xfwmColorSymbol, count + 1);

    for (size_t i = 0; i < count; i++) {
        colors[i] = (xfwmColorSymbol) { (gchar *) symbols->items[i].name,
                                        symbols->items[i].value };
    }
    return colors;
}

static void cut_out_surface(cairo_surface_t *surface)
{
    int width = cairo_image_surface_get_width(surface);
    int height = cairo_image_surface_get_height(surface);
    int stride = cairo_image_surface_get_stride(surface);
    unsigned char *data = cairo_image_surface_get_data(surface);

    cairo_surface_flush(surface);
    for (int y = 0; y < height; y++) {
        uint32_t *row = (uint32_t *) (void *) (data + (size_t) y * (size_t) stride);
        for (int x = 0; x < width; x++) {
            row[x] = cut_out_svg_pixel(row[x]);
        }
    }
    cairo_surface_mark_dirty(surface);
}

static uint32_t cut_out_svg_pixel(uint32_t pixel)
{
    uint32_t alpha = pixel >> ALPHA_SHIFT;

    if (alpha < SVG_KEEP_ALPHA) {
        return 0;
    }
    return ((uint32_t) OPAQUE << ALPHA_SHIFT) | unpremultiply(pixel, alpha, RED_SHIFT)
           | unpremultiply(pixel, alpha, GREEN_SHIFT) | unpremultiply(pixel, alpha, 0);
}

static uint32_t unpremultiply(uint32_t pixel, uint32_t alpha, int shift)
{
    uint32_t channel = (pixel >> shift) & OPAQUE;

    return MIN((channel * OPAQUE + alpha / 2) / alpha, (uint32_t) OPAQUE) << shift;
}

static cairo_surface_t *surface_from_pixbuf(const GdkPixbuf *pixbuf)
{
    int width = gdk_pixbuf_get_width(pixbuf);
    int height = gdk_pixbuf_get_height(pixbuf);
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    unsigned char *data = cairo_image_surface_get_data(surface);
    int stride = cairo_image_surface_get_stride(surface);

    if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(surface);
        return NULL;
    }
    cairo_surface_flush(surface);
    for (int y = 0; y < height; y++) {
        copy_row(pixbuf, y, (uint32_t *) (void *) (data + (size_t) y * (size_t) stride));
    }
    cairo_surface_mark_dirty(surface);
    return surface;
}

static GdkPixbuf *load_xpm(const theme_image_source *source, const char *name)
{
    char *file = g_strdup_printf("%s.xpm", name);
    char *path = g_build_filename(source->dir, file, NULL);
    GdkPixbuf *pixbuf = appearance_xpm_load(path, source->symbols);

    g_free(path);
    g_free(file);
    return pixbuf;
}

static GdkPixbuf *load_overlay(const char *dir, const char *name)
{
    GdkPixbuf *overlay = NULL;

    for (size_t i = 0; overlay == NULL && i < G_N_ELEMENTS(overlay_extensions); i++) {
        char *file = g_strdup_printf("%s.%s", name, overlay_extensions[i]);
        char *path = g_build_filename(dir, file, NULL);
        if (g_file_test(path, G_FILE_TEST_IS_REGULAR)) {
            overlay = load_overlay_file(path);
        }
        g_free(path);
        g_free(file);
    }
    return overlay;
}

static GdkPixbuf *load_overlay_file(const char *path)
{
    int width, height;

    if (gdk_pixbuf_get_file_info(path, &width, &height) == NULL
        || width > APPEARANCE_IMAGE_SIDE_MAX || height > APPEARANCE_IMAGE_SIDE_MAX) {
        return NULL;
    }
    return gdk_pixbuf_new_from_file(path, NULL);
}

static GdkPixbuf *compose(GdkPixbuf *base, GdkPixbuf *overlay)
{
    if (overlay == NULL) {
        return base;
    }
    if (base == NULL) {
        return overlay;
    }
    int width = MIN(gdk_pixbuf_get_width(base), gdk_pixbuf_get_width(overlay));
    int height = MIN(gdk_pixbuf_get_height(base), gdk_pixbuf_get_height(overlay));
    gdk_pixbuf_composite(overlay, base, 0, 0, width, height, 0, 0, 1.0, 1.0,
                         GDK_INTERP_BILINEAR, OPAQUE);
    g_object_unref(overlay);
    return base;
}

static void copy_row(const GdkPixbuf *pixbuf, int y, uint32_t *dest)
{
    int channels = gdk_pixbuf_get_n_channels(pixbuf);
    size_t stride = (size_t) gdk_pixbuf_get_rowstride(pixbuf);
    const guchar *source = gdk_pixbuf_read_pixels(pixbuf) + (size_t) y * stride;

    for (int x = 0; x < gdk_pixbuf_get_width(pixbuf); x++) {
        dest[x] = cut_out_pixel(source + (size_t) x * (size_t) channels, channels);
    }
}

static uint32_t cut_out_pixel(const guchar *pixel, int channels)
{
    if (channels == RGBA_CHANNELS && pixel[ALPHA_CHANNEL] != OPAQUE) {
        return 0;
    }
    return ((uint32_t) OPAQUE << ALPHA_SHIFT) | ((uint32_t) pixel[RED_CHANNEL] << RED_SHIFT)
           | ((uint32_t) pixel[GREEN_CHANNEL] << GREEN_SHIFT) | pixel[BLUE_CHANNEL];
}
