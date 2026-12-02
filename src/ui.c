/* ui.c: fonts, input, layout and widgets. See ui.h. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"

#define GLFW_INCLUDE_NONE /* we only need its input callback types */
#include "GLFW/glfw3.h"

#include "font_inter.h"
#include "ui.h"

#define ROUNDNESS   0.5f
#define APPEAR_SECS 0.15

Fonts fonts;
Input in;
Ui ui;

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

void ui_load_fonts(void)
{
    static int digit_set[] = { '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', ':' };

    build_glyph_set();
    fonts.title = load_font(inter_semibold, inter_semibold_len, FONT_TITLE, glyph_set, glyph_count);
    fonts.body = load_font(inter_regular, inter_regular_len, FONT_BODY, glyph_set, glyph_count);
    fonts.small = load_font(inter_regular, inter_regular_len, FONT_SMALL, glyph_set, glyph_count);
    fonts.digits = load_font(inter_semibold, inter_semibold_len, FONT_DIGITS, digit_set,
                             (int)(sizeof digit_set / sizeof digit_set[0]));
}

void ui_unload_fonts(void)
{
    UnloadFont(fonts.title);
    UnloadFont(fonts.body);
    UnloadFont(fonts.small);
    UnloadFont(fonts.digits);
}

/* ---- small helpers ------------------------------------------------------------------ */

float ui_clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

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
    return ui_clampf(sx < sy ? sx : sy, 0.75f, 2.0f);
}

Color ui_fade(Color c)
{
    c.a = (unsigned char)((float)c.a * ui.a);
    return c;
}

/* Starts an appear animation (150 ms ease-out: fade in, slide up by 8 px) for everything
 * drawn until ui_group_end(). `since` is when the thing first became visible. */
void ui_group_begin(double since)
{
    double t = (ui.now - since) / APPEAR_SECS;
    if (t < 1.0) ui.animating = 1;
    t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
    ui.a = (float)(1.0 - (1.0 - t) * (1.0 - t));
    ui.slide = (1.0f - ui.a) * 8.0f * ui.s;
}

void ui_group_end(void)
{
    ui.a = 1.0f;
    ui.slide = 0.0f;
}

/* A rectangle centered horizontally; `top` is in design units from the window center. */
Rectangle ui_rect_at(float top, float w, float h)
{
    return (Rectangle){ ui.cx - w * ui.s / 2, ui.cy + top * ui.s - ui.slide, w * ui.s, h * ui.s };
}

int ui_hit(Rectangle r) { return CheckCollisionPointRec(in.mouse, r); }

/* Inter's line box is about 1.21 em tall and its letters sit around 0.6 em below the top,
 * so this puts the middle of the letters at `mid_y`. */
float ui_text_top(float mid_y, float size_px) { return mid_y - 0.6f * size_px; }

void ui_text_at(Font f, const char *text, int size, float x, float top, Color c)
{
    DrawTextEx(f, text, (Vector2){ x, top - ui.slide }, size * ui.s, 0, ui_fade(c));
}

void ui_text_centered(Font f, const char *text, int size, float top, Color c)
{
    Vector2 m = MeasureTextEx(f, text, size * ui.s, 0);
    ui_text_at(f, text, size, ui.cx - m.x / 2, top, c);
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
float ui_wrapped(Font f, const char *text, int size, float top, float maxw, Color c)
{
    Line lines[MAX_LINES];
    float line_h = size * 1.25f * ui.s;
    int i, n = wrap_text(f, text, size * ui.s, maxw, lines);

    for (i = 0; i < n; i++) {
        char tmp[2 * TB_BYTES];
        int len = lines[i].len < (int)sizeof tmp - 1 ? lines[i].len : (int)sizeof tmp - 1;
        memcpy(tmp, lines[i].start, (size_t)len);
        tmp[len] = '\0';
        ui_text_centered(f, tmp, size, top + i * line_h, c);
    }
    return n * line_h;
}

int ui_wrap_lines(Font f, const char *text, int size, float maxw)
{
    Line lines[MAX_LINES];
    return wrap_text(f, text, size * ui.s, maxw, lines);
}

/* ---- text boxes --------------------------------------------------------------------- */

void tb_init(TextBox *tb, int max)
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
    ui.blink0 = ui.now;
}

