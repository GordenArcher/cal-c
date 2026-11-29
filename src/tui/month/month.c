#include "tui/month/month.h"

#include <stdio.h>
#include <string.h>

#include "core/calendar/calendar.h"
#include "render/month/month.h"
#include "render/style/options.h"
#include "tui/screen/screen.h"

enum {
    TUI_TITLE_CAP = 32,
    TUI_WEEK_LABEL_CAP = 4,
    TUI_DAY_NAME_LEN = 2,
    // "*15  Label" starts the label at 5, "15  Label" at 4. The star is not
    // part of the event layout, so the two indents differ by one.
    TUI_HOLIDAY_LABEL_COL = 5,
    TUI_EVENT_LABEL_COL = 4
};

static int month_has_marks(const TuiState *state) {
    const int total = date_days_in_month(state->year, state->month);

    for (int day = 1; day <= total; day++) {
        if (eventlist_has_on(&state->holidays, state->year, state->month, day)) return 1;
        if (eventlist_has_on(&state->events, state->year, state->month, day)) return 1;
    }
    return 0;
}

// Writes at most avail characters so a long label cannot wrap into the row
// below and leave the screen out of step with the layout.
static void add_clipped(WINDOW *win, int row, int col, const char *text, int avail) {
    if (avail <= 0) return;
    mvwaddnstr(win, row, col, text, avail);
}

static void draw_title(WINDOW *win, const TuiState *state, int row, int left, int width) {
    char title[TUI_TITLE_CAP];
    snprintf(title, sizeof title, "%s %d", MONTH_NAMES[state->month - 1], state->year);

    int room = (int)strlen(title);
    if (room > width) room = width;
    int offset = left + (width - room) / 2;

    wattron(win, A_BOLD);
    mvwaddnstr(win, row, offset, title, room);
    wattroff(win, A_BOLD);
}

static void draw_weekdays(WINDOW *win, const TuiState *state, int row, int left) {
    int col = left;

    if (state->show_weeks) {
        wattron(win, A_DIM);
        mvwaddnstr(win, row, col, "Wk ", WEEKNUM_WIDTH);
        wattroff(win, A_DIM);
        col += WEEKNUM_WIDTH;
    }

    wattron(win, A_DIM);
    for (int c = 0; c < DAYS_PER_WEEK; c++) {
        int dow = state->monday_first ? (c + 1) % DAYS_PER_WEEK : c;
        mvwaddnstr(win, row, col, DAY_NAMES[dow], TUI_DAY_NAME_LEN);
        col += CELL_WIDTH;
    }
    wattroff(win, A_DIM);
}

// Days with an event are underlined, holidays are bold, today is reversed and
// weekends are red. Attributes stack, so none of them hides another.
static void draw_day(WINDOW *win, const TuiState *state, int row, int col, int day) {
    const int dow = date_day_of_week(state->year, state->month, day);
    const int weekend = (dow == SUNDAY || dow == SATURDAY);
    const int is_today = state->today_valid && state->year == state->today_year &&
                         state->month == state->today_month && day == state->today_day;

    attr_t attrs = A_NORMAL;
    if (is_today) attrs |= A_REVERSE;
    if (eventlist_has_on(&state->holidays, state->year, state->month, day)) attrs |= A_BOLD;
    if (eventlist_has_on(&state->events, state->year, state->month, day)) attrs |= A_UNDERLINE;

    int pair = (weekend && state->use_color && has_colors()) ? COLOR_PAIR(TUI_PAIR_WEEKEND) : 0;

    if (attrs != A_NORMAL || pair != 0) wattron(win, attrs | (attr_t)pair);
    mvwprintw(win, row, col, "%2d", day);
    if (attrs != A_NORMAL || pair != 0) wattroff(win, attrs | (attr_t)pair);
}

