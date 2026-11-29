#include "render/wide/month/month.h"

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/calendar/calendar.h"
#include "render/layout/layout.h"
#include "render/style/style.h"

enum {
    WIDE_TITLE_CAP = 32,
    // Same reason as the curses renderer: GCC's format-truncation analysis
    // treats a %d as potentially ten digits, so leave room for that.
    WIDE_CHIP_CAP = 32,
    WIDE_NUMBER_CAP = 32,
    WIDE_DAY_NAME_LEN = 2,
    WIDE_LEGEND_LABEL_COL = 5,
    WIDE_CHIP_CELL = 8,       // below this the compact "(29)" fits better
    WIDE_CIRCLE_MIN_CELL = 8,
    // Three rows is what makes a six-column block read as a circle: a cell is
    // roughly twice as tall as it is wide, so width and height end up equal
    // in screen pixels.
    WIDE_CIRCLE_MIN_STRIDE = 3,
    WIDE_CIRCLE_ARC = 4,
    // A week is the day row plus the mark row. Anything after that is the
    // breathing space that the stride adds on tall terminals.
    WIDE_WEEK_ROWS = 2,
    // Holidays are read first, then events, so both loops are kept together
    // instead of duplicating the legend body.
    WIDE_LEGEND_GROUPS = 2
};

typedef struct {
    FILE *out;
    const RenderOptions *opts;
    int unicode;

    const char *reset;
    const char *bold;
    const char *dim;
    const char *red;
    const char *cyan;
    const char *yellow;
    const char *chip;

    const char *event_mark;
    const char *holiday_mark;
} Wide;

// Every cell is wider than its contents, so text is centered by padding both
// sides. Keeping the padding explicit means each printed line is exactly the
// same visible width, which the year view depends on when it places blocks
// side by side.
static void spaces(Wide *w, int count) {
    for (int i = 0; i < count; i++) fputc(' ', w->out);
}

static int center_pad(int width, int len) {
    int pad = (width - len) / 2;
    return pad > 0 ? pad : 0;
}

static void print_centered(Wide *w, int width, const char *text,
                           const char *first, const char *second) {
    int len = (int)strlen(text);
    int pad = center_pad(width, len);

    spaces(w, pad);
    fputs(first, w->out);
    fputs(second, w->out);
    fputs(text, w->out);
    fputs(w->reset, w->out);
    spaces(w, width - len - pad);
}

// Cutting a label at a byte offset can split a multi-byte character, which
// shows up as a replacement glyph and shifts the rest of the row. Walk whole
// UTF-8 sequences instead and stop before the one that would overflow.
static int utf8_fit(const char *text, int max_bytes) {
    int used = 0;

    while (text[used] != '\0' && used < max_bytes) {
        unsigned char c = (unsigned char)text[used];
        int len = 1;

        if ((c & 0xE0) == 0xC0) len = 2;
        else if ((c & 0xF0) == 0xE0) len = 3;
        else if ((c & 0xF8) == 0xF0) len = 4;

        if (used + len > max_bytes) break;
        used += len;
    }

    return used;
}

static int is_today(const Today *today, int year, int month, int day) {
    return today->valid && today->year == year && today->month == month &&
           today->day == day;
}

// The title is centered over the grid rather than over the terminal, so a
// narrow week-number column does not pull it off center.
static void print_title(Wide *w, int year, int month, const MonthGrid *grid) {
    char title[WIDE_TITLE_CAP];
    snprintf(title, sizeof title, "%s %d", MONTH_NAMES[month - 1], year);

    int width = grid->cell_width * DAYS_PER_WEEK;
    int x = grid->left + center_pad(width, (int)strlen(title));

    spaces(w, x);
    fputs(w->bold, w->out);
    fputs(title, w->out);
    fputs(w->reset, w->out);
    fputc('\n', w->out);
}

static void print_blank_row(Wide *w) {
    fputc('\n', w->out);
}

// Week numbers get a label in the header only when the column is on; the
// numbers alone are ambiguous the first time you see them.
static void print_weekdays(Wide *w, const RenderOptions *opts, const MonthGrid *grid) {
    if (grid->week_x >= 0) {
        spaces(w, grid->week_x);
        fputs(w->dim, w->out);
        fputs("Wk", w->out);
        fputs(w->reset, w->out);
        spaces(w, grid->left - grid->week_x - 2);
    } else {
        spaces(w, grid->left);
    }

    for (int c = 0; c < DAYS_PER_WEEK; c++) {
        int dow = opts->monday_first ? (c + 1) % DAYS_PER_WEEK : c;
        int pad = center_pad(grid->cell_width, WIDE_DAY_NAME_LEN);

        spaces(w, pad);
        fputs(w->dim, w->out);
        fputs(DAY_NAMES[dow], w->out);
        fputs(w->reset, w->out);
        spaces(w, grid->cell_width - WIDE_DAY_NAME_LEN - pad);
    }

    fputc('\n', w->out);
}