static void tb_backspace(TextBox *tb)
{
    if (tb->bytes == 0) return;
    do {
        tb->bytes--;
    } while (tb->bytes > 0 && ((unsigned char)tb->buf[tb->bytes] & 0xC0) == 0x80);
    tb->buf[tb->bytes] = '\0';
    tb->len--;
    ui.blink0 = ui.now;
}

void tb_set(TextBox *tb, const char *utf8)
{
    int size;
    tb_init(tb, tb->max);
    while (*utf8) {
        tb_append(tb, GetCodepoint(utf8, &size));
        utf8 += size > 0 ? size : 1;
    }
}

/* Typing, Backspace and paste. Ctrl+V or Cmd+V pastes the first line of the clipboard. */
void tb_input(TextBox *tb)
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
void ui_box(Rectangle r, const TextBox *tb, const char *placeholder, int focused,
                     int error)
{
    Color fill = (focused || ui_hit(r)) ? C_SURFACE_HI : C_SURFACE;
    float size = FONT_BODY * ui.s;
    float pad = 22 * ui.s;
    float inner_w = r.width - 2 * pad;
    float top = ui_text_top(r.y + r.height / 2, size);
    float tx = r.x + pad;
    Vector2 m = { 0, 0 };

    DrawRectangleRounded(r, ROUNDNESS, 16, ui_fade(fill));
    if (error)
        DrawRectangleRoundedLinesEx(r, ROUNDNESS, 16, 2 * ui.s, ui_fade(C_ERROR));
    else if (focused)
        DrawRectangleRoundedLinesEx(r, ROUNDNESS, 16, 2 * ui.s, ui_fade(C_ACCENT));

    BeginScissorMode((int)(r.x + pad - 4 * ui.s), (int)r.y, (int)(inner_w + 8 * ui.s),
                     (int)r.height);
    if (tb->len == 0) {
        DrawTextEx(fonts.body, placeholder, (Vector2){ tx, top }, size, 0, ui_fade(C_DIM));
    } else {
        m = MeasureTextEx(fonts.body, tb->buf, size, 0);
        if (m.x > inner_w - 4 * ui.s) tx = r.x + pad + inner_w - 4 * ui.s - m.x;
        DrawTextEx(fonts.body, tb->buf, (Vector2){ tx, top }, size, 0, ui_fade(C_TEXT));
    }
    if (focused && fmod(ui.now - ui.blink0, 1.0) < 0.5) {
        float cx = tx + m.x + 2 * ui.s;
        DrawRectangleRec((Rectangle){ cx, r.y + r.height / 2 - size * 0.6f, 2 * ui.s, size * 1.2f },
                         ui_fade(C_TEXT));
    }
    EndScissorMode();
}

/* ---- buttons, links, checkbox ----------------------------------------------------------- */

static void draw_focus_ring(Rectangle r)
{
    float d = 4 * ui.s;
    Rectangle o = { r.x - d, r.y - d, r.width + 2 * d, r.height + 2 * d };
    DrawRectangleRoundedLinesEx(o, ROUNDNESS, 16, 2 * ui.s, ui_fade(C_ACCENT));
}

/* The big accent button (is_main) or a plain one. Returns 1 when clicked. */
int ui_button(Rectangle r, const char *label, int is_main, int focused)
{
    int hover = ui_hit(r);
    Color fill = is_main ? C_ACCENT : C_SURFACE_HI;
    Color ink = is_main ? C_ON_ACCENT : C_TEXT;
    int font_px = is_main ? FONT_BODY : FONT_SMALL;
    Font font = is_main ? fonts.body : fonts.small;
    float size = font_px * ui.s;
    Vector2 m = MeasureTextEx(font, label, size, 0);

    if (hover) fill = ColorBrightness(fill, is_main ? 0.08f : 0.12f);
    DrawRectangleRounded(r, ROUNDNESS, 16, ui_fade(fill));
    if (focused) draw_focus_ring(r);
    DrawTextEx(font, label,
               (Vector2){ r.x + (r.width - m.x) / 2, ui_text_top(r.y + r.height / 2, size) },
               size, 0, ui_fade(ink));
    return hover && in.clicked;
}

