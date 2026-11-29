#define _POSIX_C_SOURCE 200809L

#include "support/test.h"

#include <sys/stat.h>

#include "tui/state/state.h"

// mkdtemp is not visible under the strict POSIX feature macro on every
// platform this runs on, so a removed temp file's name gives us a free one.
static void make_empty_dir(char *path, size_t cap) {
    CHECK(test_make_temp(path, cap));
    remove(path);
    CHECK(mkdir(path, 0700) == 0);
}

static TuiOptions options_for(const char *events, const char *holidays,
                              int year, int month) {
    TuiOptions options;
    memset(&options, 0, sizeof options);

    options.start_year = year;
    options.start_month = month;
    options.today_valid = 1;
    options.today_year = 2026;
    options.today_month = 11;
    options.today_day = 29;

    options.events_path = events;
    options.holidays_path = holidays;
    options.use_events = 1;
    options.use_holidays = 1;
    options.use_color = 1;
    return options;
}

static void write_temp(char *path, size_t cap, const char *text) {
    CHECK(test_make_temp(path, cap));
    test_write_file(path, text);
}

static void test_init_loads_events_and_holidays(void) {
    char events[64], holidays[64];
    write_temp(events, sizeof events, "12-25|Christmas\n");
    write_temp(holidays, sizeof holidays, "04-05|Easter\n12-25|Christmas\n2026-12-31|NYE\n");

    TuiState state;
    TuiOptions options = options_for(events, holidays, 2026, 11);
    CHECK(tui_state_init(&state, &options));

    CHECK_INT(state.year, 2026);
    CHECK_INT(state.month, 11);
    CHECK_INT(state.events.count, 1);
    CHECK_INT(state.holidays.count, 3);
    CHECK_INT(state.holidays_year, 2026);

    tui_state_free(&state);
    remove(events);
    remove(holidays);
}

static void test_crossing_a_year_reloads_holidays(void) {
    char events[64], holidays[64];
    write_temp(events, sizeof events, "");
    write_temp(holidays, sizeof holidays, "04-05|Easter\n2026-12-31|NYE\n");

    TuiState state;
    TuiOptions options = options_for(events, holidays, 2026, 11);
    CHECK(tui_state_init(&state, &options));

    tui_state_move_month(&state, 1);                 // December 2026
    CHECK_INT(state.month, 12);
    CHECK_INT(state.year, 2026);
    CHECK_INT(state.holidays.count, 2);

    tui_state_move_month(&state, 1);                 // January 2027
    CHECK_INT(state.month, 1);
    CHECK_INT(state.year, 2027);
    CHECK_INT(state.holidays.count, 1);              // NYE was pinned to 2026
    CHECK_INT(state.holidays_year, 2027);

    tui_state_move_month(&state, -1);                // back to December 2026
    CHECK_INT(state.month, 12);
    CHECK_INT(state.holidays.count, 2);
    CHECK_INT(state.holidays_year, 2026);

    tui_state_free(&state);
    remove(events);
    remove(holidays);
}

static void test_movement_is_clamped_to_the_supported_years(void) {
    TuiState state;
    TuiOptions options = options_for(NULL, NULL, 9999, 12);

    CHECK(tui_state_init(&state, &options));
    tui_state_move_month(&state, 1);
    CHECK_INT(state.year, 9999);
    CHECK_INT(state.month, 12);
    tui_state_move_year(&state, 1);
    CHECK_INT(state.year, 9999);

    tui_state_free(&state);

    options = options_for(NULL, NULL, 1, 1);
    CHECK(tui_state_init(&state, &options));
    tui_state_move_month(&state, -1);
    CHECK_INT(state.year, 1);
    CHECK_INT(state.month, 1);
    tui_state_move_year(&state, -1);
    CHECK_INT(state.year, 1);

    tui_state_free(&state);
}

static void test_go_today(void) {
    char holidays[64];
    write_temp(holidays, sizeof holidays, "04-05|Easter\n");

    TuiState state;
    TuiOptions options = options_for(NULL, holidays, 2027, 1);
    CHECK(tui_state_init(&state, &options));

    tui_state_go_today(&state);
    CHECK_INT(state.year, 2026);
    CHECK_INT(state.month, 11);
    CHECK_INT(state.holidays_year, 2026);

    // Without a clock the jump is refused and the reason is visible.
    state.today_valid = 0;
    tui_state_move_year(&state, 1);
    int year = state.year;
    tui_state_go_today(&state);
    CHECK_INT(state.year, year);
    CHECK(strstr(state.status, "clock") != NULL);

    tui_state_free(&state);
    remove(holidays);
}

static void test_layout_toggles(void) {
    TuiState state;
    TuiOptions options = options_for(NULL, NULL, 2026, 11);

    CHECK(tui_state_init(&state, &options));
    CHECK_INT(state.monday_first, 0);
    CHECK_INT(state.show_weeks, 0);

    tui_state_toggle_monday(&state);
    tui_state_toggle_weeks(&state);
    CHECK_INT(state.monday_first, 1);
    CHECK_INT(state.show_weeks, 1);

    tui_state_toggle_monday(&state);
    tui_state_toggle_weeks(&state);
    CHECK_INT(state.monday_first, 0);
    CHECK_INT(state.show_weeks, 0);

    tui_state_free(&state);
}

static void test_a_named_missing_file_stops_startup(void) {
    TuiState state;
    TuiOptions options = options_for("/tmp/cal_test_no_such_tui_events", NULL, 2026, 11);

    CHECK(!tui_state_init(&state, &options));
    CHECK(strstr(state.status, "events file") != NULL);
    tui_state_free(&state);

    options = options_for(NULL, "/tmp/cal_test_no_such_tui_holidays", 2026, 11);
    CHECK(!tui_state_init(&state, &options));
    CHECK(strstr(state.status, "holidays file") != NULL);
    tui_state_free(&state);
}
static void test_missing_default_files_are_fine(void) {
    char home[64];
    make_empty_dir(home, sizeof home);

    setenv("HOME", home, 1);
    unsetenv("CAL_EVENTS");
    unsetenv("CAL_HOLIDAYS");

    TuiOptions options = options_for(NULL, NULL, 2026, 11);

    TuiState state;
    CHECK(tui_state_init(&state, &options));
    CHECK_INT(state.events.count, 0);
    CHECK_INT(state.holidays.count, 0);

    tui_state_free(&state);
    rmdir(home);
}

int main(void) {
    // Default file lookup reads HOME. An empty home keeps the tests from
    // picking up the developer's real events and holidays.
    char home[64];
    make_empty_dir(home, sizeof home);
    setenv("HOME", home, 1);
    unsetenv("CAL_EVENTS");
    unsetenv("CAL_HOLIDAYS");

    RUN_TEST(test_init_loads_events_and_holidays);
    RUN_TEST(test_crossing_a_year_reloads_holidays);
    RUN_TEST(test_movement_is_clamped_to_the_supported_years);
    RUN_TEST(test_go_today);
    RUN_TEST(test_layout_toggles);
    RUN_TEST(test_a_named_missing_file_stops_startup);
    RUN_TEST(test_missing_default_files_are_fine);

    rmdir(home);
    return test_report(__FILE__);
}
