/* timeparse.h: turn what the user types ("25", "1h30", "1:30") into seconds.
 * Pure C, no raylib, so it can be tested without a display. */
#ifndef EEL_TIMEPARSE_H
#define EEL_TIMEPARSE_H

#define EEL_MIN_SECONDS 60          /* 1 minute */
#define EEL_MAX_SECONDS (12 * 3600) /* 12 hours */

/* Parses a duration. Returns 0 and stores the seconds in *out_seconds if `s` is valid,
 * otherwise returns -1 and leaves *out_seconds alone. `out_seconds` may be NULL to just
 * check. Spaces at the start and end are ignored and case doesn't matter.
 *
 *   25  25m  25 min  25min       minutes
 *   1h  1 h  1hr                 hours
 *   1h30  1h30m  1h 30m          hours and minutes (minutes after an hour are 0 to 59)
 *   1:30  0:45                   h:mm (two digit minutes, 0 to 59)
 *
 * Valid range: 1 minute to 12 hours. Anything else, including leftover characters, is
 * invalid. */
int eel_parse_duration(const char *s, int *out_seconds);

#endif
