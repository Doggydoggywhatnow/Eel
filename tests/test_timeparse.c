/* Tests for src/timeparse.c. No framework, no display needed. */
#include <stdio.h>
#include <stdlib.h>

#include "timeparse.h"

static int failures = 0;
static int checks = 0;

/* `input` must parse to exactly `seconds`. */
static void expect_ok(const char *input, int seconds)
{
    int got = -1;
    int rc = eel_parse_duration(input, &got);
    checks++;
    if (rc != 0) {
        printf("FAIL: \"%s\" should be valid (%d s) but was rejected\n", input, seconds);
        failures++;
    } else if (got != seconds) {
        printf("FAIL: \"%s\" should be %d s but was %d s\n", input, seconds, got);
        failures++;
    }
}

/* `input` must be rejected, and *out must be left alone. */
static void expect_bad(const char *input)
{
    int got = 12345;
    int rc = eel_parse_duration(input, &got);
    checks++;
    if (rc == 0) {
        printf("FAIL: \"%s\" should be invalid but gave %d s\n", input, got);
        failures++;
    } else if (got != 12345) {
        printf("FAIL: \"%s\" was rejected but changed the output\n", input);
        failures++;
    }
}

int main(void)
{
    /* PLAN.md table, row by row */
    expect_ok("25", 1500);
    expect_ok("25m", 1500);
    expect_ok("25 min", 1500);
    expect_ok("25min", 1500);
    expect_ok("90m", 5400);
    expect_ok("1h", 3600);
    expect_ok("1 h", 3600);
    expect_ok("1hr", 3600);
    expect_ok("1h30", 5400);
    expect_ok("1h30m", 5400);
    expect_ok("1h 30m", 5400);
    expect_ok("1:30", 5400);
    expect_ok("0:45", 2700);

    /* PLAN.md invalid examples */
    expect_bad("");
    expect_bad("0");
    expect_bad("-5");
    expect_bad("-1h");
    expect_bad("abc");
    expect_bad("1:75");
    expect_bad("13h");
    expect_bad("721");
    expect_bad("25 minutes please");
    expect_bad("25x");

    /* Spaces at the start and end are ignored, case doesn't matter */
    expect_ok("  25  ", 1500);
    expect_ok("\t25m\t", 1500);
    expect_ok("25M", 1500);
    expect_ok("25 MIN", 1500);
    expect_ok("1H30M", 5400);
    expect_ok("1HR", 3600);
    expect_bad("   ");
    expect_bad(" \t ");

    /* Limits: 1 minute to 12 hours */
    expect_ok("1", 60);
    expect_ok("1m", 60);
    expect_ok("0:01", 60);
    expect_ok("12h", 43200);
    expect_ok("720", 43200);
    expect_ok("12:00", 43200);
    expect_ok("12h0m", 43200);
    expect_bad("0m");
    expect_bad("0h");
    expect_bad("0:00");
    expect_bad("12h1m");
    expect_bad("12:01");
    expect_bad("721m");
    expect_bad("100000");
    expect_bad("99999999999999999999");

    /* Hours and minutes together */
    expect_ok("2h15", 8100);
    expect_ok("0h30", 1800);
    expect_ok("1hr30", 5400);
    expect_ok("1hr 30 min", 5400);
    expect_ok("1 h 30 m", 5400);
    expect_ok("1h0m", 3600);
    expect_ok("1h59", 3600 + 59 * 60);
    expect_bad("1h60");
    expect_bad("1h75");
    expect_bad("1h30h");
    expect_bad("1h30x");
    expect_bad("1m30");
    expect_bad("1h30m5");

    /* h:mm */
    expect_ok("01:30", 5400);
    expect_ok("2:00", 7200);
    expect_ok("0:59", 59 * 60);
    expect_ok(" 1:30 ", 5400);
    expect_bad("1:60");
    expect_bad("1:5");
    expect_bad("1:");
    expect_bad(":30");
    expect_bad("1:300");
    expect_bad("1:30m");
    expect_bad("1:30:00");
    expect_bad("1 :30");

    /* Leftover characters and other junk */
    expect_bad("25.5");
    expect_bad("1.5h");
    expect_bad("2 5");
    expect_bad("+5");
    expect_bad("5-");
    expect_bad("h");
    expect_bad("m");
    expect_bad("hr30");
    expect_bad("1hrs");
    expect_bad("1hour");
    expect_bad("5minutes");
    expect_bad("1\n");
    expect_bad("1,5");

    /* NULL is handled, and out_seconds may be NULL to only check */
    expect_bad(NULL);
    checks += 2;
    if (eel_parse_duration("25", NULL) != 0) {
        printf("FAIL: valid input with NULL output should return 0\n");
        failures++;
    }
    if (eel_parse_duration("nope", NULL) == 0) {
        printf("FAIL: invalid input with NULL output should be rejected\n");
        failures++;
    }

    if (failures) {
        printf("test_timeparse: %d of %d checks FAILED\n", failures, checks);
        return EXIT_FAILURE;
    }
    printf("test_timeparse: all %d checks passed\n", checks);
    return EXIT_SUCCESS;
}
