/* main.c: window, state machine, screens, widgets, drawing.
 *
 * Eel is written in "immediate mode": every frame, the function for the current screen
 * reads the input and draws the widgets, and a widget tells us if it was clicked. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "raylib.h"

#define GLFW_INCLUDE_NONE /* we only need its input callback types */
#include "GLFW/glfw3.h"

#include "font_inter.h"
#include "platform.h"
#include "text.h"
#include "timeparse.h"

/* ---- look (PLAN.md "Look") ---------------------------------------------------------- */

#define DESIGN_W 720
#define DESIGN_H 560
#define MIN_W    480
#define MIN_H    420

static const Color C_BG = { 0x1B, 0x1F, 0x24, 255 };
static const Color C_SURFACE = { 0x26, 0x2B, 0x33, 255 };
static const Color C_SURFACE_HI = { 0x30, 0x37, 0x42, 255 };
static const Color C_TEXT = { 0xEC, 0xE8, 0xE1, 255 };
static const Color C_DIM = { 0x9A, 0xA3, 0xAD, 255 };
static const Color C_ACCENT = { 0x8C, 0xC7, 0xA8, 255 };
static const Color C_ON_ACCENT = { 0x12, 0x24, 0x1B, 255 };
static const Color C_TRACK = { 0x3A, 0x42, 0x4D, 255 };
static const Color C_ERROR = { 0xE3, 0x9B, 0x9B, 255 };

/* Sizes at scale 1. Fonts are loaded at double size and drawn smaller, so they stay sharp. */
#define FONT_TITLE  32
#define FONT_BODY   22
#define FONT_SMALL  17
#define FONT_DIGITS 56

#define BOX_W       440
#define BOX_H       60
#define BTN_H_PLAIN 48
#define GAP         16
#define ROUNDNESS   0.5f
#define APPEAR_SECS 0.15

typedef struct {
    Font title;  /* Inter SemiBold, 32 */
    Font body;   /* Inter Regular, 22 */
    Font small;  /* Inter Regular, 17 */
    Font digits; /* Inter SemiBold, 56, digits and ':' only */
} Fonts;

static Fonts fonts;

/* Latin-1, Latin Extended-A, and the ellipsis and typographic quotes the texts use. */
static int glyph_set[(0x180 - 0x20) + 3];
static int glyph_count;

static void build_glyph_set(void)
{
    int c, n = 0;
    for (c = 0x20; c < 0x180; c++) {
        if (c >= 0x7F && c < 0xA0) continue; /* control characters */
        glyph_set[n++] = c;
    }
    glyph_set[n++] = 0x2026; /* … */
    glyph_set[n++] = 0x201C; /* “ */
    glyph_set[n++] = 0x201D; /* ” */
    glyph_count = n;
}

static Font load_font(const unsigned char *data, unsigned int len, int size, int *codepoints,
                      int count)
{
    Font f = LoadFontFromMemory(".ttf", data, (int)len, size * 2, codepoints, count);
    SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
    return f;
}

static void load_fonts(void)
{
    static int digit_set[] = { '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', ':' };

    build_glyph_set();
    fonts.title = load_font(inter_semibold, inter_semibold_len, FONT_TITLE, glyph_set, glyph_count);
    fonts.body = load_font(inter_regular, inter_regular_len, FONT_BODY, glyph_set, glyph_count);
    fonts.small = load_font(inter_regular, inter_regular_len, FONT_SMALL, glyph_set, glyph_count);
    fonts.digits = load_font(inter_semibold, inter_semibold_len, FONT_DIGITS, digit_set,
                             (int)(sizeof digit_set / sizeof digit_set[0]));
}

static void unload_fonts(void)
{
    UnloadFont(fonts.title);
    UnloadFont(fonts.body);
    UnloadFont(fonts.small);
    UnloadFont(fonts.digits);
}

/* ---- state -------------------------------------------------------------------------- */

typedef enum {
    SCR_ASK,
    SCR_TIMER
} Screen;

#define TASK_MAX 80
#define TB_BYTES (4 * TASK_MAX + 1) /* room for 80 characters of UTF-8 */

typedef struct {
    char buf[TB_BYTES];
    int bytes; /* bytes used */
    int len;   /* characters (code points) */
    int max;   /* most characters allowed */
} TextBox;

