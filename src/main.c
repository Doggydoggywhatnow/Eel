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
    SCR_WAIT_CHECK,
    SCR_TURN_OFF,
    SCR_COUNTDOWN,
    SCR_FAREWELL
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

    const char *farewell; /* FAREWELL: what to say before closing... */
    double farewell_until;  /* ...and when to close */

    Sound chime;
    int chime_ready;
} g;

/* EEL_SCREENSHOT (see the end of this file) */
static struct {
    char prefix[512];
    int active;
    int step;
    int frame;
} shot;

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
    int autostart;        /* the "Start Eel when I log in" checkbox: does the entry exist? */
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
    ask.autostart = eel_autostart(EEL_AUTOSTART_STATUS) == 1; /* the entry is the setting */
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
#if !defined(__ANDROID__) /* Android can't start apps at login */
    if (ui_checkbox(ui.cx, ui.cy + 244 * ui.s, TXT_AUTOSTART, ask.autostart)) {
        eel_autostart(ask.autostart ? EEL_AUTOSTART_OFF : EEL_AUTOSTART_ON);
        ask.autostart = eel_autostart(EEL_AUTOSTART_STATUS) == 1; /* show what really happened */
    }
#endif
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

/* The ring: a dim track, and on top of it the part that is left, which starts full and
 * empties clockwise from 12 o'clock. `frac` is how much is left, 0 to 1. */
static void draw_ring(Vector2 center, float frac)
{
    float outer = RING_OUTER * ui.s;
    float inner = (RING_OUTER - RING_THICKNESS) * ui.s;

    DrawRing(center, inner, outer, 0.0f, 360.0f, 128, ui_fade(C_TRACK));
    if (frac > 0.0f)
        DrawRing(center, inner, outer, -90.0f + 360.0f * (1.0f - frac), 270.0f, 128, ui_fade(C_ACCENT));
}

/* Returns 1 when "Done early" was clicked. */
static int draw_timer_face(double left_secs)
{
    Rectangle sq = ui_rect_at(-170, TIMER_SQUARE, TIMER_SQUARE);
    Vector2 center = { ui.cx, ui.cy + (-170 + TIMER_SQUARE / 2 - 14) * ui.s - ui.slide };
    float inner = (RING_OUTER - RING_THICKNESS) * ui.s;
    float frac = g.timer_total > 0 ? (float)(left_secs / g.timer_total) : 0.0f;
    char clock_text[16], label[TB_BYTES + 4];
    float label_mid = ui.cy + 123 * ui.s - ui.slide;
    int secs_shown = (int)ceil(left_secs);

    frac = ui_clampf(frac, 0.0f, 1.0f);
    if (secs_shown < 0) secs_shown = 0;

    DrawRectangleRounded(sq, 0.35f, 32, ui_fade(C_SURFACE));
    draw_ring(center, frac);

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

static void go_turn_off(void);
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

/* ---- TURN_OFF, COUNTDOWN, FAREWELL ---------------------------------------------------- */

static struct {
    TextBox name; /* who to go and find: never used or saved */
    int focus;    /* 0 = the name box, 1 = the big button, 2 = "Just close Eel" */
    const char *suggestion;
} off;

static struct {
    double end; /* when the 60 seconds are over */
    int failed; /* the system said no */
} cd;

static void go_turn_off(void)
{
    tb_init(&off.name, 40);
    off.focus = 1; /* the big button, so Enter goes toward turning off */
    off.suggestion = eel_suggestions[GetRandomValue(0, EEL_SUGGESTION_COUNT - 1)];
    go(SCR_TURN_OFF);
}

static void go_countdown(void)
{
    cd.end = ui.now + 60.0;
    cd.failed = 0;
    go(SCR_COUNTDOWN);
}

static void go_farewell(const char *message, double seconds)
{
    g.farewell = message;
    g.farewell_until = ui.now + seconds;
    go(SCR_FAREWELL);
}

/* The background dims a little for the last screens. */
static void dim_background(void)
{
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), ui_fade((Color){ 0, 0, 0, 64 }));
}

