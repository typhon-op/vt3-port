/*
 * Host checks for the quick menu's geometry: the panel and row rectangles the menu draws, the row a
 * tap picks, and the label ellipsis the rows are drawn with. The interesting property is the one
 * the port depends on — the bar drawn for row i is inside the band that hit-tests to row i, and a
 * label stays inside the bar it belongs to — so the test asserts those against each other rather
 * than against a copy of the formula.
 *
 * Build: cc -O1 -o /tmp/menutest tools/touchtest/MenuHostTest.c runtime/src/ui/menu_layout.c \
 *            -Iruntime/include -lm
 */
#include "vt3/vt3_menu_layout.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_checks, g_fails;

static void check(int ok, const char *what)
{
    g_checks++;
    if (!ok) {
        g_fails++;
        printf("FAIL %s\n", what);
    }
}

/* Every row's drawn bar must hit-test to that row, at every size the panel is used at. */
static void rows_hit_themselves(float lw, float lh)
{
    char what[160];
    float px, py, pw, ph;
    vt3_menu_panel(lw, lh, &px, &py, &pw, &ph);
    for (int i = 0; i < VT3_MENU_ROWS; i++) {
        vt3_menu_row r = vt3_menu_row_rect(lw, lh, i);
        float cx = r.x + r.w * 0.5f, cy = r.y + r.h * 0.5f;
        snprintf(what, sizeof what, "%gx%g: centre of row %d hits row %d", lw, lh, i, i);
        check(vt3_menu_row_at(cx, cy, lw, lh) == i, what);

        /* The plate's margin beside the bar counts too: a thumb rarely lands dead centre. Half the
         * inset, because the inset itself is scaled by the frame's fit. */
        snprintf(what, sizeof what, "%gx%g: plate margin beside row %d hits row %d", lw, lh, i, i);
        check(vt3_menu_row_at(r.x - (r.x - px) * 0.5f, cy, lw, lh) == i, what);

        /* Top and bottom of the bar itself, just inside. */
        snprintf(what, sizeof what, "%gx%g: top edge of row %d", lw, lh, i);
        check(vt3_menu_row_at(cx, r.y + 1.0f, lw, lh) == i, what);
        snprintf(what, sizeof what, "%gx%g: bottom edge of row %d", lw, lh, i);
        check(vt3_menu_row_at(cx, r.y + r.h - 1.0f, lw, lh) == i, what);
    }
}

/* The whole plate has to be on the frame: a panel whose footer is below the bottom edge is worse
 * than a smaller one, and the fit factor is what guarantees it. */
static void fits_the_frame(float lw, float lh)
{
    char what[200];
    float x, y, w, h, fit = vt3_menu_fit(lw, lh);
    vt3_menu_panel(lw, lh, &x, &y, &w, &h);

    snprintf(what, sizeof what, "%gx%g: fit is 1 or less", lw, lh);
    check(fit > 0.0f && fit <= 1.0f, what);
    snprintf(what, sizeof what, "%gx%g: fit never goes below 0.40", lw, lh);
    check(fit >= 0.40f, what);
    snprintf(what, sizeof what, "%gx%g: the plate is on the frame", lw, lh);
    check(x >= 0.0f && y >= 0.0f && x + w <= lw && y + h <= lh, what);
    /* ... with its margin intact wherever the frame is big enough to keep one. */
    snprintf(what, sizeof what, "%gx%g: the plate keeps its margin", lw, lh);
    check(x >= 9.0f - 0.01f || 2.0f * 10.0f + w > lw, what);
    check(y >= 9.0f - 0.01f || 2.0f * 10.0f + h > lh, what);
}

