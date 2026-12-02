/*
 * Host test for the Vulkan capability policy (runtime/src/render/vk_caps.c).
 *
 * The policy is pure data: no Vulkan loader, no GPU. These cases cover the combinations the
 * renderer must distinguish — feature missing, feature present but a format operation missing,
 * fully native-capable hardware, and the current build's CPU fallback selection.
 */
#include "vt3/vt3_vk_caps.h"

#include <stdio.h>
#include <string.h>

static int checks, failures;

#define CHECK(cond, ...)                                                       \
    do {                                                                       \
        checks++;                                                              \
        if (!(cond)) {                                                         \
            failures++;                                                        \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                        \
            printf(__VA_ARGS__);                                               \
            printf("\n");                                                      \
        }                                                                      \
    } while (0)

static void full_format(vt3_vk_format_features *f)
{
    f->sampled = 1;
    f->linear = 1;
    f->transfer_src = 1;
    f->transfer_dst = 1;
}

static void all_capable(vt3_vk_caps *c)
{
    memset(c, 0, sizeof *c);
    c->loader_api = (1u << 22) | (3u << 12) | 280u;
    c->driver_api = (1u << 22) | (2u << 12) | 0u;
    c->feature_bc = 1;
    c->feature_etc2 = 1;
    c->feature_astc_ldr = 1;
    for (int i = 0; i < VT3_VK_BC_COUNT; i++) full_format(&c->bc[i]);
}

static int contains(const char *haystack, const char *needle)
{
    return haystack && needle && strstr(haystack, needle) != NULL;
}