static void screen_turn_off(void)
{
    char go_find[TB_BYTES + 32], shown[TB_BYTES + 36];
    float maxw = text_width(), sugg_w = maxw * 0.8f;
    float line = FONT_BODY * UI_LINE_H;
    float title_h = (float)ui_wrap_lines(fonts.title, TXT_OFF_TITLE, FONT_TITLE, maxw) * FONT_TITLE * UI_LINE_H;
    float sugg_h = (float)ui_wrap_lines(fonts.body, off.suggestion, FONT_BODY, sugg_w) * line;
    float total = title_h + 16 + line + 12 + BOX_H + 10 + line + 14 + sugg_h + 28 + BOX_H + 16 + 24;
    float y = -total / 2 - 8;
    Rectangle name_r, button_r;
    int start = 0, close = 0, i;
#if defined(__ANDROID__)
    const char *button_label = TXT_OFF_BUTTON_PHONE;
#else
    const char *button_label = TXT_OFF_BUTTON;
#endif

    /* keys: Tab and the arrows move between the box, the button and the link */
    if (in.tab) off.focus = (off.focus + (in.shift ? 2 : 1)) % 3;
    if (in.down) off.focus = (off.focus + 1) % 3;
    if (in.up) off.focus = (off.focus + 2) % 3;
    if (off.focus != 0) /* typing a name starts the name box */
        for (i = 0; i < in.nchars; i++)
            if (in.chars[i] != ' ') {
                off.focus = 0;
                ui.blink0 = ui.now;
                break;
            }
    if (off.focus == 0) tb_input(&off.name);
    if (in.enter) {
        if (off.focus == 0) off.focus = 1;
        else if (off.focus == 1) start = 1;
        else close = 1;
    }

    ui_group_begin(g.screen_since);
    dim_background();
    ui_wrapped(fonts.title, TXT_OFF_TITLE, FONT_TITLE, ui.cy + y * ui.s, maxw, C_TEXT);
    y += title_h + 16;
    ui_text_centered(fonts.body, TXT_OFF_WHO, FONT_BODY, ui.cy + y * ui.s, C_TEXT);
    y += line + 12;
    name_r = ui_rect_at(y, BOX_W, BOX_H);
    ui_box(name_r, &off.name, TXT_OFF_NAME, off.focus == 0, 0);
    y += BOX_H + 10;
    if (has_nonspace(off.name.buf)) { /* the line is always reserved, so nothing jumps */
        snprintf(go_find, sizeof go_find, TXT_OFF_GO_FIND, off.name.buf);
        ui_ellipsize(fonts.body, go_find, FONT_BODY * ui.s, maxw, shown, sizeof shown);
        ui_text_centered(fonts.body, shown, FONT_BODY, ui.cy + y * ui.s, C_TEXT);
    }
    y += line + 14;
    ui_wrapped(fonts.body, off.suggestion, FONT_BODY, ui.cy + y * ui.s, sugg_w, C_DIM);
    y += sugg_h + 28;
    button_r = ui_rect_at(y, BOX_W, BOX_H);
    if (ui_button(button_r, button_label, 1, off.focus == 1)) start = 1;
    y += BOX_H + 16;
    if (ui_link(ui.cx, ui.cy + y * ui.s, TXT_OFF_JUST_CLOSE, off.focus == 2)) close = 1;
    ui_group_end();

    if (in.moved && ui_hit(button_r)) off.focus = 1;
    if (in.clicked && ui_hit(name_r)) {
        off.focus = 0;
        ui.blink0 = ui.now;
    }

    if (close) {
        go_farewell(TXT_OFF_FAREWELL, 2.0);
    } else if (start) {
#if defined(__ANDROID__)
        go_farewell(TXT_OFF_FAREWELL_PHONE, 3.0); /* a phone can't be turned off by an app */
#else
        go_countdown();
#endif
    }
}