// The circle is built from arcs on the rows above and below today. A lower
// half block on the row above and an upper half block below join the red band
// in the middle, which is what gives the shape its round silhouette.
static void print_arc(Wide *w, int cell_width, int top) {
    int pad = center_pad(cell_width, WIDE_CIRCLE_ARC);

    spaces(w, pad);
    fputs(w->red, w->out);
    fputs(top ? "▄▄▄▄" : "▀▀▀▀", w->out);
    fputs(w->reset, w->out);
    spaces(w, cell_width - WIDE_CIRCLE_ARC - pad);
}

// The top arc belongs to the blank row above the week, not the day row.
// Printing it as its own row keeps the output strictly top to bottom, with no
// cursor moves back up that could break when the terminal is resized.
static void print_arc_row(Wide *w, const MonthGrid *grid, int today_col) {
    spaces(w, grid->left);

    for (int c = 0; c < DAYS_PER_WEEK; c++) {
        if (c == today_col) print_arc(w, grid->cell_width, 1);
        else spaces(w, grid->cell_width);
    }

    fputc('\n', w->out);
}

// Weekend red and holiday bold are separate styles on purpose: an escape
// sequence for one does not cancel the other, so a holiday on a Saturday
// stays both.
static void print_day_number(Wide *w, int cell_width, int day, int holiday, int weekend) {
    char number[WIDE_NUMBER_CAP];
    snprintf(number, sizeof number, "%2d", day);
    print_centered(w, cell_width, number, weekend ? w->red : "",
                   holiday ? w->bold : "");
}

// Three ways to mark today, in order of what the terminal can support:
// a three-row circle with a red band, a one-row capsule with round ends, or
// plain parentheses when colour is off. The date is white on red in the
// first two so it stays readable against the highlight.
static void print_today(Wide *w, int cell_width, int day, int circle) {
    if (!w->opts->use_color) {
        char text[WIDE_CHIP_CAP];
        snprintf(text, sizeof text, cell_width >= WIDE_CHIP_CELL ? "( %2d )" : "(%2d)", day);
        print_centered(w, cell_width, text, "", "");
        return;
    }

    if (circle) {
        char band[WIDE_CHIP_CAP];
        snprintf(band, sizeof band, "  %2d  ", day);
        print_centered(w, cell_width, band, w->chip, w->bold);
        return;
    }

    if (w->unicode) {
        char middle[WIDE_CHIP_CAP];
        int wide = cell_width >= WIDE_CHIP_CELL;
        snprintf(middle, sizeof middle, wide ? " %2d " : "%2d", day);

        int middle_len = (int)strlen(middle);
        int total = middle_len + 2;
        int pad = center_pad(cell_width, total);

        spaces(w, pad);
        fputs(w->red, w->out);
        fputs("◖", w->out);
        fputs(w->reset, w->out);
        fputs(w->chip, w->out);
        fputs(middle, w->out);
        fputs(w->reset, w->out);
        fputs(w->red, w->out);
        fputs("◗", w->out);
        fputs(w->reset, w->out);
        spaces(w, cell_width - total - pad);
        return;
    }

    char text[WIDE_CHIP_CAP];
    snprintf(text, sizeof text, cell_width >= WIDE_CHIP_CELL ? "( %2d )" : "(%2d)", day);
    print_centered(w, cell_width, text, w->chip, w->bold);
}

// A day with both a holiday and an event shows both markers. Letting one
// replace the other would silently drop information the legend promised.
static void print_marks(Wide *w, int cell_width, int holiday, int event) {
    int count = holiday + event;

    if (count == 0) {
        spaces(w, cell_width);
        return;
    }

    int pad = center_pad(cell_width, count);

    spaces(w, pad);
    if (holiday) {
        fputs(w->yellow, w->out);
        fputs(w->holiday_mark, w->out);
        fputs(w->reset, w->out);
    }
    if (event) {
        fputs(w->cyan, w->out);
        fputs(w->event_mark, w->out);
        fputs(w->reset, w->out);
    }
    spaces(w, cell_width - count - pad);
}

