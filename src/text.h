/* text.h: every user-facing string in Eel, word for word as in PLAN.md.
 * (Keeping them here is also what makes translations possible later.) */
#ifndef EEL_TEXT_H
#define EEL_TEXT_H

#define EEL_VERSION         "0.1.0"
#define TXT_WINDOW_TITLE    "Eel"

/* ASK */
#define TXT_ASK_TITLE        "Welcome! What do you want to do today?"
#define TXT_ASK_LATE         "It's late. Is this something for tomorrow?"
#define TXT_TASK_PLACEHOLDER "I want to…"
#define TXT_TIME_PLACEHOLDER "For how long? (e.g. 25, 1h, 1:30)"
#define TXT_ENTER            "Enter"
#define TXT_AUTOSTART        "Start Eel when I log in"

/* TIMER */
#define TXT_DONE_EARLY       "Done early"

/* CHECK_IN. %s is the task, or a length of time like "1h 20m". */
#define TXT_CHECKIN_TIMES_UP    "Time's up for “%s”."
#define TXT_CHECKIN_DONE        "Nice, “%s” is done."
#define TXT_CHECKIN_ON_COMPUTER "You've been on the computer for %s."
#define TXT_CHECKIN_LONG        "That's %s on the computer. Your eyes and your people would like you back."
#define TXT_LESS_THAN_A_MINUTE  "less than a minute"
#define TXT_BTN_TURN_OFF        "I'm done, turn off the computer"
#define TXT_BTN_MORE_TIME       "I genuinely need more time"
#define TXT_BTN_NEW_TASK        "I have a new task"
#define TXT_EXTENDED_TWICE      "Extended twice already. If it's really needed, start it as a new task."

/* REFLECT (part of "more time") */
#define TXT_REFLECT_TITLE       "What's left to do?"
#define TXT_REFLECT_PLACEHOLDER "Just this one last thing…"
#define TXT_REFLECT_TIME        "How much more? (up to %s)"

/* WAIT_CHECK (part of "new task") */
#define TXT_WAIT_TITLE          "Could this wait until tomorrow?"
#define TXT_WAIT_YES            "Yes, turn off instead"
#define TXT_WAIT_NO             "No, it's needed"

/* TURN_OFF */
#define TXT_OFF_TITLE           "Time to put the computer away."
#define TXT_OFF_WHO             "Who could you talk to after this?"
#define TXT_OFF_NAME            "A name, or a few"
#define TXT_OFF_GO_FIND         "Go find %s."
#define TXT_OFF_BUTTON          "Turn off computer"
#define TXT_OFF_BUTTON_PHONE    "Put the phone down"
#define TXT_OFF_JUST_CLOSE      "Just close Eel"
#define TXT_OFF_FAREWELL        "Okay. Step away for a bit anyway."
#define TXT_OFF_FAREWELL_PHONE  "Press the power button and go find someone."

/* COUNTDOWN */
#define TXT_COUNTDOWN_TITLE     "Save your work. Turning off in %d…"
#define TXT_CANCEL              "Cancel"
#define TXT_OFF_FAILED          "Eel couldn't turn off the computer. Please shut down from your system menu."
#define TXT_CLOSE_EEL           "Close Eel"

/* Command line (eel --version, --help, --autostart) */
#define TXT_CLI_VERSION         "eel " EEL_VERSION "\n"
#define TXT_CLI_HELP \
    "Usage: eel [option]\n" \
    "\n" \
    "With no option, Eel opens its window.\n" \
    "\n" \
    "  --version                 print the version and exit\n" \
    "  --help                    print this help and exit\n" \
    "  --autostart on|off|status start Eel when you log in (on), stop doing that (off),\n" \
    "                            or say which of the two it is now (status)\n"
#define TXT_CLI_AUTOSTART_FAILED "eel: couldn't change the start-at-login entry\n"
#define TXT_CLI_AUTOSTART_ON    "on\n"
#define TXT_CLI_AUTOSTART_OFF   "off\n"

/* One of these is shown, picked at random, on the TURN_OFF screen. Most involve another
 * person, a few are solo, and none involve a screen. */
static const char *const eel_suggestions[] = {
    "Go say hi to someone in the next room.",
    "Ask someone how their day is going, and really listen.",
    "Make a cup of tea for two.",
    "Go for a walk with someone.",
    "Cook something with someone.",
    "Call someone you haven't talked to in a while, then put the phone down.",
    "Knock on a friend's door.",
    "Sit outside with someone for a bit.",
    "Step outside and look at the sky.",
    "Get some water and stretch.",
};
#define EEL_SUGGESTION_COUNT ((int)(sizeof eel_suggestions / sizeof eel_suggestions[0]))

#endif
