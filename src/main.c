/* main.c: window, state machine, screens, widgets, drawing. */
#include <stddef.h>

#include "raylib.h"

#include "font_inter.h"
#include "platform.h"
#include "text.h"

/* ---- look (PLAN.md "Look") ---------------------------------------------------------- */

#define DESIGN_W 720
#define DESIGN_H 560
#define MIN_W    480
#define MIN_H    420

static const Color C_BG = { 0x1B, 0x1F, 0x24, 255 };
static const Color C_TEXT = { 0xEC, 0xE8, 0xE1, 255 };

/* Fonts are loaded at double size and drawn smaller, so they stay sharp. */
#define FONT_TITLE  32
#define FONT_BODY   22
#define FONT_SMALL  17
#define FONT_DIGITS 56

typedef struct {
    Font title;  /* Inter SemiBold, 32 */
    Font body;   /* Inter Regular, 22 */
    Font small;  /* Inter Regular, 17 */
    Font digits; /* Inter SemiBold, 56, digits and ':' only */
} Fonts;

static Fonts fonts;

/* Latin-1, Latin Extended-A, and the ellipsis and typographic quotes the texts use. */
static int glyph_set[(0x100 - 0x20) + 0x80 + 3];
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

/* s = clamp(min(w/720, h/560), 0.75, 2.0) */
static float ui_scale(void)
{
    float sx = (float)GetScreenWidth() / DESIGN_W;
    float sy = (float)GetScreenHeight() / DESIGN_H;
    float s = sx < sy ? sx : sy;
    if (s < 0.75f) s = 0.75f;
    if (s > 2.0f) s = 2.0f;
    return s;
}

static void draw_text_centered(Font f, const char *text, int size, float cx, float y, float s,
                               Color c)
{
    Vector2 m = MeasureTextEx(f, text, size * s, 0);
    DrawTextEx(f, text, (Vector2){ cx - m.x / 2, y }, size * s, 0, c);
}

/* ---- main --------------------------------------------------------------------------- */

int main(void)
{
    SetTraceLogLevel(LOG_ERROR);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI | FLAG_MSAA_4X_HINT);
    InitWindow(DESIGN_W, DESIGN_H, TXT_WINDOW_TITLE);
    SetWindowMinSize(MIN_W, MIN_H);
    SetExitKey(KEY_NULL); /* Esc must not close Eel (the TIMER screen ignores it on purpose) */

    load_fonts();

    while (!WindowShouldClose()) {
        float s = ui_scale();
        float cx = GetScreenWidth() / 2.0f;
        float cy = GetScreenHeight() / 2.0f;

        BeginDrawing();
        ClearBackground(C_BG);
        draw_text_centered(fonts.title, TXT_ASK_TITLE, FONT_TITLE, cx, cy - 16 * s, s, C_TEXT);
        EndDrawing();

        /* Custom frame control (see Makefile): we swap, wait and poll ourselves. */
        SwapScreenBuffer();
        eel_sleep(1.0 / 5.0);
        PollInputEvents();
    }

    unload_fonts();
    CloseWindow();
    return 0;
}
