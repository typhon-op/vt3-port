/*
 * Frame-target policy: how large the game's back buffer is for a given drawable.
 *
 * The frame keeps the display's aspect ratio and is capped at 1080 lines of height by default.
 * A QHD or 4K-class phone panel therefore renders at 1080p and is scaled up to the panel, which is
 * what the GPU was built to do comfortably; rendering every one of a 1440p panel's pixels costs
 * about 1.8x the fill for no visible gain at arm's length (see docs/WIDESCREEN.md).
 *
 * The ceiling is a default, not a hard limit. The launcher's resolution choice pins an exact
 * height (VT3_RENDER_HEIGHT), and a pin larger than the ceiling is honoured, so the explicit
 * 1220p and 1440p options still reach the panel. The scale is applied to the capped frame, so a
 * thermal rung that lowers the scale still lowers the frame on a tall panel. The pixel budget and
 * the per-dimension cap bound whichever target was asked for.
 *
 * This is a pure function of the policy and the drawable size so the host tests can check the
 * panel classes without a device or a window (tools/touchtest/FrameTargetHostTest.c).
 */
#ifndef VT3_FRAME_H
#define VT3_FRAME_H

#include <stdint.h>

/* Default ceiling on the frame height, in lines. */
#define VT3_FRAME_MAX_H 1080

typedef struct vt3_frame_policy {
    double scale;    /* fraction of the capped frame: clamped to 0.4..1.0 */
    int    pin_h;    /* exact frame height in lines; below 240 means "not pinned" */
    double max_px;   /* pixel budget for the frame; 0 or less means no budget */
    double max_dim;  /* hard cap on either dimension; 0 or less means none */
} vt3_frame_policy;

/* Pick the frame size at the drawable's aspect. Rounded down to even pixels, never larger than
 * the policy allows. A drawable with no size yields 1024x768, the shim's headless fallback. */
void vt3_frame_target(const vt3_frame_policy *p, int drawable_w, int drawable_h,
                      uint32_t *out_w, uint32_t *out_h);

#endif /* VT3_FRAME_H */