/* A small underlined text link, centered on `cx`. Returns 1 when clicked. */
int ui_link(float cx, float top, const char *label, int focused)
{
    float size = FONT_SMALL * ui.s;
    Vector2 m = MeasureTextEx(fonts.small, label, size, 0);
    Rectangle r = { cx - m.x / 2 - 10 * ui.s, top - 6 * ui.s - ui.slide, m.x + 20 * ui.s,
                    size * 1.2f + 12 * ui.s };
    Color c = (ui_hit(r) || focused) ? C_TEXT : C_DIM;
    float ul = top - ui.slide + size * 1.12f;

    DrawTextEx(fonts.small, label, (Vector2){ cx - m.x / 2, top - ui.slide }, size, 0, ui_fade(c));
    DrawRectangleRec((Rectangle){ cx - m.x / 2, ul, m.x, ui.s > 1.4f ? 2.0f : 1.0f }, ui_fade(c));
    if (focused) draw_focus_ring(r);
    return ui_hit(r) && in.clicked;
}

/* A checkbox with a small label, centered on `cx`. Returns 1 when clicked. */
int ui_checkbox(float cx, float mid_y, const char *label, int checked)
{
    float side = 18 * ui.s;
    float gap = 10 * ui.s;
    float size = FONT_SMALL * ui.s;
    Vector2 m = MeasureTextEx(fonts.small, label, size, 0);
    float x = cx - (side + gap + m.x) / 2;
    float y = mid_y - ui.slide - side / 2;
    Rectangle box = { x, y, side, side };
    Rectangle all = { x - 8 * ui.s, y - 8 * ui.s, side + gap + m.x + 16 * ui.s, side + 16 * ui.s };
    int hover = ui_hit(all);

    DrawRectangleRounded(box, 0.3f, 8, ui_fade(checked ? C_ACCENT : (hover ? C_SURFACE_HI : C_SURFACE)));
    if (checked) {
        float t = 2.2f * ui.s;
        DrawLineEx((Vector2){ x + side * 0.24f, y + side * 0.54f },
                   (Vector2){ x + side * 0.43f, y + side * 0.72f }, t, ui_fade(C_ON_ACCENT));
        DrawLineEx((Vector2){ x + side * 0.43f, y + side * 0.72f },
                   (Vector2){ x + side * 0.78f, y + side * 0.30f }, t, ui_fade(C_ON_ACCENT));
    }
    DrawTextEx(fonts.small, label,
               (Vector2){ x + side + gap, ui_text_top(mid_y - ui.slide, size) }, size, 0,
               ui_fade(hover ? C_TEXT : C_DIM));
    return hover && in.clicked;
}

/* Shortens `text` with an ellipsis until it fits in `maxw` pixels. */
void ui_ellipsize(Font f, const char *text, float size_px, float maxw, char *out, size_t n)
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

/* ---- input -------------------------------------------------------------------------- */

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
void ui_read_input(void)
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
    if (ctrl || mod_seen) ui.mod_until = ui.now + 0.3;
    in.paste = v_pressed && (ctrl || v_chord || ui.now < ui.mod_until);

    in.nchars = 0;
    while ((c = GetCharPressed()) != 0)
        if (in.nchars < (int)(sizeof in.chars / sizeof in.chars[0])) in.chars[in.nchars++] = c;

    in.any = in.moved || in.clicked || any_key || in.nchars > 0 || IsWindowResized() ||
             GetMouseWheelMove() != 0.0f;
}


void ui_hook_input(void)
{
    raylib_mouse_callback = glfwSetMouseButtonCallback(glfwGetCurrentContext(), on_mouse_button);
}

void ui_begin_frame(void)
{
    ui.s = ui_scale();
    ui.cx = GetScreenWidth() / 2.0f;
    ui.cy = GetScreenHeight() / 2.0f;
    ui.a = 1.0f;
    ui.slide = 0.0f;
    ui.animating = 0;
}
