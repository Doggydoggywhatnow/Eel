/* ui.h: fonts, input, layout and the few widgets Eel needs (text box, button, link,
 * checkbox). It knows nothing about Eel's screens: those are in main.c.
 *
 * Eel is written in "immediate mode": every frame, the function for the current screen
 * reads the input and draws the widgets, and a widget tells us if it was clicked. */
#ifndef EEL_UI_H
#define EEL_UI_H

#include <stddef.h>

#include "raylib.h"

/* ---- look (PLAN.md "Look") ---------------------------------------------------------- */

#define DESIGN_W 720
#define DESIGN_H 560
#define MIN_W    480
#define MIN_H    420

#define C_BG         ((Color){ 0x1B, 0x1F, 0x24, 255 })
#define C_SURFACE    ((Color){ 0x26, 0x2B, 0x33, 255 })
#define C_SURFACE_HI ((Color){ 0x30, 0x37, 0x42, 255 })
#define C_TEXT       ((Color){ 0xEC, 0xE8, 0xE1, 255 })
#define C_DIM        ((Color){ 0x9A, 0xA3, 0xAD, 255 })
#define C_ACCENT     ((Color){ 0x8C, 0xC7, 0xA8, 255 })
#define C_ON_ACCENT  ((Color){ 0x12, 0x24, 0x1B, 255 })
#define C_TRACK      ((Color){ 0x3A, 0x42, 0x4D, 255 })
#define C_ERROR      ((Color){ 0xE3, 0x9B, 0x9B, 255 })

/* Sizes at scale 1. Fonts are loaded at double size and drawn smaller, so they stay sharp. */
#define FONT_TITLE  32
#define FONT_BODY   22
#define FONT_SMALL  17
#define FONT_DIGITS 56

#define BOX_W       440
#define BOX_H       60
#define BTN_H_PLAIN 48
#define GAP         16

typedef struct {
    Font title;  /* Inter SemiBold, 32 */
    Font body;   /* Inter Regular, 22 */
    Font small;  /* Inter Regular, 17 */
    Font digits; /* Inter SemiBold, 56, digits and ':' only */
} Fonts;

extern Fonts fonts;

void ui_load_fonts(void);
void ui_unload_fonts(void);

/* ---- per-frame state ---------------------------------------------------------------- */

/* What happened this frame (filled by ui_read_input). */
typedef struct {
    Vector2 mouse;
    int moved, clicked;
    int enter, esc, tab, shift, up, down, backspace, paste;
    int chars[16];
    int nchars;
    int any; /* any input at all: speeds the frame rate up for a moment */
} Input;

/* Drawing state for the current frame. */
typedef struct {
    double now;       /* GetTime() at the start of this frame */
    double blink0;    /* the cursor blink restarts at this time */
    double mod_until; /* Ctrl or Cmd counts as held until then (a Ctrl+V can be quick) */
    float s;          /* scale */
    float cx, cy;     /* window center in pixels */
    float a;          /* alpha of the group being drawn (appear animation) */
    float slide;      /* how far (in pixels) that group is still below its place */
    int animating;    /* an appear animation is running: needs 60 fps */
} Ui;

extern Input in;
extern Ui ui;

/* Hooks the mouse so quick clicks aren't lost. Call once, after InitWindow(). */
void ui_hook_input(void);
/* Reads this frame's keyboard and mouse into `in`. Needs ui.now to be set. */
void ui_read_input(void);
/* Sets the scale, the window center and resets the appear animation. */
void ui_begin_frame(void);

/* ---- layout and text ---------------------------------------------------------------- */

float ui_clampf(float v, float lo, float hi);
Color ui_fade(Color c); /* applies the current group's alpha */

/* Starts an appear animation (150 ms ease-out: fade in, slide up by 8 px) for everything
 * drawn until ui_group_end(). `since` is when the thing first became visible. */
void ui_group_begin(double since);
void ui_group_end(void);

/* A rectangle centered horizontally; `top` is in design units from the window center. */
Rectangle ui_rect_at(float top, float w, float h);
int ui_hit(Rectangle r); /* is the mouse over it? */

/* The y at which text of this size has its letters centered on `mid_y`. */
float ui_text_top(float mid_y, float size_px);
void ui_text_at(Font f, const char *text, int size, float x, float top, Color c);
void ui_text_centered(Font f, const char *text, int size, float top, Color c);
/* Centered, word-wrapped text from `top`. Returns its height in pixels. */
float ui_wrapped(Font f, const char *text, int size, float top, float maxw, Color c);
/* How many lines ui_wrapped() would use (a line is size * UI_LINE_H design units tall). */
#define UI_LINE_H 1.25f
int ui_wrap_lines(Font f, const char *text, int size, float maxw);
/* Shortens `text` with an ellipsis until it fits in `maxw` pixels. */
void ui_ellipsize(Font f, const char *text, float size_px, float maxw, char *out, size_t n);

/* ---- text boxes --------------------------------------------------------------------- */

#define TASK_MAX 80
#define TB_BYTES (4 * TASK_MAX + 1) /* room for 80 characters of UTF-8 */

typedef struct {
    char buf[TB_BYTES];
    int bytes; /* bytes used */
    int len;   /* characters (code points) */
    int max;   /* most characters allowed */
} TextBox;

void tb_init(TextBox *tb, int max);
void tb_set(TextBox *tb, const char *utf8);
/* Typing, Backspace and paste (Ctrl+V or Cmd+V pastes the first line of the clipboard). */
void tb_input(TextBox *tb);

/* A rounded text box. The text is cut off at the left when it doesn't fit, so the end
 * (where the cursor is) is always in view. */
void ui_box(Rectangle r, const TextBox *tb, const char *placeholder, int focused, int error);

/* ---- buttons, links, checkbox (each returns 1 when clicked) --------------------------- */

int ui_button(Rectangle r, const char *label, int is_main, int focused);
int ui_link(float cx, float top, const char *label, int focused);
int ui_checkbox(float cx, float mid_y, const char *label, int checked);

#endif