// The week number column is reserved by the layout, so the prefix fills it
// even on a row that has no days. Skipping the spaces there would shift the
// whole row left by three columns.
static void print_week_prefix(Wide *w, const MonthGrid *grid, int week_number) {
    if (grid->week_x >= 0) {
        spaces(w, grid->week_x);
        fputs(w->dim, w->out);
        fprintf(w->out, "%2d", week_number);
        fputs(w->reset, w->out);
        spaces(w, grid->left - grid->week_x - 2);
    } else {
        spaces(w, grid->left);
    }
}

// Blank cells still take their full width. The grid is a fixed number of
// columns per row, and a short month must not make the following rows drift.
static void print_day_row(Wide *w, const MonthGrid *grid,
                          int year, int month, int row_first, int row_last,
                          int total, const EventList *holidays,
                          const Today *today, int circle) {
    if (row_first > total) {
        spaces(w, grid->left);
        for (int c = 0; c < DAYS_PER_WEEK; c++) spaces(w, grid->cell_width);
        fputc('\n', w->out);
        return;
    }

    print_week_prefix(w, grid, iso_week_number(year, month, row_last));

    for (int c = 0; c < DAYS_PER_WEEK; c++) {
        int day = row_first + c;

        if (day < 1 || day > total) {
            spaces(w, grid->cell_width);
            continue;
        }

        if (is_today(today, year, month, day)) {
            print_today(w, grid->cell_width, day, circle);
        } else {
            int dow = date_day_of_week(year, month, day);
            int holiday = eventlist_has_on(holidays, year, month, day);
            print_day_number(w, grid->cell_width, day, holiday,
                             dow == SUNDAY || dow == SATURDAY);
        }
    }

    fputc('\n', w->out);
}

// Today's circle borrows the mark row for its bottom arc, so it owns that
// cell instead of drawing a mark there. The legend still lists the day's
// events, which is where the details live anyway.
static void print_marks_row(Wide *w, const MonthGrid *grid, int year, int month,
                            int row_first, int total,
                            const EventList *events, const EventList *holidays,
                            const Today *today, int circle) {
    if (row_first > total) {
        spaces(w, grid->left);
        for (int c = 0; c < DAYS_PER_WEEK; c++) spaces(w, grid->cell_width);
        fputc('\n', w->out);
        return;
    }

    spaces(w, grid->left);

    for (int c = 0; c < DAYS_PER_WEEK; c++) {
        int day = row_first + c;

        if (day < 1 || day > total) {
            spaces(w, grid->cell_width);
        } else if (circle && is_today(today, year, month, day)) {
            print_arc(w, grid->cell_width, 0);
        } else {
            int holiday = eventlist_has_on(holidays, year, month, day);
            int event = eventlist_has_on(events, year, month, day);
            print_marks(w, grid->cell_width, holiday, event);
        }
    }

    fputc('\n', w->out);
}

// The legend separator is only printed when there is something to list, so a
// bare month keeps the same compact shape it had before events existed.
static int month_has_marks(int year, int month, const EventList *events,
                           const EventList *holidays) {
    int total = date_days_in_month(year, month);

    for (int day = 1; day <= total; day++) {
        if (eventlist_has_on(holidays, year, month, day)) return 1;
        if (eventlist_has_on(events, year, month, day)) return 1;
    }
    return 0;
}

// Holidays come before events on a shared day, matching the grid: shared
// calendar context first, then personal entries.
static void print_legend(Wide *w, int year, int month, const MonthGrid *grid,
                         const EventList *events, const EventList *holidays,
                         int cols, int rows) {
    if (!month_has_marks(year, month, events, holidays)) return;

    int row = grid->top + grid->height;   // blank separator
    if (row >= rows) return;
    fputc('\n', w->out);
    row++;

    int total = date_days_in_month(year, month);

    for (int day = 1; day <= total; day++) {
        for (int pass = 0; pass < WIDE_LEGEND_GROUPS; pass++) {
            const EventList *list = pass == 0 ? holidays : events;
            const char *mark = pass == 0 ? w->holiday_mark : w->event_mark;

            // A caller may pass no events or no holidays at all. The other
            // list can still have entries, so skip the empty side instead of
            // assuming both exist.
            if (!list) continue;

            for (size_t i = 0; i < list->count; i++) {
                const Event *entry = &list->items[i];
                if (!event_occurs_on(entry, year, month, day)) continue;
                if (row >= rows) return;

                spaces(w, grid->left);
                fputs(pass == 0 ? w->yellow : w->cyan, w->out);
                fputs(mark, w->out);
                fputs(w->reset, w->out);
                fprintf(w->out, "%2d  ", day);

                // Labels may contain UTF-8. Clip at a character boundary
                // rather than a column so the terminal never gets half a
                // glyph and shifts the rest of the row.
                int avail = cols - (grid->left + WIDE_LEGEND_LABEL_COL);
                if (avail > 0) {
                    fwrite(entry->label, 1, (size_t)utf8_fit(entry->label, avail), w->out);
                }

                fputc('\n', w->out);
                row++;
            }
        }
    }
}

