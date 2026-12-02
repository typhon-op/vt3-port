package net.vt3port.game;

/**
 * Host checks for the editor preview's copy of the match layout (TouchGeometry.java).
 *
 * The table is the same one tools/touchtest/TouchLayoutHostTest.c asserts against the runtime's
 * copy (runtime/src/ui/touch_layout.c). Both are plain code with no Android types, so both run on
 * the host: a change to one side that is not made to the other fails here.
 *
 * Compiled and run by tools/hosttests.sh:
 *   javac -d build/hosttests/java android/game/java/net/vt3port/game/TouchGeometry.java \
 *         tools/touchtest/java/net/vt3port/game/TouchGeometryHostTest.java
 *   java -cp build/hosttests/java net.vt3port.game.TouchGeometryHostTest
 */
public class TouchGeometryHostTest {
    private static int checks, fails;

    private static void check(boolean ok, String what) {
        checks++;
        if (!ok) {
            fails++;
            System.out.println("FAIL: " + what);
        }
    }

    private static void neart(float got, float want, String what) {
        float d = got - want;
        if (d < 0f) d = -d;
        checks++;
        if (d > 0.01f) {
            fails++;
            System.out.printf("FAIL: %s (got %.4f, want %.4f)%n", what, got, want);
        }
    }

    private static final String[] NAMES = { "stick", "A", "B", "X", "Y", "LB", "RB", "SELECT",
            "START", "swipe", "MENU" };

    /** A circle comes back as {cx, cy, r}; a pill as {cx, cy, 0, w, h}. */
    private static void expect(int ctl, float lw, float lh, float s, float size, float px, float py,
                               float cx, float cy, float r, float w, float h) {
        float[] g = TouchGeometry.geom(ctl, lw, lh, s, size, px, py);
        String n = NAMES[ctl];
        neart(g[0], cx, n + ": cx");
        neart(g[1], cy, n + ": cy");
        neart(g[2], r, n + ": radius");
        if (r > 0f) {
            check(g.length == 3, n + ": a circle is three floats");
        } else {
            check(g.length == 5, n + ": a pill carries its size");
            neart(g[3], w, n + ": pill width");
            neart(g[4], h, n + ": pill height");
        }
    }

    private static void fullSize() {
        expect(0, 1920f, 1080f, 1f, 1f, -1f, -1f, 200f, 880f, 168f, 0f, 0f);
        expect(1, 1920f, 1080f, 1f, 1f, -1f, -1f, 1645f, 982f, 74f, 0f, 0f);
        expect(2, 1920f, 1080f, 1f, 1f, -1f, -1f, 1797f, 830f, 74f, 0f, 0f);
        expect(3, 1920f, 1080f, 1f, 1f, -1f, -1f, 1493f, 830f, 74f, 0f, 0f);
        expect(4, 1920f, 1080f, 1f, 1f, -1f, -1f, 1645f, 678f, 74f, 0f, 0f);
        expect(5, 1920f, 1080f, 1f, 1f, -1f, -1f, 115f, 65f, 0f, 150f, 62f);
        expect(6, 1920f, 1080f, 1f, 1f, -1f, -1f, 1805f, 65f, 0f, 150f, 62f);
        expect(7, 1920f, 1080f, 1f, 1f, -1f, -1f, 820f, 1002f, 0f, 249.6f, 66f);
        expect(8, 1920f, 1080f, 1f, 1f, -1f, -1f, 1100f, 1002f, 0f, 216f, 66f);
        expect(9, 1920f, 1080f, 1f, 1f, -1f, -1f, 960f, 453.6f, 110f, 0f, 0f);
        expect(10, 1920f, 1080f, 1f, 1f, -1f, -1f, 960f, 57f, 0f, 130f, 54f);

        /* The MENU pill used to be drawn here as the swipe pad's disc in the middle of the frame. */
        float[] menu = TouchGeometry.geom(TouchGeometry.MENU, 1920f, 1080f, 1f, 1f, -1f, -1f);
        float[] swipe = TouchGeometry.geom(TouchGeometry.SWIPE, 1920f, 1080f, 1f, 1f, -1f, -1f);
        check(menu.length == 5 && menu[3] > 0f && menu[4] > 0f, "MENU is a pill");
        check(menu[2] == 0f, "MENU has no radius");
        check(menu[1] < 108f, "MENU sits above a tenth of the frame");
        check(swipe[2] > 0f, "swipe is a disc");
    }