/* What happened this frame. */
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
    float s;         /* scale */
    float cx, cy;    /* window center in pixels */
    float a;         /* alpha of the group being drawn (appear animation) */
    float slide;     /* how far (in pixels) that group is still below its place */
    int animating;   /* an appear animation is running: needs 60 fps */
} Ui;

static struct {
    Screen screen;
    double now;          /* GetTime() at the start of this frame */
    double start;        /* when Eel started, for "time on the computer" */
    double screen_since; /* when the current screen was entered */
    double boost_until;  /* run at 60 fps until then */
    double blink0;       /* the cursor blink restarts at this time */
    double mod_until;    /* Ctrl or Cmd counts as held until then (a Ctrl+V can be quick) */
    int quit;

    char task[TB_BYTES]; /* the current task, kept in memory only */
    int task_secs;       /* its original time, in seconds */
    int timer_total;     /* the length of the countdown now running (the ring's full circle) */
    double end;          /* when it ends, as a GetTime() value */
} g;

static Input in;
static Ui ui;

/* ---- small helpers ------------------------------------------------------------------ */

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static int has_nonspace(const char *s)
{
    for (; *s; s++)
        if (*s != ' ' && *s != '\t') return 1;
    return 0;
}

/* Moves to the start of the next UTF-8 character. */
static const char *utf8_next(const char *p)
{
    p++;
    while (((unsigned char)*p & 0xC0) == 0x80) p++;
    return p;
}

/* s = clamp(min(w/720, h/560), 0.75, 2.0) */
static float ui_scale(void)
{
    float sx = (float)GetScreenWidth() / DESIGN_W;
    float sy = (float)GetScreenHeight() / DESIGN_H;
    return clampf(sx < sy ? sx : sy, 0.75f, 2.0f);
}

static Color fade(Color c)
{
    c.a = (unsigned char)((float)c.a * ui.a);
    return c;
}

/* Starts an appear animation (150 ms ease-out: fade in, slide up by 8 px) for everything
 * drawn until group_end(). `since` is when the thing first became visible. */
static void group_begin(double since)
{
    double t = (g.now - since) / APPEAR_SECS;
    if (t < 1.0) ui.animating = 1;
    t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
    ui.a = (float)(1.0 - (1.0 - t) * (1.0 - t));
    ui.slide = (1.0f - ui.a) * 8.0f * ui.s;
}

static void group_end(void)
{
    ui.a = 1.0f;
    ui.slide = 0.0f;
}

/* A rectangle centered horizontally; `top` is in design units from the window center. */
static Rectangle rect_at(float top, float w, float h)
{
    return (Rectangle){ ui.cx - w * ui.s / 2, ui.cy + top * ui.s - ui.slide, w * ui.s, h * ui.s };
}

static int hit(Rectangle r) { return CheckCollisionPointRec(in.mouse, r); }

/* Inter's line box is about 1.21 em tall and its letters sit around 0.6 em below the top,
 * so this puts the middle of the letters at `mid_y`. */
static float text_top_for_middle(float mid_y, float size_px) { return mid_y - 0.6f * size_px; }

static void draw_text_at(Font f, const char *text, int size, float x, float top, Color c)
{
    DrawTextEx(f, text, (Vector2){ x, top - ui.slide }, size * ui.s, 0, fade(c));
}

static void draw_text_centered(Font f, const char *text, int size, float top, Color c)
{
    Vector2 m = MeasureTextEx(f, text, size * ui.s, 0);
    draw_text_at(f, text, size, ui.cx - m.x / 2, top, c);
}

/* ---- word wrap (titles can be long: they contain the task) ---------------------------- */

typedef struct {
    const char *start;
    int len;
} Line;

#define MAX_LINES 6

static float width_of(Font f, const char *p, const char *end, float size_px)
{
    char tmp[2 * TB_BYTES];
    size_t n = (size_t)(end - p);
    if (n >= sizeof tmp) n = sizeof tmp - 1;
    memcpy(tmp, p, n);
    tmp[n] = '\0';
    return MeasureTextEx(f, tmp, size_px, 0).x;
}

/* Splits `text` into lines no wider than `maxw` pixels, breaking at spaces (or inside a
 * word that is too long on its own). Returns the number of lines. */
