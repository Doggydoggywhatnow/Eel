/* timeparse.c: see timeparse.h. Pure C, no raylib. */
#include "timeparse.h"

#include <stddef.h>

typedef enum { UNIT_NONE, UNIT_HOUR, UNIT_MINUTE, UNIT_BAD } Unit;

static int is_space(char c) { return c == ' ' || c == '\t'; }
static int is_digit(char c) { return c >= '0' && c <= '9'; }
static char lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }

static const char *skip_space(const char *p)
{
    while (is_space(*p)) p++;
    return p;
}

/* Reads a run of digits. Returns the position after it, or NULL if there are none or the
 * number is absurdly large. */
static const char *read_number(const char *p, long *value)
{
    long v = 0;
    if (!is_digit(*p)) return NULL;
    while (is_digit(*p)) {
        v = v * 10 + (*p - '0');
        if (v > 100000) return NULL;
        p++;
    }
    *value = v;
    return p;
}

/* Reads an optional unit word: h or hr for hours, m or min for minutes. */
static const char *read_unit(const char *p, Unit *unit)
{
    char word[4];
    int n = 0;

    while ((lower(*p) >= 'a' && lower(*p) <= 'z')) {
        if (n < 3) word[n] = lower(*p);
        n++;
        p++;
    }
    if (n == 0) {
        *unit = UNIT_NONE;
        return p;
    }
    if (n > 3) {
        *unit = UNIT_BAD;
        return p;
    }
    word[n] = '\0';
    if (word[0] == 'h' && (n == 1 || (n == 2 && word[1] == 'r')))
        *unit = UNIT_HOUR;
    else if (word[0] == 'm' && (n == 1 || (n == 3 && word[1] == 'i' && word[2] == 'n')))
        *unit = UNIT_MINUTE;
    else
        *unit = UNIT_BAD;
    return p;
}

int eel_parse_duration(const char *s, int *out_seconds)
{
    const char *p;
    long first, second, total;
    Unit unit;

    if (s == NULL) return -1;

    p = read_number(skip_space(s), &first);
    if (p == NULL) return -1;

    if (*p == ':') {
        /* h:mm */
        p++;
        if (!is_digit(p[0]) || !is_digit(p[1]) || is_digit(p[2])) return -1;
        second = (p[0] - '0') * 10 + (p[1] - '0');
        if (second > 59) return -1;
        p += 2;
        total = first * 3600 + second * 60;
    } else {
        p = read_unit(skip_space(p), &unit);
        if (unit == UNIT_BAD) return -1;

        if (unit == UNIT_HOUR) {
            total = first * 3600;
            p = skip_space(p);
            if (is_digit(*p)) {
                /* 1h30, 1h30m, 1h 30m */
                p = read_number(p, &second);
                if (p == NULL || second > 59) return -1;
                p = read_unit(skip_space(p), &unit);
                if (unit != UNIT_NONE && unit != UNIT_MINUTE) return -1;
                total += second * 60;
            }
        } else {
            /* 25, 25m, 25 min */
            total = first * 60;
        }
    }

    if (*skip_space(p) != '\0') return -1;
    if (total < EEL_MIN_SECONDS || total > EEL_MAX_SECONDS) return -1;

    if (out_seconds != NULL) *out_seconds = (int)total;
    return 0;
}