    private static void scaled() {
        float s2 = TouchGeometry.scale(720f, 1f);
        neart(s2, 2f / 3f, "720p scale is two thirds");
        expect(0, 1280f, 720f, s2, 1f, -1f, -1f, 133.333f, 586.667f, 112f, 0f, 0f);
        expect(5, 1280f, 720f, s2, 1f, -1f, -1f, 76.667f, 43.333f, 0f, 100f, 41.333f);
        expect(7, 1280f, 720f, s2, 1f, -1f, -1f, 546.667f, 668f, 0f, 166.4f, 44f);
        expect(9, 1280f, 720f, s2, 1f, -1f, -1f, 640f, 302.4f, 73.333f, 0f, 0f);
        expect(10, 1280f, 720f, s2, 1f, -1f, -1f, 640f, 38f, 0f, 86.667f, 36f);

        neart(TouchGeometry.scale(1080f, 1.5f), 1.5f, "a 1.5x control scale");
        expect(0, 1920f, 1080f, TouchGeometry.scale(1080f, 1.5f), 1f, -1f, -1f, 300f, 780f, 252f,
                0f, 0f);
        neart(TouchGeometry.scale(1080f, 9f), 2.5f, "the control scale clamps at 2.5");
        neart(TouchGeometry.scale(1080f, 0.1f), 0.4f, "the control scale clamps at 0.4");
        neart(TouchGeometry.scale(1080f, 0f), 1f, "a zero control scale is 1");
        neart(TouchGeometry.scale(0f, 1f), 0f, "no frame is no scale");
    }

    private static void saved() {
        for (int ctl = 0; ctl < TouchGeometry.COUNT; ctl++) {
            float[] g = TouchGeometry.geom(ctl, 1920f, 1080f, 1f, 1f, 0.25f, 0.5f);
            neart(g[0], 480f, NAMES[ctl] + " honours a saved x");
            neart(g[1], 540f, NAMES[ctl] + " honours a saved y");
        }

        float[] g = TouchGeometry.geom(0, 1920f, 1080f, 1f, 1f, 0.25f, -1f);
        neart(g[0], 480f, "a saved x with the built-in y");
        neart(g[1], 880f, "the built-in y survives a saved x");

        g = TouchGeometry.geom(0, 1920f, 1080f, 1f, 0.5f, -1f, -1f);
        neart(g[2], 84f, "a half-size stick has half the radius");
        neart(g[0], 200f, "a smaller stick stays where it was");

        g = TouchGeometry.geom(TouchGeometry.MENU, 1920f, 1080f, 1f, 2f, -1f, -1f);
        neart(g[3], 260f, "a doubled MENU pill is twice as wide");
        neart(g[4], 108f, "a doubled MENU pill is twice as tall");

        check(!TouchGeometry.posSet(-1f), "-1 is the built-in position");
        check(TouchGeometry.posSet(0f), "0 is a real position");
        check(TouchGeometry.posSet(0.25f), "a fraction is a real position");

        g = TouchGeometry.geom(0, 1920f, 1080f, 1f, 0f, -1f, -1f);
        neart(g[2], 168f, "a zero size multiplier means full size");

        g = TouchGeometry.geom(11, 1920f, 1080f, 1f, 1f, -1f, -1f);
        check(g[0] == 0f && g[1] == 0f && g[2] == 0f, "an unknown control is zeroed");
    }

    private static void knob() {
        neart(TouchGeometry.knobRadius(168f), 70f, "the knob is 70 px of a 168 px ring");
        neart(TouchGeometry.knobRadius(84f), 35f, "half the ring is half the knob");
        neart(TouchGeometry.knobRadius(0f), 0f, "no ring is no knob");
        neart(TouchGeometry.knobRadius(-5f), 0f, "a negative ring is no knob");
    }

    public static void main(String[] args) {
        fullSize();
        scaled();
        saved();
        knob();
        System.out.printf("%d checks, %d failure(s)%n", checks, fails);
        System.exit(fails == 0 ? 0 : 1);
    }
}
