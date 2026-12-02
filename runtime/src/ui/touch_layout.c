/*
 * The match layout's arithmetic (see vt3/vt3_touch_layout.h). These are the 0.3.0 formulas, kept
 * verbatim: the Standard layout still lands exactly where the original overlay drew it.
 */
#include "vt3/vt3_touch_layout.h"

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

float vt3_touch_scale(float lh, float user_scale)
{
    if (lh <= 0.0f) return 0.0f;
    if (user_scale <= 0.0f) user_scale = 1.0f;
    return lh / 1080.0f * clampf(user_scale, 0.4f, 2.5f);
}

int vt3_touch_pos_set(float v)
{
    return v >= 0.0f;
}

float vt3_touch_knob_radius(float ring_r)
{
    /* 70 px of a 168 px ring, which is what the 0.3.0 overlay drew. */
    return ring_r > 0.0f ? ring_r * (70.0f / 168.0f) : 0.0f;
}

void vt3_touch_match_geom(int ctl, float lw, float lh, float s, float size,
                          float pos_x, float pos_y, vt3_touch_geom *out)
{
    if (!out) return;
    vt3_touch_geom q = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    if (size <= 0.0f) size = 1.0f;
    int have_x = vt3_touch_pos_set(pos_x);
    int have_y = vt3_touch_pos_set(pos_y);

    switch (ctl) {
    case 0:   /* stick */
        q.r = 168.0f * s * size;
        q.cx = have_x ? pos_x * lw : 200.0f * s;
        q.cy = have_y ? pos_y * lh : lh - 200.0f * s;
        break;
    case 1: case 2: case 3: case 4: {   /* A, B, X, Y around the same diamond */
        float d = 152.0f * s * size;
        float acx = lw - 275.0f * s, acy = lh - 250.0f * s;
        static const float ox[4] = { 0.0f, 1.0f, -1.0f, 0.0f };
        static const float oy[4] = { 1.0f, 0.0f, 0.0f, -1.0f };
        int k = ctl - 1;
        q.r = 74.0f * s * size;
        q.cx = have_x ? pos_x * lw : acx + ox[k] * d;
        q.cy = have_y ? pos_y * lh : acy + oy[k] * d;
        break;
    }
    case 5: case 6: {   /* LB, RB in the top corners */
        q.w = 150.0f * s * size;
        q.h = 62.0f * s * size;
        float defx = ctl == 5 ? 40.0f * s + q.w * 0.5f : lw - 40.0f * s - q.w * 0.5f;
        q.cx = have_x ? pos_x * lw : defx;
        q.cy = have_y ? pos_y * lh : 34.0f * s + q.h * 0.5f;
        break;
    }
    case 7: case 8: {   /* SELECT, START bottom-centre, sized to their labels */
        float px = 4.2f * s * size;
        q.h = 66.0f * s * size;
        q.w = (ctl == 7 ? 6.0f : 5.0f) * 8.0f * px + 48.0f * s * size;
        float defx = lw * 0.5f + (ctl == 7 ? -140.0f : 140.0f) * s;
        q.cx = have_x ? pos_x * lw : defx;
        q.cy = have_y ? pos_y * lh : lh - 78.0f * s;
        break;
    }
    case 9:   /* swipe pad, centred in the frame */
        q.r = 110.0f * s * size;
        q.cx = have_x ? pos_x * lw : lw * 0.5f;
        q.cy = have_y ? pos_y * lh : lh * 0.42f;
        break;
    case 10:  /* MENU pill, top-centre */
        q.w = 130.0f * s * size;
        q.h = 54.0f * s * size;
        q.cx = have_x ? pos_x * lw : lw * 0.5f;
        q.cy = have_y ? pos_y * lh : 30.0f * s + q.h * 0.5f;
        break;
    default:
        break;
    }
    *out = q;
}
