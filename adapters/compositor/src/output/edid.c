#include "edid.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <wlr/backend.h>
#include <wlr/backend/drm.h>
#include <wlr/types/wlr_output.h>
#include <wlr/util/log.h>
#include <xf86drmMode.h>

#include "util/sealed_memfd.h"

static const char edid_property[] = "EDID";

static edid_blob read_if_edid(int fd, uint32_t property_id, uint64_t value);
static edid_blob read_blob(int fd, uint32_t blob_id);

edid_blob edid_read(struct wlr_output *output)
{
    edid_blob blob = {0};
    if (!wlr_output_is_drm(output)) {
        return blob;
    }
    int fd = wlr_backend_get_drm_fd(output->backend);
    drmModeObjectProperties *properties =
        fd >= 0 ? drmModeObjectGetProperties(fd, wlr_drm_connector_get_id(output),
                                             DRM_MODE_OBJECT_CONNECTOR)
                : NULL;
    for (uint32_t i = 0; properties != NULL && i < properties->count_props; i++) {
        if (blob.data == NULL) {
            blob = read_if_edid(fd, properties->props[i], properties->prop_values[i]);
        }
    }
    drmModeFreeObjectProperties(properties);
    return blob;
}

void edid_release(edid_blob *blob)
{
    free(blob->data);
    *blob = (edid_blob){0};
}

edid_blob edid_copy(const uint8_t *data, size_t size)
{
    edid_blob blob = {0};
    if (size > 0) {
        blob.data = malloc(size);
    }
    if (blob.data != NULL) {
        memcpy(blob.data, data, size);
        blob.size = size;
    }
    return blob;
}

int edid_create_fd(const edid_blob *blob)
{
    return blob->size > 0 ? sealed_memfd_create("edid", blob->data, blob->size) : -1;
}

static edid_blob read_if_edid(int fd, uint32_t property_id, uint64_t value)
{
    drmModePropertyRes *property = drmModeGetProperty(fd, property_id);
    bool is_edid = property != NULL && strcmp(property->name, edid_property) == 0 && value != 0;
    drmModeFreeProperty(property);
    return is_edid ? read_blob(fd, (uint32_t) value) : (edid_blob){0};
}

static edid_blob read_blob(int fd, uint32_t blob_id)
{
    drmModePropertyBlobRes *source = drmModeGetPropertyBlob(fd, blob_id);
    edid_blob blob = source != NULL ? edid_copy(source->data, source->length) : (edid_blob){0};
    drmModeFreePropertyBlob(source);
    return blob;
}

