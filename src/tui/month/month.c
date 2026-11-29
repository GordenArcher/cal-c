#define _XOPEN_SOURCE_EXTENDED 1

#include "tui/month/month.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "core/calendar/calendar.h"
#include "tui/screen/screen.h"

enum {
    TUI_TITLE_CAP = 32,
    // GCC cannot prove day is 1..31 at the snprintf call, so it assumes a
    // %d could need ten digits. These buffers stay comfortably above that
    // worst case instead of trying to out-argue the compiler.
    TUI_WEEK_LABEL_CAP = 32,
    TUI_CHIP_CAP = 32,
    // Below this a wide chip does not fit, so the compact one is used.
    TUI_WIDE_CHIP_CELL = 8,
    // A terminal cell is roughly twice as tall as it is wide, so six columns
    // by three rows is what looks round to the eye.
    TUI_CIRCLE_MIN_CELL = 8,
    TUI_CIRCLE_WIDTH = 6,
    TUI_CIRCLE_ARC = 4,
    // "*26  Label" and ".26  Label" both start the label at column 5.
    TUI_LEGEND_LABEL_COL = 5
};

static int text_start(int x, int width, int len) {
    int offset = (width - len) / 2;
    return x + (offset > 0 ? offset : 0);
}

static void put_centered(WINDOW *win, int row, int x, int width, const char *text,
                         attr_t attrs) {
    int len = (int)strlen(text);
    if (len > width) len = width;

    if (attrs != A_NORMAL) wattron(win, attrs);
    mvwaddnstr(win, row, text_start(x, width, len), text, len);
    if (attrs != A_NORMAL) wattroff(win, attrs);
}

static int color_pair(const TuiState *state, int pair) {
    return (state->use_color && has_colors()) ? COLOR_PAIR(pair) : 0;
}

static void put_wchar(WINDOW *win, int row, int col, wchar_t ch, attr_t attrs) {
    wchar_t text[2] = {ch, L'\0'};

    if (attrs != A_NORMAL) wattron(win, attrs);
    mvwaddnwstr(win, row, col, text, 1);
    if (attrs != A_NORMAL) wattroff(win, attrs);
}

static void put_wide_at(WINDOW *win, int row, int col, const wchar_t *text, attr_t attrs) {
    int len = (int)wcslen(text);

    if (attrs != A_NORMAL) wattron(win, attrs);
    mvwaddnwstr(win, row, col, text, len);
    if (attrs != A_NORMAL) wattroff(win, attrs);
}

// Labels come from the events and holidays files and may contain UTF-8. Wide
// curses needs them as wchar_t; invalid bytes become '?' instead of corrupting
// the cursor position for the rest of the row.
static void widen_label(const char *src, wchar_t *dst, size_t cap) {
    size_t len = 0;
    mbstate_t state;
    memset(&state, 0, sizeof state);

    while (*src && len + 1 < cap) {
        wchar_t wc;
        size_t used = mbrtowc(&wc, src, MB_CUR_MAX, &state);

        if (used == (size_t)-1 || used == (size_t)-2) {
            dst[len++] = L'?';
            src++;
            memset(&state, 0, sizeof state);
            continue;
        }
        if (used == 0) break;

        dst[len++] = wc;
        src += used;
    }

    dst[len] = L'\0';
}

static void draw_title(WINDOW *win, const TuiState *state, const MonthGrid *grid) {
    char title[TUI_TITLE_CAP];
    snprintf(title, sizeof title, "%s %d", MONTH_NAMES[state->month - 1], state->year);

    put_centered(win, grid->top, grid->left, grid->cell_width * DAYS_PER_WEEK,
                 title, A_BOLD);
}

static void draw_weekdays(WINDOW *win, const TuiState *state, const MonthGrid *grid) {
    if (grid->week_x >= 0) {
        wattron(win, A_DIM);
        mvwaddnstr(win, grid->top + 2, grid->week_x, "Wk", MONTH_GRID_WEEK_COLUMNS - 1);
        wattroff(win, A_DIM);
    }

    for (int c = 0; c < DAYS_PER_WEEK; c++) {
        int dow = state->monday_first ? (c + 1) % DAYS_PER_WEEK : c;
        put_centered(win, grid->top + 2,
                     grid->left + c * grid->cell_width, grid->cell_width,
                     DAY_NAMES[dow], A_DIM);
    }
}

