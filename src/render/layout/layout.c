#include "render/layout/layout.h"

enum {
    SIDE_MARGIN = 2,
    MIN_CELL = 4,
    // Past this, extra width becomes margins. A 30-column cell on an
    // ultra-wide terminal is mostly empty space, which looks broken rather
    // than generous.
    MAX_CELL = 16,
    LAST_WEEK_ROWS = 2, // day numbers plus the mark row
    BASE_STRIDE = 2,
    MAX_STRIDE = 4,
    // Prefer a taller layout only when at least this many legend rows remain.
    LEGEND_WANTED = 3,
    LEGEND_RESERVE = 2  // the blank separator and one entry
};

static int grid_height(int stride) {
    return MONTH_GRID_HEADER_ROWS + (MONTH_GRID_WEEKS - 1) * stride + LAST_WEEK_ROWS;
}

// Stride grows while a taller layout still leaves room for a few legend rows.
// This keeps events visible on medium terminals instead of spending every row
// on blank space between weeks.
static int pick_stride(int rows) {
    int stride = BASE_STRIDE;

    while (stride < MAX_STRIDE) {
        int taller = grid_height(stride + 1);
        if (taller + LEGEND_RESERVE + LEGEND_WANTED > rows) break;
        stride++;
    }
    return stride;
}

int month_grid_compute(int cols, int rows, int show_weeks, MonthGrid *grid) {
    if (cols < MONTH_GRID_MIN_COLS || rows < MONTH_GRID_MIN_DRAW_ROWS) return 0;

    int reserved = show_weeks ? MONTH_GRID_WEEK_COLUMNS : 0;
    int usable = cols - reserved;
    if (usable < MIN_CELL * 7 + 2 * SIDE_MARGIN) return 0;

    int cell = (usable - 2 * SIDE_MARGIN) / 7;
    if (cell < MIN_CELL) cell = MIN_CELL;
    if (cell > MAX_CELL) cell = MAX_CELL;

    int stride = pick_stride(rows);
    int height = grid_height(stride);

    // A negative top would mean the grid does not fit; the minimum checks
    // above guarantee it does, but clamping keeps the arithmetic total.
    int top = (rows - height - LEGEND_RESERVE) / 2;
    if (top < 0) top = 0;

    grid->cell_width = cell;
    grid->week_stride = stride;
    grid->left = reserved + (usable - cell * 7) / 2;
    grid->top = top;
    grid->height = height;
    grid->week_x = show_weeks ? grid->left - MONTH_GRID_WEEK_COLUMNS : -1;

    return 1;
}