static int wrap_text(Font f, const char *text, float size_px, float maxw, Line *lines)
{
    int n = 0;
    const char *p = text;

    while (*p && n < MAX_LINES) {
        const char *fit = NULL;
        const char *w;

        while (*p == ' ') p++;
        if (!*p) break;

        w = p;
        for (;;) {
            while (*w && *w != ' ') w++;
            if (width_of(f, p, w, size_px) > maxw) break;
            fit = w;
            if (!*w) break;
            while (*w == ' ') w++;
            if (!*w) break;
        }
        if (!fit) { /* a single word that is too wide: break it between characters */
            const char *c = p;
            fit = p;
            while (*c) {
                const char *next = utf8_next(c);
                if (fit != p && width_of(f, p, next, size_px) > maxw) break;
                fit = next;
                c = next;
            }
        }
        lines[n].start = p;
        lines[n].len = (int)(fit - p);
        n++;
        p = fit;
    }
    return n;
}

/* Draws centered, wrapped text starting at `top`. Returns its height in pixels. */
static float draw_wrapped(Font f, const char *text, int size, float top, float maxw, Color c)
{
    Line lines[MAX_LINES];
    float line_h = size * 1.25f * ui.s;
    int i, n = wrap_text(f, text, size * ui.s, maxw, lines);

    for (i = 0; i < n; i++) {
        char tmp[2 * TB_BYTES];
        int len = lines[i].len < (int)sizeof tmp - 1 ? lines[i].len : (int)sizeof tmp - 1;
        memcpy(tmp, lines[i].start, (size_t)len);
        tmp[len] = '\0';
        draw_text_centered(f, tmp, size, top + i * line_h, c);
    }
    return n * line_h;
}

/* ---- text boxes --------------------------------------------------------------------- */

static void tb_init(TextBox *tb, int max)
{
    tb->buf[0] = '\0';
    tb->bytes = 0;
    tb->len = 0;
    tb->max = max;
}

static void tb_append(TextBox *tb, int cp)
{
    int n;
    const char *u;

    if (cp < 32 || cp == 127) return; /* control characters */
    if (tb->len >= tb->max) return;
    u = CodepointToUTF8(cp, &n);
    if (n <= 0 || tb->bytes + n >= TB_BYTES) return;
    memcpy(tb->buf + tb->bytes, u, (size_t)n);
    tb->bytes += n;
    tb->buf[tb->bytes] = '\0';
    tb->len++;
    g.blink0 = g.now;
}

static void tb_backspace(TextBox *tb)
{
    if (tb->bytes == 0) return;
    do {
        tb->bytes--;
    } while (tb->bytes > 0 && ((unsigned char)tb->buf[tb->bytes] & 0xC0) == 0x80);
    tb->buf[tb->bytes] = '\0';
    tb->len--;
    g.blink0 = g.now;
}

static void tb_set(TextBox *tb, const char *utf8)
{
    int size;
    tb_init(tb, tb->max);
    while (*utf8) {
        tb_append(tb, GetCodepoint(utf8, &size));
        utf8 += size > 0 ? size : 1;
    }
}

/* Typing, Backspace and paste. Ctrl+V or Cmd+V pastes the first line of the clipboard. */
static void tb_input(TextBox *tb)
{
    int i;

    for (i = 0; i < in.nchars; i++) tb_append(tb, in.chars[i]);
    if (in.backspace) tb_backspace(tb);
    if (in.paste) {
        const char *clip = GetClipboardText();
        while (clip && *clip && *clip != '\n' && *clip != '\r') {
            int size;
            tb_append(tb, GetCodepoint(clip, &size));
            clip += size > 0 ? size : 1;
        }
    }
}

/* A rounded text box. The text is cut off at the left when it doesn't fit, so the end
 * (where the cursor is) is always in view. */
static void draw_box(Rectangle r, const TextBox *tb, const char *placeholder, int focused,
                     int error)
{
    Color fill = (focused || hit(r)) ? C_SURFACE_HI : C_SURFACE;
    float size = FONT_BODY * ui.s;
    float pad = 22 * ui.s;
    float inner_w = r.width - 2 * pad;
    float top = text_top_for_middle(r.y + r.height / 2, size);
    float tx = r.x + pad;
    Vector2 m = { 0, 0 };

    DrawRectangleRounded(r, ROUNDNESS, 16, fade(fill));
    if (error)
        DrawRectangleRoundedLinesEx(r, ROUNDNESS, 16, 2 * ui.s, fade(C_ERROR));
    else if (focused)
        DrawRectangleRoundedLinesEx(r, ROUNDNESS, 16, 2 * ui.s, fade(C_ACCENT));

    BeginScissorMode((int)(r.x + pad - 4 * ui.s), (int)r.y, (int)(inner_w + 8 * ui.s),
                     (int)r.height);
    if (tb->len == 0) {
        DrawTextEx(fonts.body, placeholder, (Vector2){ tx, top }, size, 0, fade(C_DIM));
    } else {
        m = MeasureTextEx(fonts.body, tb->buf, size, 0);
        if (m.x > inner_w - 4 * ui.s) tx = r.x + pad + inner_w - 4 * ui.s - m.x;
        DrawTextEx(fonts.body, tb->buf, (Vector2){ tx, top }, size, 0, fade(C_TEXT));
    }
    if (focused && fmod(g.now - g.blink0, 1.0) < 0.5) {
        float cx = tx + m.x + 2 * ui.s;
        DrawRectangleRec((Rectangle){ cx, r.y + r.height / 2 - size * 0.6f, 2 * ui.s, size * 1.2f },
                         fade(C_TEXT));
    }
    EndScissorMode();
}

