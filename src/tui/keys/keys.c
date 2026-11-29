#include "tui/keys/keys.h"

#include <ncurses.h>

// Vim keys sit next to the arrows so a terminal user can keep their hands on
// the home row. Page keys move a whole year because that is the coarser step.
TuiAction tui_keys_action(int key) {
    switch (key) {
    case KEY_LEFT:
    case 'h':
        return TUI_ACTION_PREV_MONTH;
    case KEY_RIGHT:
    case 'l':
        return TUI_ACTION_NEXT_MONTH;
    case KEY_UP:
    case 'k':
    case KEY_PPAGE:
        return TUI_ACTION_PREV_YEAR;
    case KEY_DOWN:
    case 'j':
    case KEY_NPAGE:
        return TUI_ACTION_NEXT_YEAR;
    case KEY_HOME:
    case 't':
        return TUI_ACTION_TODAY;
    case 'm':
        return TUI_ACTION_TOGGLE_MONDAY;
    case 'w':
        return TUI_ACTION_TOGGLE_WEEKS;
    case '?':
        return TUI_ACTION_HELP;
    case 'q':
    case 'Q':
    case 3:                 // Ctrl-C, delivered as a key because the screen is raw
    case 27:                // Esc, for people who never read the help
        return TUI_ACTION_QUIT;
    case KEY_RESIZE:
        return TUI_ACTION_REDRAW;
    default:
        return TUI_ACTION_NONE;
    }
}
