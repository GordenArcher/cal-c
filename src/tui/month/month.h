#ifndef CAL_TUI_MONTH_MONTH_H
#define CAL_TUI_MONTH_MONTH_H

#include <ncurses.h>

#include "tui/state/state.h"

// Draws the month title, weekday header, grid and as much of the legend as
// fits between top and top + max_rows - 1. Returns the number of screen rows
// actually used. The ncurses renderer shares the date math with the ANSI one
// but not the output: curses wants attributes, not escape strings.
int tui_month_draw(WINDOW *win, const TuiState *state, int top, int max_rows);

#endif