/* ---- buttons, links, checkbox ----------------------------------------------------------- */

static void draw_focus_ring(Rectangle r)
{
    float d = 4 * ui.s;
    Rectangle o = { r.x - d, r.y - d, r.width + 2 * d, r.height + 2 * d };
    DrawRectangleRoundedLinesEx(o, ROUNDNESS, 16, 2 * ui.s, fade(C_ACCENT));
}

/* The big accent button (is_main) or a plain one. Returns 1 when clicked. */
static int draw_button(Rectangle r, const char *label, int is_main, int focused)
{
    int hover = hit(r);
    Color fill = is_main ? C_ACCENT : C_SURFACE_HI;
    Color ink = is_main ? C_ON_ACCENT : C_TEXT;
    int font_px = is_main ? FONT_BODY : FONT_SMALL;
    Font font = is_main ? fonts.body : fonts.small;
    float size = font_px * ui.s;
    Vector2 m = MeasureTextEx(font, label, size, 0);

    if (hover) fill = ColorBrightness(fill, is_main ? 0.08f : 0.12f);
    DrawRectangleRounded(r, ROUNDNESS, 16, fade(fill));
    if (focused) draw_focus_ring(r);
    DrawTextEx(font, label,
               (Vector2){ r.x + (r.width - m.x) / 2, text_top_for_middle(r.y + r.height / 2, size) },
               size, 0, fade(ink));
    return hover && in.clicked;
}

/* A small underlined text link, centered on `cx`. Returns 1 when clicked. */
static int draw_link(float cx, float top, const char *label, int focused)
{
    float size = FONT_SMALL * ui.s;
    Vector2 m = MeasureTextEx(fonts.small, label, size, 0);
    Rectangle r = { cx - m.x / 2 - 10 * ui.s, top - 6 * ui.s - ui.slide, m.x + 20 * ui.s,
                    size * 1.2f + 12 * ui.s };
    Color c = (hit(r) || focused) ? C_TEXT : C_DIM;
    float ul = top - ui.slide + size * 1.12f;

    DrawTextEx(fonts.small, label, (Vector2){ cx - m.x / 2, top - ui.slide }, size, 0, fade(c));
    DrawRectangleRec((Rectangle){ cx - m.x / 2, ul, m.x, ui.s > 1.4f ? 2.0f : 1.0f }, fade(c));
    if (focused) draw_focus_ring(r);
    return hit(r) && in.clicked;
}

/* A checkbox with a small label, centered on `cx`. Returns 1 when clicked. */
static int draw_checkbox(float cx, float mid_y, const char *label, int checked)
{
    float side = 18 * ui.s;
    float gap = 10 * ui.s;
    float size = FONT_SMALL * ui.s;
    Vector2 m = MeasureTextEx(fonts.small, label, size, 0);
    float x = cx - (side + gap + m.x) / 2;
    float y = mid_y - ui.slide - side / 2;
    Rectangle box = { x, y, side, side };
    Rectangle all = { x - 8 * ui.s, y - 8 * ui.s, side + gap + m.x + 16 * ui.s, side + 16 * ui.s };
    int hover = hit(all);

    DrawRectangleRounded(box, 0.3f, 8, fade(checked ? C_ACCENT : (hover ? C_SURFACE_HI : C_SURFACE)));
    if (checked) {
        float t = 2.2f * ui.s;
        DrawLineEx((Vector2){ x + side * 0.24f, y + side * 0.54f },
                   (Vector2){ x + side * 0.43f, y + side * 0.72f }, t, fade(C_ON_ACCENT));
        DrawLineEx((Vector2){ x + side * 0.43f, y + side * 0.72f },
                   (Vector2){ x + side * 0.78f, y + side * 0.30f }, t, fade(C_ON_ACCENT));
    }
    DrawTextEx(fonts.small, label,
               (Vector2){ x + side + gap, text_top_for_middle(mid_y - ui.slide, size) }, size, 0,
               fade(hover ? C_TEXT : C_DIM));
    return hover && in.clicked;
}

