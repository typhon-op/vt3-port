/*
 * The quick menu's geometry. See vt3/vt3_menu_layout.h for why it is a module of its own.
 */
#include "vt3/vt3_menu_layout.h"

#include <string.h>

/* The plate's fixed parts, in logical pixels at full size: the PAUSED heading above the rows, and
 * the hint line under them. */
#define PANEL_HEAD 66.0f
#define PANEL_FOOT 34.0f

/* The frame keeps this much clear around the plate. The fit has no lower bound: it shrinks the
 * plate until the margin fits, so a frame too short for the full-size plate gets a smaller plate
 * rather than one running off its edge. The smallest frame the port draws (480x270) still fits at
 * 0.66, so nothing in play reaches a floor -- only a frame forced smaller with --logical shrinks
 * further, and shrinking the plate with it is the right answer there too. */
#define PANEL_MARGIN 10.0f

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static float base_w(float lw)
{
    return clampf(lw * 0.56f, 320.0f, 560.0f);
}

static float base_h(void)
{
    return PANEL_HEAD + (float)VT3_MENU_ROWS * (VT3_MENU_ROW_H + VT3_MENU_ROW_GAP) + PANEL_FOOT;
}

float vt3_menu_fit(float lw, float lh)
{
    if (lw <= 0.0f || lh <= 0.0f) return 1.0f;   /* no frame yet: nothing is drawn or tapped */
    float fw = (lw - 2.0f * PANEL_MARGIN) / base_w(lw);
    float fh = (lh - 2.0f * PANEL_MARGIN) / base_h();
    float fit = fw < fh ? fw : fh;
    return clampf(fit, 0.0f, 1.0f);            /* no more than full size, never negative */
}

void vt3_menu_panel(float lw, float lh, float *x, float *y, float *w, float *h)
{
    float fit = vt3_menu_fit(lw, lh);
    float pw = base_w(lw) * fit;
    float ph = base_h() * fit;
    if (w) *w = pw;
    if (h) *h = ph;
    if (x) *x = (lw - pw) * 0.5f;
    if (y) *y = (lh - ph) * 0.5f;
}

vt3_menu_row vt3_menu_row_rect(float lw, float lh, int row)
{
    vt3_menu_row r = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (row < 0 || row >= VT3_MENU_ROWS) return r;
    float fit = vt3_menu_fit(lw, lh);
    float x, y, w, h;
    vt3_menu_panel(lw, lh, &x, &y, &w, &h);
    /* The bar is inset 16 px from each side of the plate; the arrows live in that margin. */
    r.x = x + 16.0f * fit;
    r.y = y + PANEL_HEAD * fit + (float)row * (VT3_MENU_ROW_H + VT3_MENU_ROW_GAP) * fit;
    r.w = w - 32.0f * fit;
    r.h = VT3_MENU_ROW_H * fit;
    return r;
}

int vt3_menu_row_at(float lx, float ly, float lw, float lh)
{
    float fit = vt3_menu_fit(lw, lh);
    float x, y, w, h;
    vt3_menu_panel(lw, lh, &x, &y, &w, &h);
    if (lx < x || lx > x + w) return -1;          /* beside the plate: not a row */
    float half = VT3_MENU_ROW_GAP * fit * 0.5f;
    float top = y + PANEL_HEAD * fit;
    float step = (VT3_MENU_ROW_H + VT3_MENU_ROW_GAP) * fit;
    /* Each band is the bar plus half the gap on either side, and a band starts exactly where the
     * one above it ended: the two share that edge instead of each rounding it separately, so no
     * point in a gap falls between two rows and picks neither. */
    float lo = top - half;
    for (int i = 0; i < VT3_MENU_ROWS; i++) {
        float hi = top + (float)i * step + VT3_MENU_ROW_H * fit + half;
        if (ly >= lo && ly < hi) return i;
        lo = hi;
    }
    return -1;                                    /* the heading above, or the hints below */
}

int vt3_menu_elide(const char *label, float max_w, float px, char *out, size_t cap)
{
    if (!out || cap == 0) return 0;
    out[0] = '\0';
    if (!label || cap == 1) return 0;

    size_t n = strlen(label);
    float cw = 8.0f * px;                        /* the 8x8 font: one glyph is 8 * px wide */
    int room = cw > 0.0f ? (int)(max_w / cw) : (int)cap - 1;
    if (room < 0) room = 0;

    if ((size_t)room >= n) {                      /* it fits as it is */
        if (n > cap - 1) n = cap - 1;
        memcpy(out, label, n);
        out[n] = '\0';
        return (int)n;
    }
    if (room <= 3) {                              /* no space for an ellipsis: a bare prefix */
        if ((size_t)room > cap - 1) room = (int)cap - 1;
        memcpy(out, label, (size_t)room);
        out[room] = '\0';
        return room;
    }
    int keep = room - 3;
    if ((size_t)keep > cap - 4) keep = (int)cap - 4;
    if (keep < 0) keep = 0;
    memcpy(out, label, (size_t)keep);
    memcpy(out + keep, "...", 3);
    out[keep + 3] = '\0';
    return keep + 3;
}