// A real circle needs more than one row. When the layout has a blank row above
// the week, today becomes a six-column, three-row block circle: a top arc, a
// red band with the white date, and a bottom arc. Compact layouts fall back to
// a one-row capsule with rounded ends.
static int draw_today(WINDOW *win, const TuiState *state, const MonthGrid *grid,
                      int row, int x, int day) {
    int pair = color_pair(state, TUI_PAIR_TODAY);

    if (pair != 0 && grid->cell_width >= TUI_CIRCLE_MIN_CELL &&
        grid->week_stride >= 3 && row > 0) {
        wchar_t middle[TUI_CHIP_CAP];
        swprintf(middle, TUI_CHIP_CAP, L"  %2d  ", day);

        int mid_x = x + (grid->cell_width - TUI_CIRCLE_WIDTH) / 2;
        int arc_x = mid_x + 1;
        int cap = color_pair(state, TUI_PAIR_TODAY_CAP);

        put_wide_at(win, row - 1, arc_x, L"▄▄▄▄", (attr_t)cap);
        wattron(win, (attr_t)pair | A_BOLD);
        mvwaddnwstr(win, row, mid_x, middle, TUI_CIRCLE_WIDTH);
        wattroff(win, (attr_t)pair | A_BOLD);
        put_wide_at(win, row + 1, arc_x, L"▀▀▀▀", (attr_t)cap);
        return 1;
    }

    if (pair != 0) {
        // One-row capsule: the half-circle caps are red on the terminal
        // background and fuse with the red band between them.
        wchar_t middle[TUI_CHIP_CAP];
        int wide = grid->cell_width >= TUI_WIDE_CHIP_CELL;
        swprintf(middle, TUI_CHIP_CAP, wide ? L" %2d " : L"%2d", day);

        int mid_len = (int)wcslen(middle);
        int len = mid_len + 2;
        int at = x + (grid->cell_width - len) / 2;
        int cap = color_pair(state, TUI_PAIR_TODAY_CAP);

        put_wchar(win, row, at, L'◖', (attr_t)cap);
        wattron(win, (attr_t)pair | A_BOLD);
        mvwaddnwstr(win, row, at + 1, middle, mid_len);
        wattroff(win, (attr_t)pair | A_BOLD);
        put_wchar(win, row, at + 1 + mid_len, L'◗', (attr_t)cap);
        return 0;
    }

    // No colour at all: reverse video plus parentheses keeps it readable.
    char chip[TUI_CHIP_CAP];
    if (grid->cell_width >= TUI_WIDE_CHIP_CELL) {
        snprintf(chip, sizeof chip, "( %2d )", day);
    } else {
        snprintf(chip, sizeof chip, "(%2d)", day);
    }

    put_centered(win, row, x, grid->cell_width, chip, A_BOLD | A_REVERSE);
    return 0;
}

// Events get a bullet and holidays a star under the day. Each marker keeps its
// own colour, so a day with both shows a yellow star and a cyan dot.
static void draw_marks(WINDOW *win, const TuiState *state, int row, int x,
                       int cell_width, int day) {
    int holiday = eventlist_has_on(&state->holidays, state->year, state->month, day);
    int event = eventlist_has_on(&state->events, state->year, state->month, day);
    int count = holiday + event;

    if (count == 0) return;

    int col = x + (cell_width - count) / 2;

    if (holiday) {
        put_wchar(win, row, col, L'★', A_BOLD | (attr_t)color_pair(state, TUI_PAIR_HOLIDAY));
        col++;
    }
    if (event) {
        put_wchar(win, row, col, L'●', (attr_t)color_pair(state, TUI_PAIR_EVENT));
    }
}

static int draw_day(WINDOW *win, const TuiState *state, const MonthGrid *grid,
                    int row, int x, int day) {
    const int dow = date_day_of_week(state->year, state->month, day);
    const int weekend = (dow == SUNDAY || dow == SATURDAY);
    const int is_today = state->today_valid && state->year == state->today_year &&
                         state->month == state->today_month && day == state->today_day;

    if (is_today) {
        return draw_today(win, state, grid, row, x, day);
    }

    char number[TUI_CHIP_CAP];
    snprintf(number, sizeof number, "%2d", day);

    attr_t attrs = A_NORMAL;
    if (eventlist_has_on(&state->holidays, state->year, state->month, day)) {
        attrs |= A_BOLD;
    }
    if (weekend && state->use_color && has_colors()) {
        attrs |= (attr_t)COLOR_PAIR(TUI_PAIR_WEEKEND);
    }

    put_centered(win, row, x, grid->cell_width, number, attrs);
    return 0;
}