int main(void)
{
    char ver[24];

    /* Version formatting is the actual driver version shown in diagnostics. */
    CHECK(strcmp(vt3_vk_api_string(1u << 22, ver, sizeof ver), "1.0.0") == 0,
          "1.0.0 formatting gave '%s'", ver);
    CHECK(strcmp(vt3_vk_api_string((1u << 29) | (1u << 22) | (3u << 12) | 280u, ver, sizeof ver),
                 "1.3.280") == 0, "1.3.280 formatting gave '%s'", ver);
    CHECK(strcmp(vt3_vk_api_string(0, NULL, 0), "") == 0, "NULL output must return an empty string");

    vt3_vk_caps caps;
    vt3_vk_caps_report r;

    /* Everything the renderer would need: native BC is reported, but this build still selects CPU. */
    all_capable(&caps);
    vt3_vk_caps_evaluate(&caps, 0, &r);
    CHECK(r.native_bc == 1, "all-capable hardware should report native BC");
    CHECK(r.missing_required == 0, "all-capable hardware should have no missing operation");
    CHECK(r.bc_ready[VT3_VK_BC1] && r.bc_ready[VT3_VK_BC2] && r.bc_ready[VT3_VK_BC3],
          "every BC format should be ready");
    CHECK(strcmp(r.path, "cpu-bc") == 0, "no native upload yet: the path stays cpu-bc, got '%s'", r.path);
    CHECK(contains(r.detail, "Native BC supported"), "detail should say native BC is supported: '%s'", r.detail);
    CHECK(contains(r.detail, "not implemented"), "detail should say native upload is not implemented: '%s'", r.detail);
    CHECK(contains(r.detail, "CPU BC1/BC2/BC3"), "detail should name the CPU fallback: '%s'", r.detail);
    CHECK(contains(r.features, "textureCompressionBC=yes"), "features should record BC: '%s'", r.features);
    CHECK(contains(r.features, "ETC2=yes") && contains(r.features, "ASTC_LDR=yes"),
          "features should record ETC2 and ASTC: '%s'", r.features);
    CHECK(contains(r.formats, "BC1 sampled+linear+transfer-src+transfer-dst"),
          "BC1 format operations should be listed: '%s'", r.formats);
    CHECK(contains(r.formats, "BC2 sampled") && contains(r.formats, "BC3 sampled"),
          "BC2/BC3 format operations should be listed: '%s'", r.formats);

    /* The switch for a future native upload path, without changing any query. */
    vt3_vk_caps_evaluate(&caps, 1, &r);
    CHECK(r.native_bc == 1 && strcmp(r.path, "native-bc") == 0,
          "with the upload implemented the path should be native-bc, got '%s'", r.path);
    CHECK(contains(r.detail, "selected"), "detail should say native is selected: '%s'", r.detail);

    /* No feature: a common Mali result. CPU decode must be the explicit fallback. */
    all_capable(&caps);
    caps.feature_bc = 0;
    vt3_vk_caps_evaluate(&caps, 0, &r);
    CHECK(r.native_bc == 0, "without textureCompressionBC native BC must be false");
    CHECK(r.missing_required == 1, "missing feature must be recorded as a missing requirement");
    CHECK(strcmp(r.path, "cpu-bc") == 0, "missing feature must select cpu-bc, got '%s'", r.path);
    CHECK(contains(r.detail, "missing required feature textureCompressionBC"),
          "detail must name the missing feature: '%s'", r.detail);
    CHECK(contains(r.detail, "CPU BC1/BC2/BC3 decode active"),
          "detail must say CPU decode is active: '%s'", r.detail);
    CHECK(contains(r.features, "textureCompressionBC=no"), "features must report no BC: '%s'", r.features);

    /* Feature present, one format incomplete: the feature alone is not enough. */
    all_capable(&caps);
    caps.bc[VT3_VK_BC2].transfer_dst = 0;
    vt3_vk_caps_evaluate(&caps, 1, &r);
    CHECK(r.native_bc == 0, "missing BC2 transfer-dst must disable native BC");
    CHECK(r.bc_ready[VT3_VK_BC1] == 1 && r.bc_ready[VT3_VK_BC2] == 0 && r.bc_ready[VT3_VK_BC3] == 1,
          "only BC2 should be incomplete");
    CHECK(contains(r.detail, "BC2: transfer-dst"), "detail should name BC2's missing operation: '%s'", r.detail);
    CHECK(strcmp(r.path, "cpu-bc") == 0, "an incomplete format must fall back to cpu-bc, got '%s'", r.path);

    /* Sampled image without linear filtering is also incomplete: the game's samplers filter. */
    all_capable(&caps);
    caps.bc[VT3_VK_BC3].linear = 0;
    vt3_vk_caps_evaluate(&caps, 1, &r);
    CHECK(r.native_bc == 0 && !r.bc_ready[VT3_VK_BC3], "BC3 without linear must not be ready");
    CHECK(contains(r.detail, "BC3: sampled-image-linear"),
          "detail should name the missing linear feature: '%s'", r.detail);

    /* Transfer source is needed for the mip chain, transfer destination for the upload. */
    all_capable(&caps);
    caps.bc[VT3_VK_BC1].transfer_src = 0;
    caps.bc[VT3_VK_BC1].transfer_dst = 0;
    vt3_vk_caps_evaluate(&caps, 1, &r);
    CHECK(r.native_bc == 0, "BC1 without transfer must not be native-ready");
    CHECK(contains(r.detail, "transfer-src") && contains(r.detail, "transfer-dst"),
          "detail should name both missing transfer operations: '%s'", r.detail);

    /* ETC2/ASTC are recorded but do not stand in for BC on this path. */
    all_capable(&caps);
    caps.feature_bc = 0;
    caps.feature_etc2 = 1;
    caps.feature_astc_ldr = 1;
    vt3_vk_caps_evaluate(&caps, 0, &r);
    CHECK(r.native_bc == 0 && strcmp(r.path, "cpu-bc") == 0,
          "ETC2/ASTC must not be mistaken for BC support");

    /* No Vulkan data at all: explicit unsupported state, never a claimed path. */
    vt3_vk_caps_evaluate(NULL, 0, &r);
    CHECK(r.native_bc == 0 && r.missing_required == 0, "NULL caps must not claim any support");
    CHECK(strcmp(r.path, "cpu-bc") == 0, "NULL caps should still state the CPU fallback");
    CHECK(contains(r.detail, "Unsupported"), "NULL caps should say unsupported: '%s'", r.detail);

    /* A driver that reports the feature but supports none of the formats. */
    all_capable(&caps);
    memset(caps.bc, 0, sizeof caps.bc);
    vt3_vk_caps_evaluate(&caps, 1, &r);
    CHECK(r.native_bc == 0 && r.missing_required == 1,
          "feature without any format support must not be native-ready");
    CHECK(contains(r.detail, "BC1: sampled-image"), "detail should name BC1's missing operations: '%s'", r.detail);

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
