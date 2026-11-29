#ifndef CAL_TUI_STATE_STATE_H
#define CAL_TUI_STATE_STATE_H

#include "events/model/event.h"
#include "holidays/store/store.h"

enum { TUI_STATUS_CAP = 160 };

// What main hands the interactive front end. It is deliberately plain data:
// tui does not include cli, so the command line layer stays below main.
typedef struct {
    int start_year;
    int start_month;
    int today_valid;
    int today_year;
    int today_month;
    int today_day;

    const char *events_path;
    const char *holidays_path;
    int use_events;
    int use_holidays;

    int monday_first;
    int show_weeks;
    int use_color;
} TuiOptions;

typedef struct {
    int year;
    int month;

    int monday_first;
    int show_weeks;
    int use_color;

    int today_valid;
    int today_year;
    int today_month;
    int today_day;

    // Events are loaded once: a dated event or a yearly one is valid for every
    // year the screen can reach. Holidays are expanded per year, so they are
    // reloaded when the year changes.
    EventList events;
    EventList holidays;

    char holidays_path[HOLIDAYS_PATH_CAP];
    int use_holidays;
    int holidays_explicit;
    int holidays_year;

    // Shown above the key hints. Empty means nothing to report.
    char status[TUI_STATUS_CAP];
} TuiState;

// Loads events and holidays for the starting month. Returns 0 when the run
// cannot start, with the reason in status (a named file that is missing or
// unreadable); the caller prints that before curses owns the screen.
int tui_state_init(TuiState *state, const TuiOptions *options);
void tui_state_free(TuiState *state);

// Movement is clamped to 1..9999. A month step across a year boundary reloads
// the holidays, because rules like Easter resolve differently per year.
void tui_state_move_month(TuiState *state, int delta);
void tui_state_move_year(TuiState *state, int delta);
void tui_state_go_today(TuiState *state);

void tui_state_toggle_monday(TuiState *state);
void tui_state_toggle_weeks(TuiState *state);

#endif
