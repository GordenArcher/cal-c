#ifndef CAL_TUI_KEYS_KEYS_H
#define CAL_TUI_KEYS_KEYS_H

typedef enum {
    TUI_ACTION_NONE,
    TUI_ACTION_QUIT,
    TUI_ACTION_PREV_MONTH,
    TUI_ACTION_NEXT_MONTH,
    TUI_ACTION_PREV_YEAR,
    TUI_ACTION_NEXT_YEAR,
    TUI_ACTION_TODAY,
    TUI_ACTION_TOGGLE_MONDAY,
    TUI_ACTION_TOGGLE_WEEKS,
    TUI_ACTION_HELP,
    TUI_ACTION_REDRAW
} TuiAction;

// Translates an ncurses key code into one action. Pure on purpose: the whole
// keymap can be checked without opening a terminal, which is the part of the
// interface that would otherwise only be tested by hand.
TuiAction tui_keys_action(int key);

#endif
