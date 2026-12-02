/*
 * Where a match's on-screen controls are drawn, in the renderer's logical pixels.
 *
 * One home for the numbers. touch_controls.c draws from these, and the editor's preview
 * (android/game/java/net/vt3port/game/TouchGeometry.java) keeps the same arithmetic so a control
 * cannot sit somewhere different in the preview than it does in the match.
 *
 * The controls are indexed in VT3_TC_* order (vt3_touch_config.h): 0 stick, 1-4 A/B/X/Y, 5-6 LB/RB,
 * 7-8 SELECT/START, 9 swipe pad, 10 MENU pill.
 *
 * Pure arithmetic, no renderer and no state, so it is checked on the host:
 * tools/touchtest/TouchLayoutHostTest.c and tools/touchtest/TouchGeometryHostTest.java assert the
 * same table of expected values against this file and its Java mirror.
 */
#ifndef VT3_TOUCH_LAYOUT_H
#define VT3_TOUCH_LAYOUT_H

typedef struct vt3_touch_geom {
    float cx, cy;   /* centre, logical pixels */
    float r;        /* radius: stick, face buttons, swipe pad */
    float w, h;     /* pills: LB/RB, SELECT/START, the MENU pill */
} vt3_touch_geom;

/* The scale every control is drawn at: one logical pixel of a 1080-high frame, times the user's
 * own control scale (VT3_TOUCH_SCALE, 0.4-2.5, 1 when unset). */
float vt3_touch_scale(float lh, float user_scale);

/* One control's match geometry. `s` is vt3_touch_scale(), `size` the control's own multiplier, and
 * a saved position (>= 0, a fraction of the frame) replaces the built-in one per axis. Unknown
 * controls come back zeroed. */
void vt3_touch_match_geom(int ctl, float lw, float lh, float s, float size,
                          float pos_x, float pos_y, vt3_touch_geom *out);

/* The knob inside the stick ring. It tracks the ring, so a smaller control gets a smaller knob
 * instead of one that overflows it. */
float vt3_touch_knob_radius(float ring_r);

/* 1 when a stored coordinate is a real position: touch.cfg writes -1 for "the built-in one". */
int vt3_touch_pos_set(float v);

#endif /* VT3_TOUCH_LAYOUT_H */