static void draw_legend_line(WINDOW *win, int row, int left, int day, const char *label,
                             int label_col, int avail, attr_t day_attrs, int with_star) {
    int col = left;

    if (with_star) {
        mvwaddch(win, row, col, '*');
        col++;
    }

    wattron(win, day_attrs);
    mvwprintw(win, row, col, "%2d", day);
    wattroff(win, day_attrs);

    add_clipped(win, row, left + label_col, label, avail);
}

int tui_month_draw(WINDOW *win, const TuiState *state, int top, int max_rows) {
    RenderOptions opts = {state->monday_first, state->show_weeks, state->use_color};
    const int width = month_block_width(&opts);

    int screen_rows, screen_cols;
    getmaxyx(win, screen_rows, screen_cols);

    if (max_rows < 2 || screen_cols < width + 2 || top >= screen_rows) return 0;

    int left = (screen_cols - width) / 2;
    const int limit = top + max_rows;

    draw_title(win, state, top, left, width);
    draw_weekdays(win, state, top + 1, left);

    const int first_dow = date_day_of_week(state->year, state->month, 1);
    const int offset = state->monday_first
                           ? (first_dow + DAYS_PER_WEEK - 1) % DAYS_PER_WEEK
                           : first_dow;
    const int total = date_days_in_month(state->year, state->month);

    int row = top + HEADER_LINES;

    for (int r = 0; r < MAX_WEEK_ROWS && row < limit; r++) {
        const int row_first = r * DAYS_PER_WEEK - offset + 1;
        if (row_first > total) break;

        int row_last = row_first + DAYS_PER_WEEK - 1;
        if (row_last > total) row_last = total;

        int col = left;

        if (state->show_weeks) {
            char week[TUI_WEEK_LABEL_CAP];
            snprintf(week, sizeof week, "%2d ", iso_week_number(state->year, state->month, row_last));
            wattron(win, A_DIM);
            mvwaddnstr(win, row, col, week, WEEKNUM_WIDTH);
            wattroff(win, A_DIM);
            col += WEEKNUM_WIDTH;
        }

        for (int c = 0; c < DAYS_PER_WEEK; c++) {
            int day = row_first + c;

            if (day < 1 || day > total) {
                mvwaddnstr(win, row, col, "   ", CELL_WIDTH);
            } else {
                draw_day(win, state, row, col, day);
            }

            col += CELL_WIDTH - 1;
            if (c < DAYS_PER_WEEK - 1) {
                waddch(win, ' ');
                col++;
            }
        }

        row++;
    }

    if (!month_has_marks(state) || row >= limit) return row - top;

    // One blank line separates the grid from the legend, matching the normal
    // view. Without room for both, the grid wins.
    row++;
    if (row >= limit) return row - top;

    int room = 1;
    int printed = 0;

    for (int day = 1; day <= total && room; day++) {
        for (size_t i = 0; i < state->holidays.count; i++) {
            const Event *holiday = &state->holidays.items[i];
            if (!event_occurs_on(holiday, state->year, state->month, day)) continue;

            if (row >= limit) {
                room = 0;
                break;
            }

            draw_legend_line(win, row, left, day, holiday->label, TUI_HOLIDAY_LABEL_COL,
                             screen_cols - (left + TUI_HOLIDAY_LABEL_COL), A_BOLD, 1);
            row++;
            printed = 1;
        }

        if (!room) break;

        for (size_t i = 0; i < state->events.count; i++) {
            const Event *event = &state->events.items[i];
            if (!event_occurs_on(event, state->year, state->month, day)) continue;

            if (row >= limit) {
                room = 0;
                break;
            }

            draw_legend_line(win, row, left, day, event->label, TUI_EVENT_LABEL_COL,
                             screen_cols - (left + TUI_EVENT_LABEL_COL), A_UNDERLINE, 0);
            row++;
            printed = 1;
        }
    }

    // A truncated legend should not look like the whole list.
    if (!room && printed && row < limit) {
        wattron(win, A_DIM);
        mvwaddnstr(win, row, left, "...", screen_cols - left);
        wattroff(win, A_DIM);
        row++;
    }

    return row - top;
}
