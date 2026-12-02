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

#endif