/* ---- ASK ---------------------------------------------------------------------------- */

static struct {
    TextBox task, time;
    int focus;            /* 0 = task box, 1 = time box */
    int shown_time;       /* was the time box visible last frame? */
    int shown_enter;      /* ...and the Enter button? */
    double time_since;    /* when each of them last appeared */
    double enter_since;
    int late;             /* after 22:00 local time */
    int autostart;        /* the "Start Eel when I log in" checkbox */
} ask;

static void go(Screen s)
{
    g.screen = s;
    g.screen_since = g.now;
    g.boost_until = g.now + 1.0;
}

static void go_ask(void)
{
    time_t t = time(NULL);
    struct tm *lt = localtime(&t);

    tb_init(&ask.task, TASK_MAX);
    tb_init(&ask.time, 16);
    ask.focus = 0;
    ask.shown_time = ask.shown_enter = 0;
    ask.late = lt != NULL && (lt->tm_hour >= 22 || lt->tm_hour < 5);
    g.blink0 = g.now;
    go(SCR_ASK);
}

static void start_task(const char *task, int seconds)
{
    snprintf(g.task, sizeof g.task, "%s", task);
    g.task_secs = seconds;
    g.timer_total = seconds;
    g.end = g.now + seconds; /* an end time, not a counter: stays right after slow frames */
    go(SCR_TIMER);
}

static void screen_ask(void)
{
    int secs = 0;
    int task_ok = has_nonspace(ask.task.buf);
    int time_valid = eel_parse_duration(ask.time.buf, &secs) == 0;
    int show_time = task_ok;
    int show_enter = show_time && time_valid;
    int time_error = show_time && ask.time.len > 0 && !time_valid;
    int start = 0;
    TextBox *focused;
    Rectangle task_r, time_r, enter_r;
    float maxw = fminf(640 * ui.s, (float)GetScreenWidth() - 48 * ui.s);

    if (show_time && !ask.shown_time) ask.time_since = g.now;
    if (show_enter && !ask.shown_enter) ask.enter_since = g.now;
    ask.shown_time = show_time;
    ask.shown_enter = show_enter;
    if (!show_time) ask.focus = 0;

    /* keyboard: Tab moves between the boxes, Enter moves on */
    if (in.tab && show_time) {
        ask.focus = 1 - ask.focus;
        g.blink0 = g.now;
    }
    focused = ask.focus ? &ask.time : &ask.task;
    tb_input(focused);
    if (in.enter) {
        if (ask.focus == 0) {
            if (show_time) {
                ask.focus = 1;
                g.blink0 = g.now;
            }
        } else if (show_enter) {
            start = 1;
        }
    }

    /* the group of things that appear with the screen */
    group_begin(g.screen_since);
    if (ask.late)
        draw_text_centered(fonts.small, TXT_ASK_LATE, FONT_SMALL, ui.cy - 205 * ui.s, C_DIM);
    draw_wrapped(fonts.title, TXT_ASK_TITLE, FONT_TITLE, ui.cy - 118 * ui.s, maxw, C_TEXT);
    task_r = rect_at(-30, BOX_W, BOX_H);
    draw_box(task_r, &ask.task, TXT_TASK_PLACEHOLDER, ask.focus == 0, 0);
    if (draw_checkbox(ui.cx, ui.cy + 244 * ui.s, TXT_AUTOSTART, ask.autostart))
        ask.autostart = !ask.autostart;
    group_end();

    /* the time box slides in once there's a task */
    time_r = rect_at(-30 + BOX_H + GAP, BOX_W, BOX_H);
    if (show_time) {
        group_begin(ask.time_since);
        time_r = rect_at(-30 + BOX_H + GAP, BOX_W, BOX_H);
        draw_box(time_r, &ask.time, TXT_TIME_PLACEHOLDER, ask.focus == 1, time_error);
        group_end();
    }

    /* ...and the Enter button once the time is valid */
    enter_r = rect_at(-30 + 2 * (BOX_H + GAP), BOX_W, BOX_H);
    if (show_enter) {
        group_begin(ask.enter_since);
        enter_r = rect_at(-30 + 2 * (BOX_H + GAP), BOX_W, BOX_H);
        if (draw_button(enter_r, TXT_ENTER, 1, 0)) start = 1;
        group_end();
    }

    if (in.clicked) {
        if (hit(task_r)) ask.focus = 0;
        else if (show_time && hit(time_r)) ask.focus = 1;
    }

    if (start) start_task(ask.task.buf, secs);
}

