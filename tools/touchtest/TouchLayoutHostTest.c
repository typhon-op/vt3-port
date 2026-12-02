/*
 * Host checks for the match layout's arithmetic (runtime/src/ui/touch_layout.c).
 *
 * The editor's preview draws the same controls with its own copy of these formulas
 * (android/game/java/net/vt3port/game/TouchGeometry.java), so the numbers below are the contract
 * between the two: tools/touchtest/TouchGeometryHostTest.java asserts exactly the same table, and a
 * change to one implementation without the other fails one of the two tests.
 *
 * Build: cc -O1 -o /tmp/touchlayouttest tools/touchtest/TouchLayoutHostTest.c \
 *            runtime/src/ui/touch_layout.c -Iruntime/include -lm
 */
#include "vt3/vt3_touch_layout.h"

#include <math.h>
#include <stdio.h>

static int checks, fails;

static void check(int ok, const char *what)
{
    checks++;
    if (!ok) {
        fails++;
        printf("FAIL: %s\n", what);
    }
}

static void neart(float got, float want, const char *what)
{
    float d = got - want;
    if (d < 0.0f) d = -d;
    checks++;
    if (d > 0.01f) {
        fails++;
        printf("FAIL: %s (got %.4f, want %.4f)\n", what, got, want);
    }
}

static const char *const names[] = { "stick", "A", "B", "X", "Y", "LB", "RB", "SELECT", "START",
                                     "swipe", "MENU" };

/* One control's full expectation: centre, radius, pill size. */
static void expect(int ctl, float lw, float lh, float s, float size, float pos_x, float pos_y,
                   float cx, float cy, float r, float w, float h)
{
    char what[160];
    vt3_touch_geom g;
    vt3_touch_match_geom(ctl, lw, lh, s, size, pos_x, pos_y, &g);
    snprintf(what, sizeof what, "%s: cx", names[ctl]);
    neart(g.cx, cx, what);
    snprintf(what, sizeof what, "%s: cy", names[ctl]);
    neart(g.cy, cy, what);
    snprintf(what, sizeof what, "%s: radius", names[ctl]);
    neart(g.r, r, what);
    snprintf(what, sizeof what, "%s: pill width", names[ctl]);
    neart(g.w, w, what);
    snprintf(what, sizeof what, "%s: pill height", names[ctl]);
    neart(g.h, h, what);
}

/* The 1080p frame at scale 1: the layout the 0.3.0 overlay drew, which the Standard preset
 * reproduces exactly. */
static void full_size(void)
{
    expect(0, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, 200.0f, 880.0f, 168.0f, 0.0f, 0.0f);
    expect(1, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1645.0f, 982.0f, 74.0f, 0.0f, 0.0f);
    expect(2, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1797.0f, 830.0f, 74.0f, 0.0f, 0.0f);
    expect(3, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1493.0f, 830.0f, 74.0f, 0.0f, 0.0f);
    expect(4, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1645.0f, 678.0f, 74.0f, 0.0f, 0.0f);
    expect(5, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, 115.0f, 65.0f, 0.0f, 150.0f, 62.0f);
    expect(6, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1805.0f, 65.0f, 0.0f, 150.0f, 62.0f);
    expect(7, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, 820.0f, 1002.0f, 0.0f, 249.6f, 66.0f);
    expect(8, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1100.0f, 1002.0f, 0.0f, 216.0f, 66.0f);
    expect(9, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, 960.0f, 453.6f, 110.0f, 0.0f, 0.0f);
    expect(10, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, 960.0f, 57.0f, 0.0f, 130.0f, 54.0f);

    /* The MENU pill is a pill at the top of the frame, not the swipe pad's disc in the middle: the
     * editor's preview drew it as one until this was pinned. */
    vt3_touch_geom menu, swipe;
    vt3_touch_match_geom(10, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, &menu);
    vt3_touch_match_geom(9, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, &swipe);
    check(menu.w > 0.0f && menu.h > 0.0f, "MENU is a pill");
    check(menu.r == 0.0f, "MENU has no radius");
    check(menu.cy < 1080.0f * 0.1f, "MENU sits above a tenth of the frame");
    check(swipe.r > 0.0f && swipe.w == 0.0f, "swipe is a disc");

    /* The face buttons are a diamond: A below-right of the centre, B right, X left, Y above. */
    vt3_touch_geom a, b, x, y;
    vt3_touch_match_geom(1, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, &a);
    vt3_touch_match_geom(2, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, &b);
    vt3_touch_match_geom(3, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, &x);
    vt3_touch_match_geom(4, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, &y);
    neart(a.cy - b.cy, 152.0f, "A is one step below B");
    neart(b.cx - a.cx, 152.0f, "B is one step right of A");
    neart(a.cx - x.cx, 152.0f, "A is one step right of X");
    neart(y.cy - b.cy, -152.0f, "Y is one step above B");
    check(a.cx == y.cx, "A and Y share a column");
    check(b.cy == x.cy, "B and X share a row");

    /* Everything is on the frame and nothing overlaps the stick. */
    for (int ctl = 0; ctl < 11; ctl++) {
        vt3_touch_geom g;
        vt3_touch_match_geom(ctl, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, &g);
        float half_w = g.r > 0.0f ? g.r : g.w * 0.5f;
        float half_h = g.r > 0.0f ? g.r : g.h * 0.5f;
        char what[120];
        snprintf(what, sizeof what, "%s is on the 1080p frame", names[ctl]);
        check(g.cx - half_w >= 0.0f && g.cx + half_w <= 1920.0f, what);
        check(g.cy - half_h >= 0.0f && g.cy + half_h <= 1080.0f, what);
    }
}

