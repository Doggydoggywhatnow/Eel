/* main.c: window, state machine and the screens. The widgets are in ui.c. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "raylib.h"

#include "chime.h"
#include "platform.h"
#include "text.h"
#include "timeparse.h"
#include "ui.h"

/* ---- state -------------------------------------------------------------------------- */

typedef enum {
    SCR_ASK,
    SCR_TIMER,
    SCR_CHECK_IN,
    SCR_REFLECT,
    SCR_WAIT_CHECK
} Screen;

static struct {
    Screen screen;
    double start;        /* when Eel started, for "time on the computer" */
    double screen_since; /* when the current screen was entered */
    double boost_until;  /* run at 60 fps until then */
    int quit;

    char task[TB_BYTES]; /* the current task, kept in memory only */
    int task_secs;       /* its original time, in seconds */
    int timer_total;     /* the length of the countdown now running (the ring's full circle) */
    double end;          /* when it ends, as a GetTime() value */
    int extensions;      /* how many times this task got more time (at most 2) */
    int by_time;         /* CHECK_IN: 1 if time ran out, 0 after "Done early" */

    Sound chime;
    int chime_ready;
} g;


/* ---- small helpers ------------------------------------------------------------------ */

static int has_nonspace(const char *s)
{
    for (; *s; s++)
        if (*s != ' ' && *s != '\t') return 1;
    return 0;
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
    g.screen_since = ui.now;
    g.boost_until = ui.now + 1.0;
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
    ui.blink0 = ui.now;
    go(SCR_ASK);
}