static void screen_farewell(void)
{
    ui_group_begin(g.screen_since);
    dim_background();
    ui_wrapped(fonts.title, g.farewell, FONT_TITLE, ui.cy - 24 * ui.s, text_width(), C_TEXT);
    ui_group_end();
    if (ui.now >= g.farewell_until) g.quit = 1;
}

/* 60 seconds to save work. This is the only place eel_power_off() is called from, and only
 * once the user has pressed the button and the time has run out. */
static void screen_countdown(void)
{
    double left = cd.end - ui.now;
    int cancel = 0;
    Vector2 center = { ui.cx, ui.cy - 10 * ui.s };

    if (!cd.failed && left <= 0.0) {
        if (shot.active) cd.end = ui.now + 60.0; /* screenshots never turn anything off */
        else if (eel_power_off() == 0) g.quit = 1; /* the system takes it from here */
        else cd.failed = 1;
    }

    ui_group_begin(g.screen_since);
    dim_background();
    if (!cd.failed) {
        char title[96];
        Rectangle cancel_r = ui_rect_at(140, BOX_W, BTN_H_PLAIN);
        int n = (int)ceil(left);

        n = n < 0 ? 0 : (n > 60 ? 60 : n);
        snprintf(title, sizeof title, TXT_COUNTDOWN_TITLE, n);
        ui_wrapped(fonts.title, title, FONT_TITLE, ui.cy - 225 * ui.s, text_width(), C_TEXT);
        center.y -= ui.slide;
        draw_ring(center, (float)(left / 60.0));
        if (ui_button(cancel_r, TXT_CANCEL, 0, 1)) cancel = 1; /* always focused */
        if (in.enter || in.esc) cancel = 1;
    } else {
        Rectangle close_r = ui_rect_at(40, BOX_W, BOX_H);
        ui_wrapped(fonts.title, TXT_OFF_FAILED, FONT_TITLE, ui.cy - 130 * ui.s, text_width(), C_TEXT);
        if (ui_button(close_r, TXT_CLOSE_EEL, 1, 1) || in.enter) g.quit = 1;
    }
    ui_group_end();

    if (cancel) go(SCR_TURN_OFF); /* back to TURN_OFF as it was */
}

/* ---- screenshots for developers (EEL_SCREENSHOT) -------------------------------------- */

/* With EEL_SCREENSHOT=path.png set, Eel goes through its screens with fake input, writes
 * path-ask.png, path-timer.png, ... and quits. Without that variable none of this runs
 * and nothing is ever written. */
typedef struct {
    const char *name;
    void (*setup)(void);
} ShotStep;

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
    g.start = ui.now - 100 * 60; /* 90 minutes or more: the longer line, and the longest task */
    g.by_time = 1;
    snprintf(g.task, sizeof g.task, "%s",
             "Write the quarterly report for the whole department, then email it to everyone");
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

static void shot_turn_off(void)
{
    go_turn_off();
    off.suggestion = eel_suggestions[1];
    tb_set(&off.name, "Anna and Sam");
}

static void shot_turn_off_long(void)
{
    go_turn_off();
    off.suggestion = eel_suggestions[5]; /* the longest one */
    tb_set(&off.name, "Alexandra Maria de los Angeles Fernandez-Smith");
}

static void shot_countdown(void)
{
    go_countdown();
    cd.end = ui.now + 42.0;
}

static void shot_power_failed(void)
{
    cd.failed = 1; /* the screen for when the system says no; eel_power_off() isn't called */
}

static const ShotStep shot_steps[] = {
    { "ask", shot_ask },
    { "timer", shot_timer },
    { "check_in", shot_check_in },
    { "check_in-long", shot_check_in_long },
    { "check_in-limit", shot_check_in_limit },
    { "reflect", shot_reflect },
    { "wait_check", shot_wait_check },
    { "turn_off", shot_turn_off },
    { "turn_off-long", shot_turn_off_long },
    { "countdown", shot_countdown },
    { "power_failed", shot_power_failed },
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
    if (g.screen == SCR_TIMER || g.screen == SCR_COUNTDOWN) fps = 15;
    if (ui.now < g.boost_until || ui.animating || shot.active) fps = 60;
    return 1.0 / fps;
}

