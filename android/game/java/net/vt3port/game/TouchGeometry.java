package net.vt3port.game;

/**
 * The match layout's arithmetic, mirroring {@code runtime/src/ui/touch_layout.c}.
 *
 * The editor's preview cannot call into the runtime (the overlay is native and only draws over a
 * presented game frame), so the two sides keep the same formulas. This class is the preview's copy,
 * with no Android types in it at all, which is what lets the same table of expected values be run
 * against it on the host: {@code tools/touchtest/TouchGeometryHostTest.java} and
 * {@code tools/touchtest/TouchLayoutHostTest.c} assert identical numbers against the two copies.
 *
 * Controls are indexed in {@code VT3_TC_*} order (TouchConfig.CTL_IDS): stick, A, B, X, Y, LB, RB,
 * SELECT, START, swipe pad, MENU pill.
 *
 * A geometry is a five-float array: {@code {cx, cy, r, w, h}}. Circles (stick, face buttons, swipe
 * pad) come back as a three-float array — {@code {cx, cy, r}} — because every caller tests the
 * length to tell a disc from a pill; pills carry width and height and leave the radius zero.
 */
final class TouchGeometry {
    static final int STICK = 0, A = 1, B = 2, X = 3, Y = 4, LB = 5, RB = 6, SELECT = 7, START = 8,
            SWIPE = 9, MENU = 10;
    static final int COUNT = 11;

    private TouchGeometry() {}

    static float clamp(float v, float lo, float hi) {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    /** One logical pixel of a 1080-high frame, times the player's own control scale. */
    static float scale(float frameH, float userScale) {
        if (frameH <= 0f) return 0f;
        if (userScale <= 0f) userScale = 1f;
        return frameH / 1080f * clamp(userScale, 0.4f, 2.5f);
    }

    /** True when a stored coordinate is a real position: touch.cfg writes -1 for "built-in". */
    static boolean posSet(float v) {
        return v >= 0f;
    }

    /** The knob inside the stick ring: it tracks the ring, so a small control has a small knob. */
    static float knobRadius(float ringR) {
        return ringR > 0f ? ringR * (70f / 168f) : 0f;
    }

    /**
     * One control's match geometry for a frame {@code w} x {@code h}, at scale {@code s}, with the
     * control's own {@code size} multiplier. A saved {@code posX}/{@code posY} (>= 0, a fraction of
     * the frame) replaces the built-in position on that axis.
     */
    static float[] geom(int ctl, float w, float h, float s, float size, float posX, float posY) {
        if (size <= 0f) size = 1f;
        boolean haveX = posSet(posX), haveY = posSet(posY);
        switch (ctl) {
        case STICK: {
            float r = 168f * s * size;
            return new float[]{ haveX ? posX * w : 200f * s, haveY ? posY * h : h - 200f * s, r };
        }
        case A: case B: case X: case Y: {
            float d = 152f * s * size;
            float acx = w - 275f * s, acy = h - 250f * s;
            float ox = ctl == A ? 0f : ctl == B ? 1f : ctl == X ? -1f : 0f;
            float oy = ctl == A ? 1f : ctl == B ? 0f : ctl == X ? 0f : -1f;
            float r = 74f * s * size;
            return new float[]{ haveX ? posX * w : acx + ox * d, haveY ? posY * h : acy + oy * d, r };
        }
        case LB: case RB: {
            float pw = 150f * s * size, ph = 62f * s * size;
            float defx = ctl == LB ? 40f * s + pw * 0.5f : w - 40f * s - pw * 0.5f;
            return new float[]{ haveX ? posX * w : defx, haveY ? posY * h : 34f * s + ph * 0.5f,
                    0f, pw, ph };
        }
        case SELECT: case START: {
            float px = 4.2f * s * size;
            float ph = 66f * s * size;
            float pw = (ctl == SELECT ? 6f : 5f) * 8f * px + 48f * s * size;
            float defx = w * 0.5f + (ctl == SELECT ? -140f : 140f) * s;
            return new float[]{ haveX ? posX * w : defx, haveY ? posY * h : h - 78f * s, 0f, pw, ph };
        }
        case SWIPE: {
            float r = 110f * s * size;
            return new float[]{ haveX ? posX * w : w * 0.5f, haveY ? posY * h : h * 0.42f, r };
        }
        case MENU: {
            float pw = 130f * s * size, ph = 54f * s * size;
            return new float[]{ haveX ? posX * w : w * 0.5f, haveY ? posY * h : 30f * s + ph * 0.5f,
                    0f, pw, ph };
        }
        default:
            return new float[]{ 0f, 0f, 0f, 0f, 0f };
        }
    }
}
