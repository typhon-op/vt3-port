/*
 * Vulkan capability policy, independent of the Vulkan API itself.
 *
 * vk.c turns the loader/device queries into vt3_vk_caps; this module decides what they mean for
 * texture handling and writes the lines the log and the diagnostics report show. Keeping the
 * decision here means a host test can exercise every combination without a GPU or a Vulkan
 * loader, and it makes the rule explicit: native BC is used only when the driver reports the
 * textureCompressionBC feature *and* each requested BC format supports the image operations the
 * renderer needs. A GPU name is never consulted.
 *
 * The CPU BC1/BC2/BC3 decoder in the D3D9 shim remains the guaranteed path; this task selects it
 * even on hardware that could sample BC, because no native compressed upload exists yet.
 */
#ifndef VT3_VK_CAPS_H
#define VT3_VK_CAPS_H

#include <stddef.h>
#include <stdint.h>

/* The BC formats the game's assets actually use: DXT1/BC1, DXT3/BC2 and DXT5/BC3. */
enum {
    VT3_VK_BC1 = 0,
    VT3_VK_BC2 = 1,
    VT3_VK_BC3 = 2,
    VT3_VK_BC_COUNT = 3
};

/* Image operations the renderer would need for a format: sample it, filter it linearly, upload
 * into it (transfer destination) and generate its mip chain from level 0 (transfer source). */
typedef struct vt3_vk_format_features {
    int sampled;
    int linear;
    int transfer_src;
    int transfer_dst;
} vt3_vk_format_features;

typedef struct vt3_vk_caps {
    uint32_t loader_api;         /* vkEnumerateInstanceVersion, VK_API_VERSION_1_0 when unavailable */
    uint32_t driver_api;         /* VkPhysicalDeviceProperties::apiVersion */
    int feature_bc;              /* textureCompressionBC */
    int feature_etc2;            /* textureCompressionETC2 */
    int feature_astc_ldr;        /* textureCompressionASTC_LDR */
    vt3_vk_format_features bc[VT3_VK_BC_COUNT];
} vt3_vk_caps;

typedef struct vt3_vk_caps_report {
    int native_bc;               /* the feature and every requested format are complete */
    int bc_ready[VT3_VK_BC_COUNT];
    int missing_required;        /* at least one requested BC format lacks a required operation */
    char features[160];          /* driver-reported feature flags */
    char formats[256];           /* per-format support, for the report */
    char path[24];               /* the path the runtime selects: "cpu-bc" (or "native-bc" later) */
    char detail[360];            /* explicit status: native supported, fallback active, what is missing */
} vt3_vk_caps_report;

/* "1.2.3" (major.minor.patch) for a VkApiVersion-style packed value. Always NUL-terminates. */
const char *vt3_vk_api_string(uint32_t version, char *out, size_t cap);

/*
 * Evaluate the queries. native_upload_implemented is 0 in this build, so the selected path stays
 * the CPU decoder even when native_bc is 1; the report still says native BC is available, so a
 * later native-upload change is a one-flag switch and the diagnostics never overstate what runs.
 */
void vt3_vk_caps_evaluate(const vt3_vk_caps *caps, int native_upload_implemented,
                          vt3_vk_caps_report *out);

#endif /* VT3_VK_CAPS_H */
