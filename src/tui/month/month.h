#ifndef CAL_TUI_MONTH_MONTH_H
#define CAL_TUI_MONTH_MONTH_H

#include <ncurses.h>

#include "render/layout/layout.h"
#include "tui/state/state.h"

// Draws the title, weekday header, grid, mark rows and as much of the legend
// as fits above draw_rows. The grid geometry is computed in tui/layout, so the
// month only decides what goes in each cell. Returns the rows used.
int tui_month_draw(WINDOW *win, const TuiState *state, const MonthGrid *grid, int draw_rows);

#endif
