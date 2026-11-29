#include "tui/state/state.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "core/calendar/calendar.h"
#include "events/store/store.h"

static void set_status(TuiState *state, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(state->status, sizeof state->status, fmt, ap);
    va_end(ap);
}

// Holidays are decoration around the calendar, so a failure after startup is
// reported in the status line instead of ending the run. The old list is
// already freed, which leaves the year without holidays rather than showing
// last year's dates in this one.
static int load_holidays(TuiState *state) {
    eventlist_free(&state->holidays);
    eventlist_init(&state->holidays);
    state->holidays_year = state->year;

    if (!state->use_holidays) return 1;

    switch (holidays_load(state->holidays_path, state->year, &state->holidays, NULL)) {
    case HOLIDAYS_OK:
        return 1;
    case HOLIDAYS_NOT_FOUND:
        // A missing default file is normal. A named file that vanished after
        // startup deserves a line in the status bar.
        if (state->holidays_explicit) {
            set_status(state, "Cannot open holidays file: %s", state->holidays_path);
            return 0;
        }
        return 1;
    case HOLIDAYS_ERROR:
        set_status(state, "Could not read holidays file: %s", state->holidays_path);
        return 0;
    }
    return 0;
}

int tui_state_init(TuiState *state, const TuiOptions *options) {
    memset(state, 0, sizeof *state);
    eventlist_init(&state->events);
    eventlist_init(&state->holidays);

    state->year = options->start_year;
    state->month = options->start_month;
    state->monday_first = options->monday_first;
    state->show_weeks = options->show_weeks;
    state->use_color = options->use_color;

    state->today_valid = options->today_valid;
    state->today_year = options->today_year;
    state->today_month = options->today_month;
    state->today_day = options->today_day;

    state->use_holidays = options->use_holidays;
    state->holidays_explicit = options->holidays_path != NULL;

    if (options->use_events) {
        char path[STORE_PATH_CAP];
        if (store_resolve_path(options->events_path, path, sizeof path)) {
            switch (store_load(path, &state->events, NULL)) {
            case STORE_OK:
                break;
            case STORE_NOT_FOUND:
                // Only a file the user named is worth stopping for.
                if (options->events_path) {
                    set_status(state, "Cannot open events file: %s", path);
                    return 0;
                }
                break;
            case STORE_ERROR:
                set_status(state, "Could not read events file: %s", path);
                return 0;
            }
        }
    }

    if (state->use_holidays) {
        if (holidays_resolve_path(options->holidays_path, state->holidays_path,
                                  sizeof state->holidays_path)) {
            if (!load_holidays(state)) return 0;
        } else if (options->holidays_path) {
            set_status(state, "Cannot use holidays file: %s", options->holidays_path);
            return 0;
        }
    }

    return 1;
}

void tui_state_free(TuiState *state) {
    eventlist_free(&state->events);
    eventlist_free(&state->holidays);
}

void tui_state_move_month(TuiState *state, int delta) {
    int month = state->month + delta;
    int year = state->year;

    while (month > MONTHS_PER_YEAR) {
        month -= MONTHS_PER_YEAR;
        year++;
    }
    while (month < 1) {
        month += MONTHS_PER_YEAR;
        year--;
    }

    // At the edges of the supported range the key simply does nothing, which
    // is calmer than jumping to the other end of the timeline.
    if (year < 1 || year > MAX_YEAR) return;

    state->month = month;
    state->status[0] = '\0';

    if (year != state->year) {
        state->year = year;
        load_holidays(state);
    }
}

void tui_state_move_year(TuiState *state, int delta) {
    int year = state->year + delta;
    if (year < 1 || year > MAX_YEAR) return;

    state->year = year;
    state->status[0] = '\0';
    load_holidays(state);
}

void tui_state_go_today(TuiState *state) {
    if (!state->today_valid) {
        set_status(state, "The system clock is unavailable");
        return;
    }

    int changed_year = state->year != state->today_year;
    state->year = state->today_year;
    state->month = state->today_month;
    state->status[0] = '\0';

    if (changed_year) load_holidays(state);
}

void tui_state_toggle_monday(TuiState *state) {
    state->monday_first = !state->monday_first;
}

void tui_state_toggle_weeks(TuiState *state) {
    state->show_weeks = !state->show_weeks;
}