int wide_month_print(FILE *out, int year, int month, const RenderOptions *opts,
                     const Today *today, const EventList *events,
                     const EventList *holidays, int cols, int rows) {
    setlocale(LC_CTYPE, "");

    MonthGrid grid;
    if (!month_grid_compute(cols, rows, opts->show_weeks, &grid)) return 0;

    Wide w;
    w.out = out;
    w.opts = opts;
    w.unicode = MB_CUR_MAX > 1;
    w.reset = style_apply(opts, ANSI_RESET);
    w.bold = style_apply(opts, ANSI_BOLD);
    w.dim = style_apply(opts, ANSI_DIM);
    w.red = style_apply(opts, ANSI_RED);
    w.cyan = style_apply(opts, ANSI_CYAN);
    w.yellow = style_apply(opts, ANSI_YELLOW);
    w.chip = style_apply(opts, ANSI_WHITE_ON_RED);
    w.event_mark = w.unicode ? "●" : ".";
    w.holiday_mark = w.unicode ? "★" : "*";

    const int first_dow = date_day_of_week(year, month, 1);
    const int offset = opts->monday_first
                           ? (first_dow + DAYS_PER_WEEK - 1) % DAYS_PER_WEEK
                           : first_dow;
    const int total = date_days_in_month(year, month);

    int today_day = 0;
    if (today->valid && today->year == year && today->month == month) today_day = today->day;

    int today_index = today_day > 0 ? today_day + offset - 1 : -1;
    int today_week = today_index >= 0 ? today_index / DAYS_PER_WEEK : -1;
    int today_col = today_index >= 0 ? today_index % DAYS_PER_WEEK : -1;

    // A three-row circle needs the blank row above the week. With stride 2
    // that row carries the previous week's marks, so only draw it when the
    // layout actually has breathing space.
    // The circle needs a blank row above the day row for its top arc. With a
    // stride of two that row carries the previous week's marks, so the
    // capsule is the honest fallback rather than drawing over them.
    int circle = opts->use_color && w.unicode && today_day > 0 &&
                 grid.cell_width >= WIDE_CIRCLE_MIN_CELL &&
                 grid.week_stride >= WIDE_CIRCLE_MIN_STRIDE;

    for (int i = 0; i < grid.top; i++) print_blank_row(&w);

    print_title(&w, year, month, &grid);
    print_blank_row(&w);
    print_weekdays(&w, opts, &grid);

    // Week zero's top arc lives in the blank row under the weekday header.
    if (circle && today_week == 0) print_arc_row(&w, &grid, today_col);
    else print_blank_row(&w);

    for (int week = 0; week < MONTH_GRID_WEEKS; week++) {
        int row_first = week * DAYS_PER_WEEK - offset + 1;
        int row_last = row_first + DAYS_PER_WEEK - 1;
        if (row_last > total) row_last = total;

        print_day_row(&w, &grid, year, month, row_first, row_last, total,
                      holidays, today, circle);
        print_marks_row(&w, &grid, year, month, row_first, total,
                        events, holidays, today, circle);

        // The row directly above the next week is the last of this week's
        // breathing space. That is where the next week's top arc goes, which
        // is why the check looks one week ahead.
        if (week < MONTH_GRID_WEEKS - 1) {
            for (int k = WIDE_WEEK_ROWS; k < grid.week_stride; k++) {
                if (k == grid.week_stride - 1 && circle && today_week == week + 1) {
                    print_arc_row(&w, &grid, today_col);
                } else {
                    print_blank_row(&w);
                }
            }
        }
    }

    print_legend(&w, year, month, &grid, events, holidays, cols, rows);
    return 1;
}
