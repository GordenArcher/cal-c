#include "tui/screen/screen.h"

#include <ncurses.h>

int tui_screen_open(int use_color) {
    if (!initscr()) return 0;

    // raw, not cbreak: Ctrl-C becomes an ordinary key so the key map can quit
    // cleanly. A SIGINT would kill the process before endwin and leave the
    // terminal in raw mode. Resize signals still arrive.
    raw();
    noecho();

    // keypad turns arrows, Home and Page keys into KEY_* codes instead of
    // escape sequences, which is what the key map expects.
    keypad(stdscr, TRUE);

    // A TUI has no cursor to show; the month title is the focus indicator.
    curs_set(0);

    // Esc is both "quit" and the start of an escape sequence. The default
    // delay makes a plain Esc feel stuck.
    set_escdelay(25);

    if (use_color && has_colors()) {
        start_color();

        // use_default_colors keeps a transparent background where the
        // terminal supports it. Falling back to black still gives red text.
        if (use_default_colors() == ERR) {
            init_pair(TUI_PAIR_WEEKEND, COLOR_RED, COLOR_BLACK);
        } else {
            init_pair(TUI_PAIR_WEEKEND, COLOR_RED, -1);
        }
    }

    return 1;
}

void tui_screen_close(void) {
    endwin();
}
