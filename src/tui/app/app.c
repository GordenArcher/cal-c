#include "tui/app/app.h"

#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "render/month/month.h"
#include "render/style/options.h"
#include "tui/help/help.h"
#include "tui/keys/keys.h"
#include "tui/month/month.h"
#include "tui/screen/screen.h"

enum {
    // A month block needs its title, weekday row, up to six weeks, a legend
    // and two footer rows. Below this the grid itself would be cut.
    MIN_ROWS = 12,
    MIN_COLS_MARGIN = 4,
    TOP_MARGIN = 1,
    FOOTER_ROWS = 2
};

static void center_text(int row, int cols, const char *text) {
    int len = (int)strlen(text);
    int left = (cols - len) / 2;
    if (left < 0) left = 0;
    if (row < 0) row = 0;

    mvwaddnstr(stdscr, row, left, text, cols);
}

static void draw_too_small(int rows, int cols, int needed_cols) {
    char need[64];
    snprintf(need, sizeof need, "need at least %d x %d", needed_cols, MIN_ROWS);

    center_text(rows / 2 - 1, cols, "Terminal too small");
    center_text(rows / 2 + 1, cols, need);
}

static void draw_footer(const TuiState *state, int rows, int cols) {
    if (state->status[0] != '\0') {
        wattron(stdscr, A_BOLD);
        mvwaddnstr(stdscr, rows - 2, 0, state->status, cols);
        wattroff(stdscr, A_BOLD);
    }

    const char *hints =
        "Left/Right month  Up/Down year  t today  m Monday  w weeks  ? help  q quit";
    wattron(stdscr, A_DIM);
    mvwaddnstr(stdscr, rows - 1, 0, hints, cols);
    wattroff(stdscr, A_DIM);
}

// The whole frame is rebuilt on every key. A month is a handful of rows and
// curses only sends the changed cells to the terminal, so incremental drawing
// would add state for no visible gain.
static void draw_frame(const TuiState *state) {
    RenderOptions opts = {state->monday_first, state->show_weeks, state->use_color};
    const int needed_cols = month_block_width(&opts) + MIN_COLS_MARGIN;

    erase();

    int rows, cols;
    getmaxyx(stdscr, rows, cols);

    if (rows < MIN_ROWS || cols < needed_cols) {
        draw_too_small(rows, cols, needed_cols);
        refresh();
        return;
    }

    tui_month_draw(stdscr, state, TOP_MARGIN, rows - TOP_MARGIN - FOOTER_ROWS);
    draw_footer(state, rows, cols);

    refresh();
}

int tui_run(const TuiOptions *options) {
    TuiState state;

    if (!tui_state_init(&state, options)) {
        fprintf(stderr, "%s\n", state.status[0] != '\0'
                                     ? state.status
                                     : "Could not start interactive mode");
        tui_state_free(&state);
        return EXIT_FAILURE;
    }

    if (!tui_screen_open(options->use_color)) {
        fprintf(stderr, "Could not start the terminal interface\n");
        tui_state_free(&state);
        return EXIT_FAILURE;
    }

    int running = 1;

    while (running) {
        draw_frame(&state);

        TuiAction action = tui_keys_action(wgetch(stdscr));

        switch (action) {
        case TUI_ACTION_QUIT:
            running = 0;
            break;
        case TUI_ACTION_PREV_MONTH:
            tui_state_move_month(&state, -1);
            break;
        case TUI_ACTION_NEXT_MONTH:
            tui_state_move_month(&state, 1);
            break;
        case TUI_ACTION_PREV_YEAR:
            tui_state_move_year(&state, -1);
            break;
        case TUI_ACTION_NEXT_YEAR:
            tui_state_move_year(&state, 1);
            break;
        case TUI_ACTION_TODAY:
            tui_state_go_today(&state);
            break;
        case TUI_ACTION_TOGGLE_MONDAY:
            tui_state_toggle_monday(&state);
            break;
        case TUI_ACTION_TOGGLE_WEEKS:
            tui_state_toggle_weeks(&state);
            break;
        case TUI_ACTION_HELP:
            tui_help_show();
            break;
        case TUI_ACTION_REDRAW:
        case TUI_ACTION_NONE:
            break;
        }
    }

    tui_screen_close();
    tui_state_free(&state);
    return EXIT_SUCCESS;
}
