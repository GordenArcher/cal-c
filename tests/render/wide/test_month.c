#define _POSIX_C_SOURCE 200809L

#include "support/test.h"
#include "support/fixtures.h"

#include "core/clock/clock.h"
#include "events/model/event.h"
#include "render/style/options.h"
#include "render/style/style.h"
#include "render/wide/month/month.h"

enum { OUT_CAP = 32768 };

static const Today TODAY = {1, 2026, 11, 29};
static const Today NO_TODAY = {0, 0, 0, 0};

static int render(char *buf, size_t cap, const RenderOptions *opts, const Today *today,
                  const EventList *events, const EventList *holidays, int cols, int rows) {
    FILE *f = tmpfile();
    int printed = wide_month_print(f, 2026, 11, opts, today, events, holidays, cols, rows);
    test_slurp(f, buf, cap);
    fclose(f);
    return printed;
}

static void test_too_small_falls_back(void) {
    RenderOptions plain = {0, 0, 0};
    char out[OUT_CAP];

    CHECK_INT(render(out, sizeof out, &plain, &NO_TODAY, NULL, NULL, 20, 10), 0);
}

static void test_uses_the_terminal_width(void) {
    RenderOptions plain = {0, 0, 0};
    char out[OUT_CAP];

    CHECK_INT(render(out, sizeof out, &plain, &TODAY, NULL, NULL, 100, 30), 1);
    CHECK(strstr(out, "November 2026") != NULL);

    // The compact block is 20 columns; a wide render has to be noticeably
    // wider, otherwise this feature did nothing.
    size_t longest = 0;
    for (const char *line = out; *line; ) {
        const char *end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line) : strlen(line);
        if (len > longest) longest = len;
        line = end ? end + 1 : line + strlen(line);
    }
    CHECK(longest > 60);
    CHECK(longest <= 100);
}

static void test_today_and_week_numbers(void) {
    RenderOptions plain = {0, 1, 0};
    char out[OUT_CAP];

    CHECK_INT(render(out, sizeof out, &plain, &TODAY, NULL, NULL, 100, 30), 1);
    CHECK(strstr(out, "Wk") != NULL);
    CHECK(strstr(out, "29") != NULL);
}

static void test_marks_and_legend(void) {
    RenderOptions color = {0, 0, 1};
    char out[OUT_CAP];
    EventList events, holidays;

    eventlist_init(&events);
    eventlist_init(&holidays);
    fixture_add_event(&events, 2026, 11, 30, "Team offsite");
    fixture_add_event(&holidays, 2026, 11, 26, "Thanksgiving");

    CHECK_INT(render(out, sizeof out, &color, &TODAY, &events, &holidays, 100, 30), 1);
    CHECK(strstr(out, "Thanksgiving") != NULL);
    CHECK(strstr(out, "Team offsite") != NULL);

    // Today is a red chip even before the layout has room for the circle.
    CHECK(strstr(out, ANSI_WHITE_ON_RED) != NULL);

    // The marker colours are separate from the day colour.
    CHECK(strstr(out, ANSI_CYAN) != NULL);
    CHECK(strstr(out, ANSI_YELLOW) != NULL);

    eventlist_free(&events);
    eventlist_free(&holidays);
}

static void test_legend_survives_a_missing_layer(void) {
    RenderOptions plain = {0, 0, 0};
    char out[OUT_CAP];
    EventList holidays;

    eventlist_init(&holidays);
    fixture_add_event(&holidays, 2026, 11, 26, "Thanksgiving");

    CHECK_INT(render(out, sizeof out, &plain, &TODAY, NULL, &holidays, 100, 30), 1);
    CHECK(strstr(out, "Thanksgiving") != NULL);

    eventlist_free(&holidays);
}

static void test_no_color_has_no_escape_codes(void) {
    RenderOptions plain = {0, 0, 0};
    char out[OUT_CAP];

    CHECK_INT(render(out, sizeof out, &plain, &TODAY, NULL, NULL, 100, 30), 1);
    CHECK(strchr(out, '\033') == NULL);
}

int main(void) {
    RUN_TEST(test_too_small_falls_back);
    RUN_TEST(test_uses_the_terminal_width);
    RUN_TEST(test_today_and_week_numbers);
    RUN_TEST(test_marks_and_legend);
    RUN_TEST(test_legend_survives_a_missing_layer);
    RUN_TEST(test_no_color_has_no_escape_codes);
    return test_report(__FILE__);
}