static void one_size(float lw, float lh)
{
    char what[200];
    float x, y, w, h;
    float fit = vt3_menu_fit(lw, lh);
    vt3_menu_panel(lw, lh, &x, &y, &w, &h);

    snprintf(what, sizeof what, "%gx%g: panel is centred", lw, lh);
    check(fabsf((x + w * 0.5f) - lw * 0.5f) < 0.01f, what);
    check(fabsf((y + h * 0.5f) - lh * 0.5f) < 0.01f, what);
    snprintf(what, sizeof what, "%gx%g: panel width is the clamped width, scaled", lw, lh);
    check(w >= 320.0f * fit - 0.01f && w <= 560.0f * fit + 0.01f, what);

    /* Rows march down the plate with an even gap, inside it, and never overlap. Both the row height
     * and the gap are the full-size ones scaled by the frame's fit. */
    for (int i = 0; i < VT3_MENU_ROWS; i++) {
        vt3_menu_row a = vt3_menu_row_rect(lw, lh, i);
        snprintf(what, sizeof what, "%gx%g: row %d is inside the plate", lw, lh, i);
        check(a.x >= x - 0.01f && a.x + a.w <= x + w + 0.01f, what);
        check(a.y >= y + 0.01f && a.y + a.h <= y + h + 0.01f, what);
        snprintf(what, sizeof what, "%gx%g: row %d has the scaled row height", lw, lh, i);
        check(fabsf(a.h - VT3_MENU_ROW_H * fit) < 0.01f, what);
        if (i == 0) continue;
        vt3_menu_row b = vt3_menu_row_rect(lw, lh, i - 1);
        snprintf(what, sizeof what, "%gx%g: rows %d and %d are one gap apart", lw, lh, i - 1, i);
        check(fabsf((a.y - (b.y + b.h)) - VT3_MENU_ROW_GAP * fit) < 0.01f, what);
    }

    rows_hit_themselves(lw, lh);

    /* Above the rows (the PAUSED heading) and below them (the hint line) nothing is tappable. */
    snprintf(what, sizeof what, "%gx%g: the heading is not a row", lw, lh);
    check(vt3_menu_row_at(x + w * 0.5f, y + 2.0f, lw, lh) == -1, what);
    snprintf(what, sizeof what, "%gx%g: the hints are not a row", lw, lh);
    check(vt3_menu_row_at(x + w * 0.5f, y + h - 2.0f, lw, lh) == -1, what);

    /* Beside the plate: outside. */
    snprintf(what, sizeof what, "%gx%g: left of the plate is not a row", lw, lh);
    check(vt3_menu_row_at(x - 4.0f, y + h * 0.5f, lw, lh) == -1, what);
    snprintf(what, sizeof what, "%gx%g: right of the plate is not a row", lw, lh);
    check(vt3_menu_row_at(x + w + 4.0f, y + h * 0.5f, lw, lh) == -1, what);

    /* The middle of the gap between two rows belongs to the lower one, so every point in the row
     * area picks something and the boundary is not ambiguous. */
    vt3_menu_row r0 = vt3_menu_row_rect(lw, lh, 0);
    vt3_menu_row r1 = vt3_menu_row_rect(lw, lh, 1);
    float mid = r0.y + r0.h + VT3_MENU_ROW_GAP * fit * 0.6f;
    snprintf(what, sizeof what, "%gx%g: the gap's lower half goes to the lower row", lw, lh);
    check(vt3_menu_row_at(r0.x + r0.w * 0.5f, mid, lw, lh) == 1, what);
    check(r1.y - mid > 0.0f, "the gap midpoint is above row 1");
    /* The boundary itself is the lower row's half of the gap: no point in the gap picks nothing. */
    float halfway = r0.y + r0.h + VT3_MENU_ROW_GAP * fit * 0.5f;
    snprintf(what, sizeof what, "%gx%g: the exact gap midpoint picks a row", lw, lh);
    int at_boundary = vt3_menu_row_at(r0.x + r0.w * 0.5f, halfway, lw, lh);
    check(at_boundary == 0 || at_boundary == 1, what);

    /* Out-of-range rows are empty rects, not garbage. */
    vt3_menu_row none = vt3_menu_row_rect(lw, lh, VT3_MENU_ROWS);
    snprintf(what, sizeof what, "%gx%g: row %d is an empty rect", lw, lh, VT3_MENU_ROWS);
    check(none.w == 0.0f && none.h == 0.0f, what);
    check(vt3_menu_row_rect(lw, lh, -1).w == 0.0f, "row -1 is an empty rect");

    fits_the_frame(lw, lh);
}

/* The rows are drawn with the 8x8 font at 8 * px per glyph, so "it fits" is arithmetic the test can
 * check exactly. */
