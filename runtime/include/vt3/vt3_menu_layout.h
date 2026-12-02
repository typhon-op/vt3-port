/*
 * Where the port's quick menu puts its panel and its rows, in the renderer's logical pixels.
 *
 * One home for the numbers: the panel is drawn from these, and a tap is hit-tested against these,
 * so a row can never be drawn somewhere it cannot be tapped (or tapped somewhere it is not drawn).
 * Pure arithmetic, no renderer and no state, so it is checked on the host (tools/touchtest).
 */
#ifndef VT3_MENU_LAYOUT_H
#define VT3_MENU_LAYOUT_H

#include <stddef.h>

/* The quick menu's rows, in the order they are drawn and dispatched. */
#define VT3_MENU_ROWS 6
#define VT3_MENU_ROW_H 40.0f
#define VT3_MENU_ROW_GAP 6.0f

typedef struct vt3_menu_row {
    float x, y, w, h;
} vt3_menu_row;

/* The scale the whole plate is drawn at: 1 on any frame that can hold it, and a smaller factor on
 * one that cannot, so the panel, the rows and the text shrink together instead of the plate running
 * off a short frame. There is no floor -- the fit only ever shrinks until the plate's margin fits.
 * Callers that draw text multiply their glyph size by this, which is what keeps a label inside its
 * bar on a frame too small for the full-size plate. */
float vt3_menu_fit(float lw, float lh);

/* The panel for a logical frame: centred, 56% of the width clamped to 320..560 px, scaled by
 * vt3_menu_fit. */
void vt3_menu_panel(float lw, float lh, float *x, float *y, float *w, float *h);

/* Row `row`'s drawn bar, or an empty rect for a row out of range. */
vt3_menu_row vt3_menu_row_rect(float lw, float lh, int row);

/* The row a point picks, or -1. The whole panel width counts, and each row's band includes half
 * the gap on either side, so a thumb that lands between two rows still picks one of them.
 * lw and lh are the renderer's logical frame and must be positive (a caller with no frame yet has
 * nothing on screen to hit-test). */
int vt3_menu_row_at(float lx, float ly, float lw, float lh);

/* Shortens a label to max_w at glyph size px: the text unchanged when it fits, otherwise a prefix
 * and "...". The result is NUL-terminated and its length is returned; it is always shorter than
 * cap. This is what stops a long translation from running out of its row and under the switch. */
int vt3_menu_elide(const char *label, float max_w, float px, char *out, size_t cap);

#endif /* VT3_MENU_LAYOUT_H */