/* ---- TIMER -------------------------------------------------------------------------- */

#define TIMER_SQUARE   320
#define RING_OUTER     120
#define RING_THICKNESS 12

/* "mm:ss", or "h:mm:ss" from one hour up. */
static void format_clock(char *out, size_t n, int secs)
{
    if (secs >= 3600)
        snprintf(out, n, "%d:%02d:%02d", secs / 3600, secs / 60 % 60, secs % 60);
    else
        snprintf(out, n, "%02d:%02d", secs / 60, secs % 60);
}

/* Shortens `text` with an ellipsis until it fits in `maxw` pixels. */
static void ellipsize(Font f, const char *text, float size_px, float maxw, char *out, size_t n)
{
    size_t len;

    snprintf(out, n, "%s", text);
    if (MeasureTextEx(f, out, size_px, 0).x <= maxw) return;

    len = strlen(out);
    while (len > 0) {
        char tmp[TB_BYTES + 4];
        size_t keep;
        do {
            len--;
        } while (len > 0 && ((unsigned char)out[len] & 0xC0) == 0x80);
        keep = len;
        while (keep > 0 && out[keep - 1] == ' ') keep--; /* no space before the ellipsis */
        memcpy(tmp, out, keep);
        strcpy(tmp + keep, "…");
        if (MeasureTextEx(f, tmp, size_px, 0).x <= maxw || len == 0) {
            snprintf(out, n, "%s", tmp);
            return;
        }
    }
}

/* The big digits. Inter's digits have different widths, which would make the clock
 * wobble as it counts, so each character gets a fixed cell and is centered in it. */
static void draw_clock(const char *text, float mid_x, float mid_y, float max_w)
{
    float size = FONT_DIGITS * ui.s;
    float total = 0;
    const char *c;
    float digit_cell = 0, colon_cell;
    char one[2] = { 0, 0 };
    float x, top, k;

    for (one[0] = '0'; one[0] <= '9'; one[0]++) {
        float w = MeasureTextEx(fonts.digits, one, size, 0).x;
        if (w > digit_cell) digit_cell = w;
    }
    colon_cell = MeasureTextEx(fonts.digits, ":", size, 0).x;
    for (c = text; *c; c++) total += (*c == ':') ? colon_cell : digit_cell;

    /* a 12 hour timer has more digits: shrink so it still fits inside the ring */
    k = total > max_w ? max_w / total : 1.0f;
    size *= k;
    digit_cell *= k;
    colon_cell *= k;
    total *= k;

    x = mid_x - total / 2;
    top = text_top_for_middle(mid_y, size) - ui.slide;
    for (c = text; *c; c++) {
        float cell = (*c == ':') ? colon_cell : digit_cell;
        float w;
        one[0] = *c;
        w = MeasureTextEx(fonts.digits, one, size, 0).x;
        DrawTextEx(fonts.digits, one, (Vector2){ x + (cell - w) / 2, top }, size, 0, fade(C_TEXT));
        x += cell;
    }
}

