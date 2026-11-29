#define _POSIX_C_SOURCE 200809L

#include "core/term/size.h"

#include <sys/ioctl.h>
#include <unistd.h>

// Only stdout matters: that is where the calendar goes. A redirected stdout
// (pipe, file, CI log) has no width worth guessing, so the caller keeps the
// compact layout instead of inventing a size.
int term_size(TermSize *size) {
    if (!isatty(STDOUT_FILENO)) return 0;

    struct winsize window;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &window) != 0) return 0;
    if (window.ws_col == 0 || window.ws_row == 0) return 0;

    size->cols = window.ws_col;
    size->rows = window.ws_row;
    return 1;
}