static void start_task(const char *task, int seconds)
{
    snprintf(g.task, sizeof g.task, "%s", task);
    g.task_secs = seconds;
    g.timer_total = seconds;
    g.extensions = 0;
    g.end = ui.now + seconds; /* an end time, not a counter: stays right after slow frames */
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

    if (show_time && !ask.shown_time) ask.time_since = ui.now;
    if (show_enter && !ask.shown_enter) ask.enter_since = ui.now;
    ask.shown_time = show_time;
    ask.shown_enter = show_enter;
    if (!show_time) ask.focus = 0;

    /* keyboard: Tab moves between the boxes, Enter moves on */
    if (in.tab && show_time) {
        ask.focus = 1 - ask.focus;
        ui.blink0 = ui.now;
    }
    focused = ask.focus ? &ask.time : &ask.task;
    tb_input(focused);
    if (in.enter) {
        if (ask.focus == 0) {
            if (show_time) {
                ask.focus = 1;
                ui.blink0 = ui.now;
            }
        } else if (show_enter) {
            start = 1;
        }
    }

    /* the group of things that appear with the screen */
    ui_group_begin(g.screen_since);
    if (ask.late)
        ui_text_centered(fonts.small, TXT_ASK_LATE, FONT_SMALL, ui.cy - 205 * ui.s, C_DIM);
    ui_wrapped(fonts.title, TXT_ASK_TITLE, FONT_TITLE, ui.cy - 118 * ui.s, maxw, C_TEXT);
    task_r = ui_rect_at(-30, BOX_W, BOX_H);
    ui_box(task_r, &ask.task, TXT_TASK_PLACEHOLDER, ask.focus == 0, 0);
    if (ui_checkbox(ui.cx, ui.cy + 244 * ui.s, TXT_AUTOSTART, ask.autostart))
        ask.autostart = !ask.autostart;
    ui_group_end();

    /* the time box slides in once there's a task */
    time_r = ui_rect_at(-30 + BOX_H + GAP, BOX_W, BOX_H);
    if (show_time) {
        ui_group_begin(ask.time_since);
        time_r = ui_rect_at(-30 + BOX_H + GAP, BOX_W, BOX_H);
        ui_box(time_r, &ask.time, TXT_TIME_PLACEHOLDER, ask.focus == 1, time_error);
        ui_group_end();
    }

    /* ...and the Enter button once the time is valid */
    enter_r = ui_rect_at(-30 + 2 * (BOX_H + GAP), BOX_W, BOX_H);
    if (show_enter) {
        ui_group_begin(ask.enter_since);
        enter_r = ui_rect_at(-30 + 2 * (BOX_H + GAP), BOX_W, BOX_H);
        if (ui_button(enter_r, TXT_ENTER, 1, 0)) start = 1;
        ui_group_end();
    }

    if (in.clicked) {
        if (ui_hit(task_r)) ask.focus = 0;
        else if (show_time && ui_hit(time_r)) ask.focus = 1;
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
    top = ui_text_top(mid_y, size) - ui.slide;
    for (c = text; *c; c++) {
        float cell = (*c == ':') ? colon_cell : digit_cell;
        float w;
        one[0] = *c;
        w = MeasureTextEx(fonts.digits, one, size, 0).x;
        DrawTextEx(fonts.digits, one, (Vector2){ x + (cell - w) / 2, top }, size, 0, ui_fade(C_TEXT));
        x += cell;
    }
}

/* Returns 1 when "Done early" was clicked. */
static int draw_timer_face(double left_secs)
{
    Rectangle sq = ui_rect_at(-170, TIMER_SQUARE, TIMER_SQUARE);
    Vector2 center = { ui.cx, ui.cy + (-170 + TIMER_SQUARE / 2 - 14) * ui.s - ui.slide };
    float outer = RING_OUTER * ui.s;
    float inner = (RING_OUTER - RING_THICKNESS) * ui.s;
    float frac = g.timer_total > 0 ? (float)(left_secs / g.timer_total) : 0.0f;
    char clock_text[16], label[TB_BYTES + 4];
    float label_mid = ui.cy + 123 * ui.s - ui.slide;
    int secs_shown = (int)ceil(left_secs);

    frac = ui_clampf(frac, 0.0f, 1.0f);
    if (secs_shown < 0) secs_shown = 0;

    DrawRectangleRounded(sq, 0.35f, 32, ui_fade(C_SURFACE));
    DrawRing(center, inner, outer, 0.0f, 360.0f, 128, ui_fade(C_TRACK));
    /* the ring starts full and empties clockwise from 12 o'clock */
    if (frac > 0.0f)
        DrawRing(center, inner, outer, -90.0f + 360.0f * (1.0f - frac), 270.0f, 128, ui_fade(C_ACCENT));

    format_clock(clock_text, sizeof clock_text, secs_shown);
    draw_clock(clock_text, center.x, center.y, 2 * inner - 24 * ui.s);

    ui_ellipsize(fonts.small, g.task, FONT_SMALL * ui.s, (TIMER_SQUARE - 56) * ui.s, label, sizeof label);
    {
        float size = FONT_SMALL * ui.s;
        Vector2 m = MeasureTextEx(fonts.small, label, size, 0);
        DrawTextEx(fonts.small, label, (Vector2){ ui.cx - m.x / 2, ui_text_top(label_mid, size) },
                   size, 0, ui_fade(C_DIM));
    }

    return ui_link(ui.cx, ui.cy + 178 * ui.s, TXT_DONE_EARLY, 0);
}

static void go_check_in(int timed_out);

static void screen_timer(void)
{
    int done_early;

    /* Esc does nothing here, on purpose. */
    ui_group_begin(g.screen_since);
    done_early = draw_timer_face(g.end - ui.now);
    ui_group_end();

    if (done_early) go_check_in(0); /* no chime */
    else if (ui.now >= g.end) go_check_in(1);
}

/* ---- CHECK_IN, REFLECT, WAIT_CHECK ------------------------------------------------------ */

/* "1h 20m", "45m", "1h"; "less than a minute" under a minute. */
static void format_span(char *out, size_t n, int secs)
{
    int h = secs / 3600, m = secs / 60 % 60;

    if (secs < 60) snprintf(out, n, "%s", TXT_LESS_THAN_A_MINUTE);
    else if (h > 0 && m > 0) snprintf(out, n, "%dh %dm", h, m);
    else if (h > 0) snprintf(out, n, "%dh", h);
    else snprintf(out, n, "%dm", m);
}

/* The widest a block of text may be. */
static float text_width(void) { return fminf(640 * ui.s, (float)GetScreenWidth() - 48 * ui.s); }

/* Moves the focus with the arrow keys, and to whatever the mouse moves over. */
static int move_focus(int focus, int count, const Rectangle *rects)
{
    int i;
    if (in.down) focus = (focus + 1) % count;
    if (in.up) focus = (focus + count - 1) % count;
    if (in.moved)
        for (i = 0; i < count; i++)
            if (ui_hit(rects[i])) focus = i;
    return focus;
}

static void go_turn_off(void)
{
    go_ask(); /* temporary: milestone 6 adds TURN_OFF */
}

static void go_wait_check(void);
static void go_reflect(void);

static struct {
    int focus;
} check;

/* Reaching CHECK_IN because time ran out is the one moment Eel makes a sound, and it
 * tries to bring its window to the front. Some desktops don't allow that; the chime is
 * the main signal anyway. */
static void go_check_in(int timed_out)
{
    g.by_time = timed_out;
    check.focus = 0;
    go(SCR_CHECK_IN);
    if (timed_out) {
        if (g.chime_ready) PlaySound(g.chime);
        RestoreWindow();
        SetWindowFocused();
    }
}

enum { BTN_OFF, BTN_MORE, BTN_NEW };

static void screen_check_in(void)
{
    char title[TB_BYTES + 64], line[160], span[32];
    int elapsed = (int)(ui.now - g.start);
    int can_extend = g.extensions < 2;
    int kind[3], n = 0, i, press = -1;
    Rectangle rects[3];
    float maxw = text_width();
    float title_h, line_h, line_w, total, y, y_more, y_new;

    snprintf(title, sizeof title, g.by_time ? TXT_CHECKIN_TIMES_UP : TXT_CHECKIN_DONE, g.task);
    format_span(span, sizeof span, elapsed);
    snprintf(line, sizeof line, elapsed >= 90 * 60 ? TXT_CHECKIN_LONG : TXT_CHECKIN_ON_COMPUTER, span);

    /* lay the block out centered: title, line, then the three choices */
    title_h = (float)ui_wrap_lines(fonts.title, title, FONT_TITLE, maxw) * FONT_TITLE * UI_LINE_H;
    line_w = maxw * 0.8f; /* narrower, so a long line breaks in the middle, not before the last word */
    line_h = (float)ui_wrap_lines(fonts.body, line, FONT_BODY, line_w) * FONT_BODY * UI_LINE_H;
    total = title_h + 12 + line_h + 32 + BOX_H + GAP + BTN_H_PLAIN + GAP + BTN_H_PLAIN;
    y = -total / 2 - 8;

    ui_group_begin(g.screen_since);
    ui_wrapped(fonts.title, title, FONT_TITLE, ui.cy + y * ui.s, maxw, C_TEXT);
    y += title_h + 12;
    ui_wrapped(fonts.body, line, FONT_BODY, ui.cy + y * ui.s, line_w, C_DIM);
    y += line_h + 32;

    /* 1 is the big default button; 2 (hidden after two extensions) and 3 are plain */
    kind[n] = BTN_OFF;
    rects[n++] = ui_rect_at(y, BOX_W, BOX_H);
    y += BOX_H + GAP;
    y_more = y;
    y += BTN_H_PLAIN + GAP;
    y_new = y;
    if (can_extend) {
        kind[n] = BTN_MORE;
        rects[n++] = ui_rect_at(y_more, BOX_W, BTN_H_PLAIN);
    }
    kind[n] = BTN_NEW;
    rects[n++] = ui_rect_at(y_new, BOX_W, BTN_H_PLAIN);

    if (check.focus >= n) check.focus = 0;
    check.focus = move_focus(check.focus, n, rects);
    if (in.enter) press = check.focus;

    for (i = 0; i < n; i++) {
        const char *label = kind[i] == BTN_OFF ? TXT_BTN_TURN_OFF
                          : kind[i] == BTN_MORE ? TXT_BTN_MORE_TIME : TXT_BTN_NEW_TASK;
        if (ui_button(rects[i], label, kind[i] == BTN_OFF, check.focus == i)) press = i;
    }
    if (!can_extend) {
        float note_h = (float)ui_wrap_lines(fonts.small, TXT_EXTENDED_TWICE, FONT_SMALL, BOX_W * ui.s) *
                       FONT_SMALL * UI_LINE_H;
        ui_wrapped(fonts.small, TXT_EXTENDED_TWICE, FONT_SMALL,
                   ui.cy + (y_more + (BTN_H_PLAIN - note_h) / 2) * ui.s, BOX_W * ui.s, C_DIM);
    }
    ui_group_end();

    if (press >= 0) {
        if (kind[press] == BTN_OFF) go_turn_off();
        else if (kind[press] == BTN_MORE) go_reflect();
        else go_wait_check();
    }
}

/* ---- REFLECT: "I genuinely need more time" asks what's left, then how much more ---- */

static struct {
    TextBox what, time; /* what's left (never used or saved), and how much more */
    int focus;          /* 0 = what's left, 1 = how much more */
    int cap_secs;       /* half the task's original time, at least one minute */
    int shown_enter;
    double enter_since;
} refl;

static void go_reflect(void)
{
    int half_minutes = g.task_secs / 120;
    tb_init(&refl.what, TASK_MAX);
    tb_init(&refl.time, 16);
    refl.focus = 0;
    refl.cap_secs = (half_minutes < 1 ? 1 : half_minutes) * 60;
    refl.shown_enter = 0;
    ui.blink0 = ui.now;
    go(SCR_REFLECT);
}

static void screen_reflect(void)
{
    char placeholder[64], span[32];
    int secs = 0;
    int valid = eel_parse_duration(refl.time.buf, &secs) == 0 && secs <= refl.cap_secs;
    int error = refl.time.len > 0 && !valid;
    int go_on = 0;
    Rectangle what_r, time_r, enter_r;

    format_span(span, sizeof span, refl.cap_secs);
    snprintf(placeholder, sizeof placeholder, TXT_REFLECT_TIME, span);

    if (valid && !refl.shown_enter) refl.enter_since = ui.now;
    refl.shown_enter = valid;

    if (in.esc) { /* back to the check-in, nothing is used */
        check.focus = 0;
        go(SCR_CHECK_IN);
        return;
    }
    if (in.tab) {
        refl.focus = 1 - refl.focus;
        ui.blink0 = ui.now;
    }
    tb_input(refl.focus ? &refl.time : &refl.what);
    if (in.enter) {
        if (refl.focus == 0) {
            refl.focus = 1;
            ui.blink0 = ui.now;
        } else if (valid) {
            go_on = 1;
        }
    }

    ui_group_begin(g.screen_since);
    ui_wrapped(fonts.title, TXT_REFLECT_TITLE, FONT_TITLE, ui.cy - 118 * ui.s, text_width(), C_TEXT);
    what_r = ui_rect_at(-30, BOX_W, BOX_H);
    ui_box(what_r, &refl.what, TXT_REFLECT_PLACEHOLDER, refl.focus == 0, 0);
    time_r = ui_rect_at(-30 + BOX_H + GAP, BOX_W, BOX_H);
    ui_box(time_r, &refl.time, placeholder, refl.focus == 1, error);
    ui_group_end();

    if (valid) {
        ui_group_begin(refl.enter_since);
        enter_r = ui_rect_at(-30 + 2 * (BOX_H + GAP), BOX_W, BOX_H);
        if (ui_button(enter_r, TXT_ENTER, 1, 0)) go_on = 1;
        ui_group_end();
    }

    if (in.clicked) {
        if (ui_hit(what_r)) refl.focus = 0;
        else if (ui_hit(time_r)) refl.focus = 1;
    }

    if (go_on) { /* the timer runs again with the new time */
        g.extensions++;
        g.timer_total = secs;
        g.end = ui.now + secs;
        go(SCR_TIMER);
    }
}

/* ---- WAIT_CHECK: "I have a new task" asks if it could wait until tomorrow ---- */

static struct {
    int focus;
} wait_check;

static void go_wait_check(void)
{
    wait_check.focus = 0;
    go(SCR_WAIT_CHECK);
}

static void screen_wait_check(void)
{
    float maxw = text_width();
    float title_h = (float)ui_wrap_lines(fonts.title, TXT_WAIT_TITLE, FONT_TITLE, maxw) * FONT_TITLE * UI_LINE_H;
    float total = title_h + 32 + BOX_H + GAP + BTN_H_PLAIN;
    float y = -total / 2 - 8;
    Rectangle rects[2];
    int press = -1;

    ui_group_begin(g.screen_since);
    ui_wrapped(fonts.title, TXT_WAIT_TITLE, FONT_TITLE, ui.cy + y * ui.s, maxw, C_TEXT);
    y += title_h + 32;
    rects[0] = ui_rect_at(y, BOX_W, BOX_H);
    rects[1] = ui_rect_at(y + BOX_H + GAP, BOX_W, BTN_H_PLAIN);

    wait_check.focus = move_focus(wait_check.focus, 2, rects);
    if (in.enter) press = wait_check.focus;
    if (ui_button(rects[0], TXT_WAIT_YES, 1, wait_check.focus == 0)) press = 0;
    if (ui_button(rects[1], TXT_WAIT_NO, 0, wait_check.focus == 1)) press = 1;
    ui_group_end();

    if (press == 0) go_turn_off();
    else if (press == 1) go_ask();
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
    g.end = ui.now + 14 * 60 + 32;
}

static void shot_check_in(void)
{
    start_task("Write the quarterly report", 45 * 60);
    g.start = ui.now - 80 * 60; /* "You've been on the computer for 1h 20m." */
    go_check_in(0);
}

static void shot_check_in_long(void)
{
    g.start = ui.now - 100 * 60; /* 90 minutes or more: the longer line */
    g.by_time = 1;
}

static void shot_check_in_limit(void)
{
    g.extensions = 2;
}

static void shot_reflect(void)
{
    g.extensions = 0;
    go_reflect();
    tb_set(&refl.what, "Finish the summary table");
    tb_set(&refl.time, "10");
}

static void shot_wait_check(void)
{
    go_wait_check();
}

static const ShotStep shot_steps[] = {
    { "ask", shot_ask },
    { "timer", shot_timer },
    { "check_in", shot_check_in },
    { "check_in-long", shot_check_in_long },
    { "check_in-limit", shot_check_in_limit },
    { "reflect", shot_reflect },
    { "wait_check", shot_wait_check },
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

/* 60 fps for a second after any input or while an animation runs, otherwise 15 fps on the
 * timer and 5 fps everywhere else. */
static double frame_seconds(void)
{
    int fps = 5;
    if (g.screen == SCR_TIMER) fps = 15;
    if (ui.now < g.boost_until || ui.animating || shot.active) fps = 60;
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
    ui_hook_input();

    ui_load_fonts();
    InitAudioDevice(); /* may fail on a computer without sound: Eel then stays silent */
    if (IsAudioDeviceReady()) {
        Wave wave = eel_chime_wave();
        if (wave.data) {
            g.chime = LoadSoundFromWave(wave); /* made once, played once per time-up */
            g.chime_ready = IsSoundValid(g.chime);
            UnloadWave(wave);
        }
    }
    shot_init();
    ui.now = GetTime();
    g.start = ui.now;
    go_ask();

    /* Custom frame control (see Makefile): we poll events, draw, swap and wait ourselves.
     * Input is polled on a steady 30 Hz tick even when nothing is drawn, so no key press
     * or click is lost at 5 fps. Whenever input arrives, a frame is drawn right away. */
    while (!WindowShouldClose() && !g.quit) {
        ui.now = GetTime();
        ui_read_input();
        if (in.any) g.boost_until = ui.now + 1.0;

        if (in.any || ui.now >= next_draw) {
            ui_begin_frame();

            BeginDrawing();
            ClearBackground(C_BG);
            switch (g.screen) {
            case SCR_ASK: screen_ask(); break;
            case SCR_TIMER: screen_timer(); break;
            case SCR_CHECK_IN: screen_check_in(); break;
            case SCR_REFLECT: screen_reflect(); break;
            case SCR_WAIT_CHECK: screen_wait_check(); break;
            }
            EndDrawing();
            shot_after_draw();
            SwapScreenBuffer();
            next_draw = ui.now + frame_seconds();
        }

        {
            double nap = next_draw - GetTime();
            eel_sleep(nap < INPUT_TICK_SECS ? nap : INPUT_TICK_SECS);
        }
        PollInputEvents();
    }

    if (g.chime_ready) UnloadSound(g.chime);
    CloseAudioDevice();
    ui_unload_fonts();
    CloseWindow();
    return 0;
}