/* Returns 1 when "Done early" was clicked. */
static int draw_timer_face(double left_secs)
{
    Rectangle sq = rect_at(-170, TIMER_SQUARE, TIMER_SQUARE);
    Vector2 center = { ui.cx, ui.cy + (-170 + TIMER_SQUARE / 2 - 14) * ui.s - ui.slide };
    float outer = RING_OUTER * ui.s;
    float inner = (RING_OUTER - RING_THICKNESS) * ui.s;
    float frac = g.timer_total > 0 ? (float)(left_secs / g.timer_total) : 0.0f;
    char clock_text[16], label[TB_BYTES + 4];
    float label_mid = ui.cy + 123 * ui.s - ui.slide;
    int secs_shown = (int)ceil(left_secs);

    frac = clampf(frac, 0.0f, 1.0f);
    if (secs_shown < 0) secs_shown = 0;

    DrawRectangleRounded(sq, 0.35f, 32, fade(C_SURFACE));
    DrawRing(center, inner, outer, 0.0f, 360.0f, 128, fade(C_TRACK));
    /* the ring starts full and empties clockwise from 12 o'clock */
    if (frac > 0.0f)
        DrawRing(center, inner, outer, -90.0f + 360.0f * (1.0f - frac), 270.0f, 128, fade(C_ACCENT));

    format_clock(clock_text, sizeof clock_text, secs_shown);
    draw_clock(clock_text, center.x, center.y, 2 * inner - 24 * ui.s);

    ellipsize(fonts.small, g.task, FONT_SMALL * ui.s, (TIMER_SQUARE - 56) * ui.s, label, sizeof label);
    {
        float size = FONT_SMALL * ui.s;
        Vector2 m = MeasureTextEx(fonts.small, label, size, 0);
        DrawTextEx(fonts.small, label, (Vector2){ ui.cx - m.x / 2, text_top_for_middle(label_mid, size) },
                   size, 0, fade(C_DIM));
    }

    return draw_link(ui.cx, ui.cy + 178 * ui.s, TXT_DONE_EARLY, 0);
}

static void screen_timer(void)
{
    int done_early;

    /* Esc does nothing here, on purpose. */
    group_begin(g.screen_since);
    done_early = draw_timer_face(g.end - g.now);
    group_end();

    if (done_early) go_ask(); /* temporary: milestone 5 sends this to CHECK_IN */
}

/* ---- screenshots for developers (EEL_SCREENSHOT) -------------------------------------- */

/* With EEL_SCREENSHOT=path.png set, Eel goes through its screens with fake input, writes
 * path-ask.png, path-timer.png, ... and quits. Without that variable none of this runs
 * and nothing is ever written. */
typedef struct {
    const char *name;
    void (*setup)(void);
} ShotStep;

static struct {
    char prefix[512];
    int active;
    int step;
    int frame;
} shot;

#define SHOT_SETTLE 30 /* frames to let animations finish before the picture is taken */

static void shot_ask(void)
{
    tb_set(&ask.task, "Write the quarterly report");
    tb_set(&ask.time, "45");
}

static void shot_timer(void)
{
    start_task("Write the quarterly report", 45 * 60);
    g.end = g.now + 14 * 60 + 32;
}

static const ShotStep shot_steps[] = {
    { "ask", shot_ask },
    { "timer", shot_timer },
};

static void shot_init(void)
{
    const char *path = getenv("EEL_SCREENSHOT");
    size_t n;

    if (!path || !*path) return;
    snprintf(shot.prefix, sizeof shot.prefix, "%s", path);
    n = strlen(shot.prefix);
    if (n > 4 && strcmp(shot.prefix + n - 4, ".png") == 0) shot.prefix[n - 4] = '\0';
    shot.active = 1;
}

/* Called after each frame is drawn and before it is shown. */
static void shot_after_draw(void)
{
    if (!shot.active) return;
    if (shot.frame == 0) shot_steps[shot.step].setup();
    shot.frame++;
    if (shot.frame >= SHOT_SETTLE) {
        char path[sizeof shot.prefix + 32];
        Image img = LoadImageFromScreen();
        snprintf(path, sizeof path, "%s-%s.png", shot.prefix, shot_steps[shot.step].name);
        ExportImage(img, path);
        UnloadImage(img);
        shot.frame = 0;
        if (++shot.step >= (int)(sizeof shot_steps / sizeof shot_steps[0])) g.quit = 1;
    }
}

/* ---- main loop ---------------------------------------------------------------------- */

/* A mouse click can be over before the next poll: IsMouseButtonPressed() would miss it
 * (a quick tap on a trackpad, say). So we also hook GLFW's mouse button callback, which
 * runs for every click, remember that one happened, and then call raylib's own callback. */
static GLFWmousebuttonfun raylib_mouse_callback;
static int click_latched;

static void on_mouse_button(GLFWwindow *window, int button, int action, int mods)
{
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) click_latched = 1;
    if (raylib_mouse_callback) raylib_mouse_callback(window, button, action, mods);
}

/* Key presses come from raylib's queue of key-down events, not from IsKeyPressed(): that
 * compares the key state at two polls, so a quick tap that is over before the next poll
 * would be missed. The queue never misses one. */
