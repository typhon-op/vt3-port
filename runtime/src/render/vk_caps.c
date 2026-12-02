/*
 * Capability policy for the Vulkan renderer. See vt3_vk_caps.h for why this is separate from vk.c:
 * it is pure data, so every branch is covered by tools/vktest/VkCapsHostTest.c on the host.
 */
#include "vt3/vt3_vk_caps.h"

#include <stdio.h>
#include <string.h>

const char *vt3_vk_api_string(uint32_t version, char *out, size_t cap)
{
    unsigned major = (version >> 22) & 0x7fu;
    unsigned minor = (version >> 12) & 0x3ffu;
    unsigned patch = version & 0xfffu;
    if (!out || cap == 0) return "";
    snprintf(out, cap, "%u.%u.%u", major, minor, patch);
    return out;
}

static const char *bc_name(int i)
{
    switch (i) {
    case VT3_VK_BC1: return "BC1";
    case VT3_VK_BC2: return "BC2";
    case VT3_VK_BC3: return "BC3";
    default: return "BC?";
    }
}

/* Appends a word with an optional separator. Never writes past cap; out stays NUL-terminated. */
static void add(char *out, size_t cap, const char *sep, const char *word)
{
    size_t used = strlen(out);
    if (used >= cap) return;
    snprintf(out + used, cap - used, "%s%s", used && sep ? sep : "", word);
}

/* One format's operations, in the order they are reported, e.g. "sampled+linear+transfer-src+dst". */
static void format_text(const vt3_vk_format_features *f, char *out, size_t cap)
{
    out[0] = 0;
    if (f->sampled) add(out, cap, "+", "sampled");
    if (f->linear) add(out, cap, "+", "linear");
    if (f->transfer_src) add(out, cap, "+", "transfer-src");
    if (f->transfer_dst) add(out, cap, "+", "transfer-dst");
    if (!out[0]) snprintf(out, cap, "none");
}

/* Why a format is not ready, for the explicit "missing required feature" line. */
static void missing_text(const vt3_vk_format_features *f, char *out, size_t cap)
{
    out[0] = 0;
    if (!f->sampled) add(out, cap, ", ", "sampled-image");
    if (!f->linear) add(out, cap, ", ", "sampled-image-linear");
    if (!f->transfer_src) add(out, cap, ", ", "transfer-src");
    if (!f->transfer_dst) add(out, cap, ", ", "transfer-dst");
    if (!out[0]) snprintf(out, cap, "none");
}

void vt3_vk_caps_evaluate(const vt3_vk_caps *caps, int native_upload_implemented,
                          vt3_vk_caps_report *out)
{
    if (!out) return;
    memset(out, 0, sizeof *out);
    if (!caps) {
        snprintf(out->features, sizeof out->features, "unavailable");
        snprintf(out->formats, sizeof out->formats, "unavailable");
        snprintf(out->path, sizeof out->path, "cpu-bc");
        snprintf(out->detail, sizeof out->detail,
                 "Unsupported: no Vulkan capability data; CPU BC1/BC2/BC3 decode active.");
        return;
    }

    char bc1[48], bc2[48], bc3[48];
    format_text(&caps->bc[VT3_VK_BC1], bc1, sizeof bc1);
    format_text(&caps->bc[VT3_VK_BC2], bc2, sizeof bc2);
    format_text(&caps->bc[VT3_VK_BC3], bc3, sizeof bc3);

    snprintf(out->features, sizeof out->features,
             "textureCompressionBC=%s ETC2=%s ASTC_LDR=%s",
             caps->feature_bc ? "yes" : "no", caps->feature_etc2 ? "yes" : "no",
             caps->feature_astc_ldr ? "yes" : "no");
    snprintf(out->formats, sizeof out->formats, "BC1 %s; BC2 %s; BC3 %s", bc1, bc2, bc3);

    /* A format is usable only when every operation the current upload path would need is present.
     * The feature flag is necessary but not sufficient: Vulkan exposes per-format properties and a
     * driver may report the feature while omitting an operation for one format. */
    char missing[192];
    missing[0] = 0;
    for (int i = 0; i < VT3_VK_BC_COUNT; i++) {
        const vt3_vk_format_features *f = &caps->bc[i];
        out->bc_ready[i] = caps->feature_bc && f->sampled && f->linear && f->transfer_src && f->transfer_dst;
        if (!out->bc_ready[i]) {
            out->missing_required = 1;
            if (caps->feature_bc) {
                char why[96], line[128];
                missing_text(f, why, sizeof why);
                snprintf(line, sizeof line, "%s: %s", bc_name(i), why);
                add(missing, sizeof missing, "; ", line);
            }
        }
    }
    out->native_bc = !out->missing_required;

    if (!caps->feature_bc) {
        snprintf(out->path, sizeof out->path, "cpu-bc");
        snprintf(out->detail, sizeof out->detail,
                 "Native BC unsupported: missing required feature textureCompressionBC; "
                 "CPU BC1/BC2/BC3 decode active.");
    } else if (!out->native_bc) {
        snprintf(out->path, sizeof out->path, "cpu-bc");
        snprintf(out->detail, sizeof out->detail,
                 "Native BC unsupported: %s; CPU BC1/BC2/BC3 decode active.", missing);
    } else if (native_upload_implemented) {
        snprintf(out->path, sizeof out->path, "native-bc");
        snprintf(out->detail, sizeof out->detail,
                 "Native BC supported and selected (BC1/BC2/BC3 sampled, linear, transfer).");
    } else {
        snprintf(out->path, sizeof out->path, "cpu-bc");
        snprintf(out->detail, sizeof out->detail,
                 "Native BC supported, but native upload is not implemented; "
                 "CPU BC1/BC2/BC3 decode active.");
    }
}
