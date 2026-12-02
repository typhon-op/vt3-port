/*
 * Frame-target sizing, shared by the shim (d3d9_gpu.c) and the host tests.
 *
 * Order matters and is the behaviour being restored:
 *   1. an explicitly pinned height wins, and the width follows the drawable's aspect;
 *   2. otherwise the frame height is the drawable's, reduced to the 1080-line ceiling;
 *   3. the scale is applied to that, so heat lowering the scale still lowers the frame even on a
 *      panel taller than the ceiling;
 *   4. the pixel budget and the per-dimension cap shrink the result uniformly, so the aspect is
 *      kept by every step.
 */
#include "vt3/vt3_frame.h"

#include <math.h>

void vt3_frame_target(const vt3_frame_policy *p, int dw, int dh,
                      uint32_t *out_w, uint32_t *out_h)
{
    if (!out_w || !out_h) return;
    if (dw <= 0 || dh <= 0) {
        *out_w = 1024;
        *out_h = 768;
        return;
    }

    double scale = p ? p->scale : 1.0;
    if (!(scale >= 0.4)) scale = 0.4;    /* also catches NaN */
    if (scale > 1.0) scale = 1.0;

    double w, h;
    int pin = p ? p->pin_h : 0;
    if (pin >= 240) {
        h = pin;
        w = h * (double)dw / (double)dh;
    } else {
        double ceiling = dh < VT3_FRAME_MAX_H ? (double)dh : (double)VT3_FRAME_MAX_H;
        h = ceiling * scale;
        w = h * (double)dw / (double)dh;
    }

    double max_px = p ? p->max_px : 0.0;
    if (max_px > 0.0 && w * h > max_px) {
        double k = sqrt(max_px / (w * h));
        w *= k;
        h *= k;
    }

    double max_dim = p ? p->max_dim : 0.0;
    if (max_dim > 0.0) {
        if (w > max_dim) { h *= max_dim / w; w = max_dim; }
        if (h > max_dim) { w *= max_dim / h; h = max_dim; }
    }

    if (h < 2.0) h = 2.0;
    if (w < 2.0) w = 2.0;
    *out_w = (uint32_t)((uint32_t)(w + 0.5) & ~1u);
    *out_h = (uint32_t)((uint32_t)(h + 0.5) & ~1u);
}