static void read_input(void)
{
    int c, k, ctrl, mod_seen = 0, v_pressed = 0, v_chord = 0, any_key = 0;
    Vector2 d = GetMouseDelta();

    in.enter = in.esc = in.tab = in.up = in.down = in.backspace = in.paste = 0;
    in.mouse = GetMousePosition();
    in.moved = d.x != 0 || d.y != 0;
    in.clicked = click_latched || IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    click_latched = 0;

    while ((k = GetKeyPressed()) != 0) {
        any_key = 1;
        switch (k) {
        case KEY_ENTER:
        case KEY_KP_ENTER: in.enter = 1; break;
        case KEY_ESCAPE: in.esc = 1; break;
        case KEY_TAB: in.tab = 1; break;
        case KEY_UP: in.up = 1; break;
        case KEY_DOWN: in.down = 1; break;
        case KEY_BACKSPACE: in.backspace = 1; break;
        case KEY_LEFT_CONTROL:
        case KEY_RIGHT_CONTROL:
        case KEY_LEFT_SUPER:
        case KEY_RIGHT_SUPER: mod_seen = 1; break;
        case KEY_V:
            v_pressed = 1;
            if (mod_seen) v_chord = 1; /* Ctrl or Cmd went down before V, even if already up */
            break;
        default: break;
        }
    }
    /* holding a key down repeats it */
    if (IsKeyPressedRepeat(KEY_UP)) in.up = 1;
    if (IsKeyPressedRepeat(KEY_DOWN)) in.down = 1;
    if (IsKeyPressedRepeat(KEY_BACKSPACE)) in.backspace = 1;

    in.shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL) ||
           IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);
    if (ctrl || mod_seen) g.mod_until = g.now + 0.3;
    in.paste = v_pressed && (ctrl || v_chord || g.now < g.mod_until);

    in.nchars = 0;
    while ((c = GetCharPressed()) != 0)
        if (in.nchars < (int)(sizeof in.chars / sizeof in.chars[0])) in.chars[in.nchars++] = c;

    in.any = in.moved || in.clicked || any_key || in.nchars > 0 || IsWindowResized() ||
             GetMouseWheelMove() != 0.0f;
}

/* 60 fps for a second after any input or while an animation runs, otherwise 15 fps on the
 * timer and 5 fps everywhere else. */
static double frame_seconds(void)
{
    int fps = 5;
    if (g.screen == SCR_TIMER) fps = 15;
    if (g.now < g.boost_until || ui.animating || shot.active) fps = 60;
    return 1.0 / fps;
}

#define INPUT_TICK_SECS (1.0 / 30)

int main(void)
{
    double next_draw = 0.0;

    SetTraceLogLevel(LOG_ERROR);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI | FLAG_MSAA_4X_HINT);
    InitWindow(DESIGN_W, DESIGN_H, TXT_WINDOW_TITLE);
    SetWindowMinSize(MIN_W, MIN_H);
    SetExitKey(KEY_NULL); /* Esc must not close Eel (the TIMER screen ignores it on purpose) */
    raylib_mouse_callback = glfwSetMouseButtonCallback(glfwGetCurrentContext(), on_mouse_button);

    load_fonts();
    shot_init();
    g.now = GetTime();
    g.start = g.now;
    go_ask();

    /* Custom frame control (see Makefile): we poll events, draw, swap and wait ourselves.
     * Input is polled on a steady 30 Hz tick even when nothing is drawn, so no key press
     * or click is lost at 5 fps. Whenever input arrives, a frame is drawn right away. */
    while (!WindowShouldClose() && !g.quit) {
        g.now = GetTime();
        read_input();
        if (in.any) g.boost_until = g.now + 1.0;

        if (in.any || g.now >= next_draw) {
            ui.s = ui_scale();
            ui.cx = GetScreenWidth() / 2.0f;
            ui.cy = GetScreenHeight() / 2.0f;
            ui.a = 1.0f;
            ui.slide = 0.0f;
            ui.animating = 0;

            BeginDrawing();
            ClearBackground(C_BG);
            switch (g.screen) {
            case SCR_ASK: screen_ask(); break;
            case SCR_TIMER: screen_timer(); break;
            }
            EndDrawing();
            shot_after_draw();
            SwapScreenBuffer();
            next_draw = g.now + frame_seconds();
        }

        {
            double nap = next_draw - GetTime();
            eel_sleep(nap < INPUT_TICK_SECS ? nap : INPUT_TICK_SECS);
        }
        PollInputEvents();
    }

    unload_fonts();
    CloseWindow();
    return 0;
}