/* A 720p frame: everything halves in proportion, because the scale is the frame's, not a constant. */
static void scaled(void)
{
    const float s2 = vt3_touch_scale(720.0f, 1.0f);
    neart(s2, 2.0f / 3.0f, "720p scale is two thirds");
    expect(0, 1280.0f, 720.0f, s2, 1.0f, -1.0f, -1.0f, 133.333f, 586.667f, 112.0f, 0.0f, 0.0f);
    expect(5, 1280.0f, 720.0f, s2, 1.0f, -1.0f, -1.0f, 76.667f, 43.333f, 0.0f, 100.0f, 41.333f);
    expect(7, 1280.0f, 720.0f, s2, 1.0f, -1.0f, -1.0f, 546.667f, 668.0f, 0.0f, 166.4f, 44.0f);
    expect(9, 1280.0f, 720.0f, s2, 1.0f, -1.0f, -1.0f, 640.0f, 302.4f, 73.333f, 0.0f, 0.0f);
    expect(10, 1280.0f, 720.0f, s2, 1.0f, -1.0f, -1.0f, 640.0f, 38.0f, 0.0f, 86.667f, 36.0f);

    /* The player's own control scale multiplies on top, and is clamped to 0.4..2.5. */
    neart(vt3_touch_scale(1080.0f, 1.5f), 1.5f, "a 1.5x control scale");
    expect(0, 1920.0f, 1080.0f, vt3_touch_scale(1080.0f, 1.5f), 1.0f, -1.0f, -1.0f,
           300.0f, 780.0f, 252.0f, 0.0f, 0.0f);
    neart(vt3_touch_scale(1080.0f, 9.0f), 2.5f, "the control scale clamps at 2.5");
    neart(vt3_touch_scale(1080.0f, 0.1f), 0.4f, "the control scale clamps at 0.4");
    neart(vt3_touch_scale(1080.0f, 0.0f), 1.0f, "a zero control scale is 1");
    neart(vt3_touch_scale(0.0f, 1.0f), 0.0f, "no frame is no scale");
}

/* A saved position replaces the built-in one per axis, and the size multiplier scales the shape. */
static void saved(void)
{
    for (int ctl = 0; ctl < 11; ctl++) {
        vt3_touch_geom g;
        vt3_touch_match_geom(ctl, 1920.0f, 1080.0f, 1.0f, 1.0f, 0.25f, 0.5f, &g);
        char what[120];
        snprintf(what, sizeof what, "%s honours a saved x", names[ctl]);
        neart(g.cx, 480.0f, what);
        snprintf(what, sizeof what, "%s honours a saved y", names[ctl]);
        neart(g.cy, 540.0f, what);
    }

    /* One axis saved, the other still built-in. */
    vt3_touch_geom g;
    vt3_touch_match_geom(0, 1920.0f, 1080.0f, 1.0f, 1.0f, 0.25f, -1.0f, &g);
    neart(g.cx, 480.0f, "a saved x with the built-in y");
    neart(g.cy, 880.0f, "the built-in y survives a saved x");

    vt3_touch_match_geom(0, 1920.0f, 1080.0f, 1.0f, 0.5f, -1.0f, -1.0f, &g);
    neart(g.r, 84.0f, "a half-size stick has half the radius");
    neart(g.cx, 200.0f, "a smaller stick stays where it was");

    vt3_touch_match_geom(10, 1920.0f, 1080.0f, 1.0f, 2.0f, -1.0f, -1.0f, &g);
    neart(g.w, 260.0f, "a doubled MENU pill is twice as wide");
    neart(g.h, 108.0f, "a doubled MENU pill is twice as tall");

    /* The stored "-1 means built-in" convention, and the degenerate inputs the file can contain. */
    check(!vt3_touch_pos_set(-1.0f), "-1 is the built-in position");
    check(vt3_touch_pos_set(0.0f), "0 is a real position");
    check(vt3_touch_pos_set(0.25f), "a fraction is a real position");

    vt3_touch_geom none;
    vt3_touch_match_geom(11, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, &none);
    check(none.cx == 0.0f && none.cy == 0.0f && none.r == 0.0f && none.w == 0.0f && none.h == 0.0f,
          "an unknown control is zeroed");
    vt3_touch_match_geom(0, 1920.0f, 1080.0f, 1.0f, 1.0f, -1.0f, -1.0f, NULL);
    check(1, "a null geometry pointer is ignored");

    /* A zero size is treated as 1, not as an invisible control. */
    vt3_touch_match_geom(0, 1920.0f, 1080.0f, 1.0f, 0.0f, -1.0f, -1.0f, &g);
    neart(g.r, 168.0f, "a zero size multiplier means full size");
}

static void knob(void)
{
    neart(vt3_touch_knob_radius(168.0f), 70.0f, "the knob is 70 px of a 168 px ring");
    neart(vt3_touch_knob_radius(84.0f), 35.0f, "half the ring is half the knob");
    neart(vt3_touch_knob_radius(0.0f), 0.0f, "no ring is no knob");
    neart(vt3_touch_knob_radius(-5.0f), 0.0f, "a negative ring is no knob");
}

int main(void)
{
    full_size();
    scaled();
    saved();
    knob();
    printf("%d checks, %d failure(s)\n", checks, fails);
    return fails ? 1 : 0;
}