static void draw_week_numbers(WINDOW *win, const TuiState *state, const MonthGrid *grid,
                              int row, int last_day) {
    if (grid->week_x < 0) return;

    char week[TUI_WEEK_LABEL_CAP];
    snprintf(week, sizeof week, "%2d", iso_week_number(state->year, state->month, last_day));

    wattron(win, A_DIM);
    mvwaddnstr(win, row, grid->week_x, week, MONTH_GRID_WEEK_COLUMNS - 1);
    wattroff(win, A_DIM);
}

static int month_has_marks(const TuiState *state) {
    const int total = date_days_in_month(state->year, state->month);

    for (int day = 1; day <= total; day++) {
        if (eventlist_has_on(&state->holidays, state->year, state->month, day)) return 1;
        if (eventlist_has_on(&state->events, state->year, state->month, day)) return 1;
    }
    return 0;
}

static void draw_legend_entry(WINDOW *win, const TuiState *state, int row, int left,
                              const char *label, int day, int holiday, int cols) {
    wchar_t wide[EVENT_LABEL_CAP + 1];
    widen_label(label, wide, sizeof wide / sizeof wide[0]);

    if (holiday) {
        put_wchar(win, row, left, L'★',
                  A_BOLD | (attr_t)color_pair(state, TUI_PAIR_HOLIDAY));
    } else {
        put_wchar(win, row, left, L'●', (attr_t)color_pair(state, TUI_PAIR_EVENT));
    }

    mvwprintw(win, row, left + 1, "%2d", day);
    mvwaddnstr(win, row, left + 3, "  ", 2);

    int avail = cols - (left + TUI_LEGEND_LABEL_COL);
    if (avail > 0) {
        mvwaddnwstr(win, row, left + TUI_LEGEND_LABEL_COL, wide, avail);
    }
}

static int draw_legend(WINDOW *win, const TuiState *state, const MonthGrid *grid,
                       int draw_rows, int cols) {
    if (!month_has_marks(state)) return 0;

    int row = grid->top + grid->height;   // the blank row under the grid
    if (row >= draw_rows) return 0;
    row++;

    int room = 1;
    int printed = 0;
    const int total = date_days_in_month(state->year, state->month);

    for (int day = 1; day <= total && room; day++) {
        for (size_t i = 0; i < state->holidays.count; i++) {
            const Event *holiday = &state->holidays.items[i];
            if (!event_occurs_on(holiday, state->year, state->month, day)) continue;

            if (row >= draw_rows) {
                room = 0;
                break;
            }

            draw_legend_entry(win, state, row, grid->left, holiday->label, day, 1, cols);
            row++;
            printed = 1;
        }

        if (!room) break;

        for (size_t i = 0; i < state->events.count; i++) {
            const Event *event = &state->events.items[i];
            if (!event_occurs_on(event, state->year, state->month, day)) continue;

            if (row >= draw_rows) {
                room = 0;
                break;
            }

            draw_legend_entry(win, state, row, grid->left, event->label, day, 0, cols);
            row++;
            printed = 1;
        }
    }

    // A truncated legend should not pretend the rest is not there.
    if (!room && printed && row < draw_rows) {
        wattron(win, A_DIM);
        mvwaddnstr(win, row, grid->left, "...", cols - grid->left);
        wattroff(win, A_DIM);
        row++;
    }

    return row - (grid->top + grid->height);
}

int tui_month_draw(WINDOW *win, const TuiState *state, const MonthGrid *grid, int draw_rows) {
    int screen_cols = getmaxx(win);

    draw_title(win, state, grid);
    draw_weekdays(win, state, grid);

    const int first_dow = date_day_of_week(state->year, state->month, 1);
    const int offset = state->monday_first
                           ? (first_dow + DAYS_PER_WEEK - 1) % DAYS_PER_WEEK
                           : first_dow;
    const int total = date_days_in_month(state->year, state->month);

    for (int w = 0; w < MONTH_GRID_WEEKS; w++) {
        int row = grid->top + MONTH_GRID_HEADER_ROWS + w * grid->week_stride;
        if (row + 1 >= draw_rows) break;

        int row_first = w * DAYS_PER_WEEK - offset + 1;
        if (row_first > total) break;

        int row_last = row_first + DAYS_PER_WEEK - 1;
        if (row_last > total) row_last = total;

        draw_week_numbers(win, state, grid, row, row_last);

        for (int c = 0; c < DAYS_PER_WEEK; c++) {
            int day = row_first + c;
            if (day < 1 || day > total) continue;

            int x = grid->left + c * grid->cell_width;
            int circle = draw_day(win, state, grid, row, x, day);
            if (!circle) draw_marks(win, state, row + 1, x, grid->cell_width, day);
        }
    }

    int legend_rows = draw_legend(win, state, grid, draw_rows, screen_cols);
    return grid->height + legend_rows;
}