#define INPUT_TICK_SECS (1.0 / 30)

/* On TIMER and COUNTDOWN, what the picture shows: the seconds on the clock and where the
 * end of the ring is (to half a pixel at design size). If neither changed since the last
 * frame, drawing again would give the very same picture, so Eel skips it. That keeps a long
 * timer at about one frame a second instead of fifteen. Other screens return -1: always draw. */
static long picture_signature(void)
{
    double left, total;

    if (g.screen == SCR_TIMER) {
        left = g.end - ui.now;
        total = g.timer_total;
    } else if (g.screen == SCR_COUNTDOWN && !cd.failed) {
        left = cd.end - ui.now;
        total = 60.0;
    } else {
        return -1;
    }
    if (left < 0.0) left = 0.0;
    return (long)ceil(left) * 4096L + (long)(left / total * 1500.0);
}

static void draw_frame(void)
{
    ui_begin_frame();

    BeginDrawing();
    ClearBackground(C_BG);
    switch (g.screen) {
    case SCR_ASK: screen_ask(); break;
    case SCR_TIMER: screen_timer(); break;
    case SCR_CHECK_IN: screen_check_in(); break;
    case SCR_REFLECT: screen_reflect(); break;
    case SCR_WAIT_CHECK: screen_wait_check(); break;
    case SCR_TURN_OFF: screen_turn_off(); break;
    case SCR_COUNTDOWN: screen_countdown(); break;
    case SCR_FAREWELL: screen_farewell(); break;
    }
    EndDrawing();
    shot_after_draw();
    SwapScreenBuffer();
}

/* eel --version, --help and --autostart on|off|status. They never open a window. */
static int run_command_line(int argc, char **argv)
{
    eel_attach_console();

    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        fputs(TXT_CLI_VERSION, stdout);
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        fputs(TXT_CLI_HELP, stdout);
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--autostart") == 0) {
        int action = -1, result;

        if (strcmp(argv[2], "on") == 0) action = EEL_AUTOSTART_ON;
        else if (strcmp(argv[2], "off") == 0) action = EEL_AUTOSTART_OFF;
        else if (strcmp(argv[2], "status") == 0) action = EEL_AUTOSTART_STATUS;
        if (action >= 0) {
            result = eel_autostart(action);
            if (action != EEL_AUTOSTART_STATUS && result == 0) result = eel_autostart(EEL_AUTOSTART_STATUS);
            if (result < 0) {
                fputs(TXT_CLI_AUTOSTART_FAILED, stderr);
                return 1;
            }
            fputs(result == 1 ? TXT_CLI_AUTOSTART_ON : TXT_CLI_AUTOSTART_OFF, stdout);
            return 0;
        }
    }
    fputs(TXT_CLI_HELP, stderr);
    return 2;
}

int main(int argc, char **argv)
{
    double next_draw = 0.0;
    double last_draw = 0.0, last_screen_since = -1.0;
    long last_sig = -1;

    if (argc > 1) return run_command_line(argc, argv);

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
        int draw;
        long sig;

        ui.now = GetTime();
        ui_read_input();
        if (in.any) g.boost_until = ui.now + 1.0;

        draw = in.any || ui.now >= next_draw;
        sig = draw ? picture_signature() : -1;
        /* a frame that is only due by the clock is skipped if it would look the same */
        if (draw && !in.any && sig >= 0 && sig == last_sig && g.screen_since == last_screen_since &&
            !ui.animating && !shot.active && ui.now - last_draw < 1.0) {
            draw = 0;
            next_draw = ui.now + frame_seconds();
        }
        if (draw) {
            last_sig = sig;
            last_screen_since = g.screen_since;
            last_draw = ui.now;
            draw_frame();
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
