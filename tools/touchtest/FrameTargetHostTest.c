/*
 * Host checks for the frame-target policy: the 1080-line height ceiling that the default rendering
 * path uses, the aspect it keeps, the explicit high-resolution pins that win over the ceiling, and
 * the 4.5 Mpx budget and per-dimension cap that bound every target.
 *
 * These are the panel classes the port meets (1080p, QHD, QHD+, 4K) as drawable sizes, which is
 * what the shim passes in. A phone is not needed and no window is created: vt3_frame_target() is a
 * pure function of the policy and the drawable. Whether the GPU actually reaches a higher frame
 * rate at this target is a device measurement, not something this test can claim.
 */
#include "vt3/vt3_frame.h"

#include <math.h>
#include <stdio.h>

static int checks, failures;

static void ok(int cond, const char *what)
{
    checks++;
    if (!cond) {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

/* The default path: no pinned height, full scale, the runtime's own budget and dimension cap. */
static void target_default(int dw, int dh, uint32_t *w, uint32_t *h)
{
    vt3_frame_policy p = { 1.0, 0, 4500000.0, 4096.0 };
    vt3_frame_target(&p, dw, dh, w, h);
}

/* The drawable's aspect, within the one-pixel slack the even rounding can cost. */
static int aspect_kept(uint32_t w, uint32_t h, int dw, int dh)
{
    if (h == 0) return 0;
    return fabs((double)w - (double)h * (double)dw / (double)dh) <= 2.0;
}

static int is_even(uint32_t v) { return (v & 1u) == 0; }

static void expect_default(const char *name, int dw, int dh, uint32_t ew, uint32_t eh)
{
    uint32_t w = 0, h = 0;
    char what[160];
    target_default(dw, dh, &w, &h);
    snprintf(what, sizeof what, "%s %dx%d -> %ux%u (got %ux%u)", name, dw, dh, ew, eh, w, h);
    ok(w == ew && h == eh, what);
}

int main(void)
{
    uint32_t w, h;

    /* A 1080p panel already is the ceiling: nothing changes, nothing is upscaled. */
    expect_default("1080p panel", 1920, 1080, 1920, 1080);
    expect_default("1080p 20:9 panel", 2400, 1080, 2400, 1080);

    /* Taller panels render at 1080 lines at their own aspect, not at 1.8x the pixels. */
    expect_default("QHD 2560x1440", 2560, 1440, 1920, 1080);
    expect_default("QHD+ 3120x1440", 3120, 1440, 2340, 1080);
    expect_default("QHD+ 3200x1440", 3200, 1440, 2400, 1080);
    expect_default("1644p 3840x1644", 3840, 1644, 2522, 1080);
    expect_default("ultrawide 3440x1440", 3440, 1440, 2580, 1080);
    expect_default("4K 3840x2160", 3840, 2160, 1920, 1080);
    expect_default("16:10 1920x1200", 1920, 1200, 1728, 1080);

    /* Smaller panels are left alone: the ceiling never upscales. */
    expect_default("720p panel", 1280, 720, 1280, 720);

    /* Every panel class: the default height never exceeds the ceiling, the aspect is kept, and the
     * frame is even-sized (the blit and the letterbox both prefer it). */
    {
        static const int panels[][2] = {
            { 1920, 1080 }, { 2400, 1080 }, { 2340, 1080 }, { 2560, 1440 }, { 3120, 1440 },
            { 3200, 1440 }, { 3440, 1440 }, { 3840, 2160 }, { 4096, 2304 }, { 1280, 720 },
            { 1920, 1200 }, { 2411, 1080 }, { 1080, 2400 }
        };
        for (unsigned i = 0; i < sizeof panels / sizeof panels[0]; i++) {
            char what[160];
            target_default(panels[i][0], panels[i][1], &w, &h);
            snprintf(what, sizeof what, "default %dx%d: height %u <= %d",
                     panels[i][0], panels[i][1], h, VT3_FRAME_MAX_H);
            ok(h <= (uint32_t)VT3_FRAME_MAX_H, what);
            snprintf(what, sizeof what, "default %dx%d: aspect kept (%ux%u)",
                     panels[i][0], panels[i][1], w, h);
            ok(aspect_kept(w, h, panels[i][0], panels[i][1]), what);
            snprintf(what, sizeof what, "default %dx%d: even size (%ux%u)",
                     panels[i][0], panels[i][1], w, h);
            ok(is_even(w) && is_even(h), what);
            snprintf(what, sizeof what, "default %dx%d: no dimension over 4096", panels[i][0], panels[i][1]);
            ok(w <= 4096 && h <= 4096, what);
        }
    }

    /* The scale is applied to the capped frame, so the thermal rungs still lower the frame on a
     * panel taller than the ceiling (85 % and 75 % at SEVERE and CRITICAL). */
    {
        vt3_frame_policy p = { 0.85, 0, 4500000.0, 4096.0 };
        vt3_frame_target(&p, 2560, 1440, &w, &h);
        ok(w == 1632 && h == 918, "QHD at 85 % -> 1632x918");
        ok(h < 1080, "85 % on QHD is below the ceiling");
        p.scale = 0.75;
        vt3_frame_target(&p, 2560, 1440, &w, &h);
        ok(w == 1440 && h == 810, "QHD at 75 % -> 1440x810");
        p.scale = 0.75;
        vt3_frame_target(&p, 1920, 1080, &w, &h);
        ok(w == 1440 && h == 810, "1080p at 75 % -> 1440x810");
        ok(aspect_kept(w, h, 1920, 1080), "75 % on 1080p keeps the aspect");
        p.scale = 2.0;   /* out of range: clamped to 1.0, never an upscale */
        vt3_frame_target(&p, 2560, 1440, &w, &h);
        ok(w == 1920 && h == 1080, "scale 2.0 clamps to 1.0 -> 1920x1080");
    }

    /* The explicit high-resolution options pin a height, and a pin wins over the ceiling. */
    {
        vt3_frame_policy p = { 1.0, 1440, 4500000.0, 4096.0 };
        vt3_frame_target(&p, 2560, 1440, &w, &h);
        ok(w == 2560 && h == 1440, "pinned 1440p on QHD renders 2560x1440");
        ok(h > (uint32_t)VT3_FRAME_MAX_H, "a pinned height is not reduced to the ceiling");
        p.pin_h = 1220;
        vt3_frame_target(&p, 2560, 1440, &w, &h);
        ok(h == 1220 && aspect_kept(w, h, 2560, 1440), "pinned 1220p keeps the aspect");
        p.pin_h = 720;
        vt3_frame_target(&p, 3120, 1440, &w, &h);
        ok(w == 1560 && h == 720, "pinned 720p on QHD+ -> 1560x720");
    }

    /* The 4.5 Mpx budget still bounds a pinned target, and keeps the aspect while doing it. */
    {
        vt3_frame_policy p = { 1.0, 2160, 4500000.0, 4096.0 };
        vt3_frame_target(&p, 3840, 2160, &w, &h);
        ok((double)w * h <= 4500000.0, "pinned 4K stays inside the 4.5 Mpx budget");
        ok((double)w * h > 4400000.0, "pinned 4K is scaled to the budget, not below it");
        ok(aspect_kept(w, h, 3840, 2160), "budget scaling keeps the aspect");
        ok(h > (uint32_t)VT3_FRAME_MAX_H, "the budget does not impose the ceiling");

        p.pin_h = 0;
        p.max_px = 1000000.0;
        vt3_frame_target(&p, 2560, 1440, &w, &h);
        ok((double)w * h <= 1000000.0, "a smaller budget still bounds the default target");
        ok(aspect_kept(w, h, 2560, 1440), "a smaller budget keeps the aspect");

        p.max_px = 0.0;   /* no budget: the ceiling is still what bounds the default */
        vt3_frame_target(&p, 2560, 1440, &w, &h);
        ok(w == 1920 && h == 1080, "no budget still caps the default at 1080 lines");
    }

    /* The per-dimension cap shrinks uniformly. */
    {
        vt3_frame_policy p = { 1.0, 0, 4500000.0, 1280.0 };
        vt3_frame_target(&p, 2560, 1440, &w, &h);
        ok(w == 1280 && h == 720, "4096 cap lowered to 1280 -> 1280x720");
        ok(aspect_kept(w, h, 2560, 1440), "the dimension cap keeps the aspect");
    }

    /* No drawable: the shim's headless fallback. */
    {
        vt3_frame_policy p = { 1.0, 0, 4500000.0, 4096.0 };
        vt3_frame_target(&p, 0, 0, &w, &h);
        ok(w == 1024 && h == 768, "no drawable -> 1024x768");
        vt3_frame_target(&p, -5, 900, &w, &h);
        ok(w == 1024 && h == 768, "a negative drawable -> 1024x768");
        vt3_frame_target(NULL, 1920, 1080, &w, &h);
        ok(w == 1920 && h == 1080, "a NULL policy means the defaults");
    }

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