static void elide_checks(void)
{
    char out[64];
    char what[200];

    check(vt3_menu_elide("Resume", 400.0f, 2.0f, out, sizeof out) == 6 &&
          strcmp(out, "Resume") == 0, "a short label passes through unchanged");

    /* 400 px at 2.0 px per pixel-of-glyph is 25 glyphs: exactly the width, no ellipsis. */
    check(vt3_menu_elide("1234567890123456789012345", 400.0f, 2.0f, out, sizeof out) == 25 &&
          strcmp(out, "1234567890123456789012345") == 0, "a label of exactly the room fits");

    int n = vt3_menu_elide("Touchscreen controls: On", 200.0f, 2.0f, out, sizeof out);
    check(n == 12 && strcmp(out, "Touchscre...") == 0, "a long label is cut and ellipsised");
    check((float)n * 16.0f <= 200.0f + 0.01f, "the ellipsised label fits the room it was given");

    /* No room at all: an empty string, never a stray ellipsis or a crash. */
    check(vt3_menu_elide("Resume", 0.0f, 2.0f, out, sizeof out) == 0 && out[0] == 0,
          "no room yields an empty string");
    check(vt3_menu_elide("Resume", -10.0f, 2.0f, out, sizeof out) == 0, "negative room is empty too");
    check(vt3_menu_elide(NULL, 400.0f, 2.0f, out, sizeof out) == 0, "a null label is empty");

    /* Small caps: the output is always a valid string shorter than the buffer. */
    char tiny[6];
    n = vt3_menu_elide("Touchscreen controls", 4000.0f, 2.0f, tiny, sizeof tiny);
    check(n == 5 && strlen(tiny) == 5, "a short buffer is respected");
    n = vt3_menu_elide("Touchscreen controls", 20.0f, 2.0f, tiny, sizeof tiny);
    check(n >= 0 && (size_t)n < sizeof tiny, "a short buffer with no room stays inside it");

    /* A zero glyph size must not divide by zero. */
    n = vt3_menu_elide("Resume", 100.0f, 0.0f, out, sizeof out);
    check(n >= 0 && (size_t)n < sizeof out, "a zero glyph size is safe");

    /* The row the toggle lives on: the switch tile column is reserved before the label is cut. */
    float rw = 560.0f - 32.0f, pad = 14.0f, tile = 88.0f, px = 2.0f;
    n = vt3_menu_elide("Touchscreen controls: On", rw - pad - tile - pad, px, out, sizeof out);
    snprintf(what, sizeof what, "the toggle row's label fits beside its tile (%s)", out);
    check((float)n * 8.0f * px <= rw - pad - tile - pad + 0.01f, what);
}

int main(void)
{
    /* The sizes the port actually renders at: 4:3, widescreen, the smallest logical frame, a tall
     * phone frame in portrait, and a short one where the plate has to shrink to fit. */
    one_size(640.0f, 480.0f);
    one_size(1280.0f, 720.0f);
    one_size(320.0f, 240.0f);
    one_size(1920.0f, 1080.0f);
    one_size(480.0f, 270.0f);
    /* Below the old 55 % floor: the plate has to keep shrinking instead of running off the frame. */
    one_size(320.0f, 180.0f);
    one_size(200.0f, 160.0f);
    one_size(960.0f, 540.0f);
    one_size(1080.0f, 2400.0f);
    one_size(2560.0f, 1080.0f);

    /* At a full-size frame the plate is exactly what it always was. */
    {
        float x, y, w, h;
        vt3_menu_panel(1920.0f, 1080.0f, &x, &y, &w, &h);
        check(fabsf(w - 560.0f) < 0.01f, "1080p: the plate is 560 wide");
        check(fabsf(h - 376.0f) < 0.01f, "1080p: the plate is 376 tall");
        check(fabsf(y - (1080.0f - 376.0f) * 0.5f) < 0.01f, "1080p: the plate is centred");
        check(vt3_menu_fit(1920.0f, 1080.0f) == 1.0f, "1080p: nothing is scaled");
        check(vt3_menu_fit(1280.0f, 720.0f) == 1.0f, "720p: nothing is scaled");
        check(vt3_menu_fit(0.0f, 0.0f) == 1.0f, "a frame with no size scales nothing");
    }

    elide_checks();

    /* Degenerate input must not crash or index out of bounds. A real caller never passes a frame
     * without a size (the menu's tap path rejects one), so the contract is only "no row, or a row
     * that exists", never a row index off the end. */
    int zero = vt3_menu_row_at(0.0f, 0.0f, 0.0f, 0.0f);
    check(zero == -1 || (zero >= 0 && zero < VT3_MENU_ROWS), "a zero-sized frame yields no row or a real one");

    printf("%d checks, %d failure(s)\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
