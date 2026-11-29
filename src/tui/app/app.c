#include "tui/app/app.h"

#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tui/help/help.h"
#include "tui/keys/keys.h"
#include "render/layout/layout.h"
#include "tui/month/month.h"
#include "tui/screen/screen.h"

enum {
    FOOTER_ROWS = 2    // status line plus key hints
};

static void center_text(int row, int cols, const char *text) {
    int len = (int)strlen(text);
    int left = (cols - len) / 2;
    if (left < 0) left = 0;
    if (row < 0) row = 0;

    mvwaddnstr(stdscr, row, left, text, cols);
}

static void draw_too_small(int rows, int cols, int needed_cols, int needed_rows) {
    char need[64];
    snprintf(need, sizeof need, "need at least %d x %d", needed_cols, needed_rows);

    center_text(rows / 2 - 1, cols, "Terminal too small");
    center_text(rows / 2 + 1, cols, need);
}

static void draw_footer(const TuiState *state, int rows, int cols) {
    if (state->status[0] != '\0') {
        wattron(stdscr, A_BOLD);
        center_text(rows - 2, cols, state->status);
        wattroff(stdscr, A_BOLD);
    }

    const char *hints =
        "Left/Right month  Up/Down year  t today  m Monday  w weeks  ? help  q quit";
    // Center-clipping a long footer hides both the help and quit hints, which
    // are the two a first-time user needs most. Shorten instead.
    const char *compact = "? help  q quit";
    if ((int)strlen(hints) > cols) hints = compact;
    if ((int)strlen(hints) > cols) hints = "q quit";

    wattron(stdscr, A_DIM);
    center_text(rows - 1, cols, hints);
    wattroff(stdscr, A_DIM);
}

// The whole frame is rebuilt on every key. A month is a handful of rows and
// curses only sends the changed cells to the terminal, so incremental drawing
// would add state for no visible gain.
static void draw_frame(const TuiState *state) {
    erase();

    int rows, cols;
    getmaxyx(stdscr, rows, cols);

    int draw_rows = rows - FOOTER_ROWS;
    if (draw_rows < 0) draw_rows = 0;

    MonthGrid grid;
    if (!month_grid_compute(cols, draw_rows, state->show_weeks, &grid)) {
        int needed_cols = MONTH_GRID_MIN_COLS +
                          (state->show_weeks ? MONTH_GRID_WEEK_COLUMNS : 0);
        draw_too_small(rows, cols, needed_cols, MONTH_GRID_MIN_DRAW_ROWS + FOOTER_ROWS);
        refresh();
        return;
    }

    tui_month_draw(stdscr, state, &grid, draw_rows);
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
