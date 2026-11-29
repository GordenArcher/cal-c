#include "tui/help/help.h"

#include <ncurses.h>
#include <string.h>

enum {
    HELP_PADDING = 4,
    HELP_MIN_WIDTH = 12,
    HELP_MIN_HEIGHT = 3
};

static const char *const HELP_LINES[] = {
    "Interactive keys",
    "",
    "Left / Right    previous / next month",
    "Up / Down       previous / next year",
    "PgUp / PgDn     previous / next year",
    "t or Home       jump to today",
    "m               Monday first",
    "w               ISO week numbers",
    "?               this help",
    "q, Esc, Ctrl-C  quit",
    "",
    "Press any key to return"
};

static int longest_line(void) {
    int longest = 0;

    for (size_t i = 0; i < sizeof HELP_LINES / sizeof HELP_LINES[0]; i++) {
        int len = (int)strlen(HELP_LINES[i]);
        if (len > longest) longest = len;
    }
    return longest;
}

void tui_help_show(void) {
    int rows, cols;
    getmaxyx(stdscr, rows, cols);

    int width = longest_line() + HELP_PADDING;
    int height = (int)(sizeof HELP_LINES / sizeof HELP_LINES[0]) + 2;

    // On a small terminal the box shrinks and clips its lines. Refusing to
    // draw at all is better than a one-line box with no keys in it.
    if (width > cols - 2) width = cols - 2;
    if (height > rows - 2) height = rows - 2;
    if (width < HELP_MIN_WIDTH || height < HELP_MIN_HEIGHT) return;

    int top = (rows - height) / 2;
    int left = (cols - width) / 2;

    WINDOW *popup = newwin(height, width, top, left);
    if (!popup) return;

    box(popup, 0, 0);

    for (int i = 0; i < height - 2 && i < (int)(sizeof HELP_LINES / sizeof HELP_LINES[0]); i++) {
        if (i == 0) wattron(popup, A_BOLD);
        mvwaddnstr(popup, 1 + i, 2, HELP_LINES[i], width - HELP_PADDING);
        if (i == 0) wattroff(popup, A_BOLD);
    }

    wrefresh(popup);
    wgetch(stdscr);

    delwin(popup);
    touchwin(stdscr);
}
