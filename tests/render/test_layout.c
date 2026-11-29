#define _POSIX_C_SOURCE 200809L

#include "support/test.h"

#include "render/layout/layout.h"

static void test_grows_cells_to_fill_width(void) {
    MonthGrid grid;

    CHECK(month_grid_compute(100, 28, 0, &grid));
    CHECK_INT(grid.cell_width, 13);
    CHECK_INT(grid.left, 4);
    CHECK_INT(grid.week_x, -1);

    // Past the cell cap, the extra width becomes margins instead of gaps.
    CHECK(month_grid_compute(200, 40, 0, &grid));
    CHECK_INT(grid.cell_width, 16);
    CHECK_INT(grid.left, 44);
}

static void test_week_numbers_take_a_column(void) {
    MonthGrid grid;

    CHECK(month_grid_compute(100, 28, 1, &grid));
    CHECK_INT(grid.cell_width, 13);
    CHECK_INT(grid.left, 6);
    CHECK_INT(grid.week_x, 3);

    CHECK(month_grid_compute(35, 18, 1, &grid));
    CHECK_INT(grid.cell_width, 4);
    CHECK_INT(grid.left, 5);
    CHECK_INT(grid.week_x, 2);
}

static void test_weeks_get_more_space_when_there_is_room(void) {
    MonthGrid grid;

    CHECK(month_grid_compute(100, 24, 0, &grid));
    CHECK_INT(grid.week_stride, 2);
    CHECK_INT(grid.height, 16);
    CHECK_INT(grid.top, 3);

    CHECK(month_grid_compute(100, 26, 0, &grid));
    CHECK_INT(grid.week_stride, 3);
    CHECK_INT(grid.height, 21);
    CHECK_INT(grid.top, 1);

    CHECK(month_grid_compute(200, 40, 0, &grid));
    CHECK_INT(grid.week_stride, 4);
    CHECK_INT(grid.height, 26);
    CHECK_INT(grid.top, 6);
}

static void test_smallest_usable_grid(void) {
    MonthGrid grid;

    CHECK(month_grid_compute(MONTH_GRID_MIN_COLS, MONTH_GRID_MIN_DRAW_ROWS, 0, &grid));
    CHECK_INT(grid.cell_width, 4);
    CHECK_INT(grid.left, 2);
    CHECK_INT(grid.week_stride, 2);
    CHECK_INT(grid.height, 16);
    CHECK_INT(grid.top, 0);
}

static void test_too_small_is_refused(void) {
    MonthGrid grid;

    CHECK(!month_grid_compute(MONTH_GRID_MIN_COLS - 1, MONTH_GRID_MIN_DRAW_ROWS, 0, &grid));
    CHECK(!month_grid_compute(MONTH_GRID_MIN_COLS, MONTH_GRID_MIN_DRAW_ROWS - 1, 0, &grid));

    // A week number column needs three more columns.
    CHECK(month_grid_compute(MONTH_GRID_MIN_COLS + MONTH_GRID_WEEK_COLUMNS,
                           MONTH_GRID_MIN_DRAW_ROWS, 1, &grid));
    CHECK(!month_grid_compute(MONTH_GRID_MIN_COLS, MONTH_GRID_MIN_DRAW_ROWS, 1, &grid));
}

int main(void) {
    RUN_TEST(test_grows_cells_to_fill_width);
    RUN_TEST(test_week_numbers_take_a_column);
    RUN_TEST(test_weeks_get_more_space_when_there_is_room);
    RUN_TEST(test_smallest_usable_grid);
    RUN_TEST(test_too_small_is_refused);
    return test_report(__FILE__);
}
