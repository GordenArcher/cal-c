#ifndef CAL_RENDER_LAYOUT_LAYOUT_H
#define CAL_RENDER_LAYOUT_LAYOUT_H

enum {
    // 4 cells wide is the narrowest that still fits "(29)" and a mark.
    MONTH_GRID_MIN_COLS = 7 * 4 + 4,
    // Drawable rows (the footer is not part of this), below the smallest grid.
    MONTH_GRID_MIN_DRAW_ROWS = 18,
    // A week number column sits to the left of the grid when it is on.
    MONTH_GRID_WEEK_COLUMNS = 3,
    // Always reserve six weeks. A four-week February and a six-week August
    // then occupy the same height, so the calendar does not jump when the
    // user moves between months.
    MONTH_GRID_WEEKS = 6,
    MONTH_GRID_HEADER_ROWS = 4    // title, blank, weekday header, blank
};

typedef struct {
    int cell_width;
    int week_stride;   // rows per week, including the breathing space below it
    int left;
    int top;
    int height;        // title through the last week's mark row
    int week_x;        // column for week numbers, -1 when they are off
} MonthGrid;

// Computes a month block that grows with the window instead of staying phone
// sized. cols is the full width and rows is the height above the footer.
// Returns 0 when the window cannot hold the smallest grid, so the caller can
// show the required size rather than clipping.
int month_grid_compute(int cols, int rows, int show_weeks, MonthGrid *grid);

#endif
