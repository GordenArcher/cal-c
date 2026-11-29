#define _POSIX_C_SOURCE 200809L

#include "support/test.h"

#include <ncurses.h>

#include "tui/keys/keys.h"

static void test_arrows(void) {
    CHECK_INT(tui_keys_action(KEY_LEFT), TUI_ACTION_PREV_MONTH);
    CHECK_INT(tui_keys_action(KEY_RIGHT), TUI_ACTION_NEXT_MONTH);
    CHECK_INT(tui_keys_action(KEY_UP), TUI_ACTION_PREV_YEAR);
    CHECK_INT(tui_keys_action(KEY_DOWN), TUI_ACTION_NEXT_YEAR);
}

static void test_vim_keys(void) {
    CHECK_INT(tui_keys_action('h'), TUI_ACTION_PREV_MONTH);
    CHECK_INT(tui_keys_action('l'), TUI_ACTION_NEXT_MONTH);
    CHECK_INT(tui_keys_action('k'), TUI_ACTION_PREV_YEAR);
    CHECK_INT(tui_keys_action('j'), TUI_ACTION_NEXT_YEAR);
}

static void test_page_keys_move_years(void) {
    CHECK_INT(tui_keys_action(KEY_PPAGE), TUI_ACTION_PREV_YEAR);
    CHECK_INT(tui_keys_action(KEY_NPAGE), TUI_ACTION_NEXT_YEAR);
}

static void test_today_and_toggles(void) {
    CHECK_INT(tui_keys_action('t'), TUI_ACTION_TODAY);
    CHECK_INT(tui_keys_action(KEY_HOME), TUI_ACTION_TODAY);
    CHECK_INT(tui_keys_action('m'), TUI_ACTION_TOGGLE_MONDAY);
    CHECK_INT(tui_keys_action('w'), TUI_ACTION_TOGGLE_WEEKS);
    CHECK_INT(tui_keys_action('?'), TUI_ACTION_HELP);
}

static void test_quit_and_resize(void) {
    CHECK_INT(tui_keys_action('q'), TUI_ACTION_QUIT);
    CHECK_INT(tui_keys_action('Q'), TUI_ACTION_QUIT);
    CHECK_INT(tui_keys_action(3), TUI_ACTION_QUIT);      // Ctrl-C
    CHECK_INT(tui_keys_action(27), TUI_ACTION_QUIT);     // Esc
    CHECK_INT(tui_keys_action(KEY_RESIZE), TUI_ACTION_REDRAW);
}

static void test_other_keys_do_nothing(void) {
    CHECK_INT(tui_keys_action('x'), TUI_ACTION_NONE);
    CHECK_INT(tui_keys_action(KEY_F(5)), TUI_ACTION_NONE);
    CHECK_INT(tui_keys_action('\n'), TUI_ACTION_NONE);
}

int main(void) {
    RUN_TEST(test_arrows);
    RUN_TEST(test_vim_keys);
    RUN_TEST(test_page_keys_move_years);
    RUN_TEST(test_today_and_toggles);
    RUN_TEST(test_quit_and_resize);
    RUN_TEST(test_other_keys_do_nothing);
    return test_report(__FILE__);
}
