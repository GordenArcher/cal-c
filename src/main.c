#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cli/commands/add/add.h"
#include "cli/commands/list/list.h"
#include "cli/commands/remove/remove.h"
#include "cli/args/args.h"
#include "cli/usage/usage.h"
#include "core/clock/clock.h"
#include "core/term/size.h"
#include "events/model/event.h"
#include "events/store/store.h"
#include "holidays/store/store.h"
#include "render/view/view.h"
#include "render/wide/month/month.h"
#include "tui/app/app.h"

typedef int (*CommandFn)(const char *prog, int argc, char *argv[], FILE *out, FILE *err);

// Adding a subcommand is one line here plus its own module under cli/commands.
static const struct {
    const char *name;
    CommandFn run;
} COMMANDS[] = {
    {"add", add_run},
    {"list", list_run},
    {"remove", remove_run},
};

// Returns 0 only when the run should stop with an error.
static int load_events(const Config *cfg, EventList *events) {
    if (!cfg->use_events) return 1;

    char path[STORE_PATH_CAP];
    if (!store_resolve_path(cfg->events_path, path, sizeof path)) return 1;

    switch (store_load(path, events, stderr)) {
    case STORE_OK:
        return 1;
    case STORE_NOT_FOUND:
        // A missing default file just means "no events yet". A missing file
        // the user named on the command line is a mistake worth reporting.
        if (cfg->events_path) {
            fprintf(stderr, "Cannot open events file: %s\n", path);
            return 0;
        }
        return 1;
    case STORE_ERROR:
        // Keep showing the calendar, but never hide that events were lost.
        fprintf(stderr, "Could not read events file: %s\n", path);
        return 1;
    }
    return 1;
}

// Same contract as load_events: returns 0 only when the run should stop.
static int load_holidays(const Config *cfg, EventList *holidays) {
    if (!cfg->use_holidays) return 1;

    char path[HOLIDAYS_PATH_CAP];
    if (!holidays_resolve_path(cfg->holidays_path, path, sizeof path)) return 1;

    switch (holidays_load(path, cfg->year, holidays, stderr)) {
    case HOLIDAYS_OK:
        return 1;
    case HOLIDAYS_NOT_FOUND:
        // A missing default holidays file just means none are installed. A
        // missing file the user named is a mistake worth reporting.
        if (cfg->holidays_path) {
            fprintf(stderr, "Cannot open holidays file: %s\n", path);
            return 0;
        }
        return 1;
    case HOLIDAYS_ERROR:
        // Holidays are context around the calendar, not the calendar itself,
        // so a broken file warns and the grid still prints.
        fprintf(stderr, "Could not read holidays file: %s\n", path);
        return 1;
    }
    return 1;
}

// Wiring only: decide which command runs, hand it its inputs, own all the
// printing to stdout and stderr. Logic belongs in the domain folders.
int main(int argc, char *argv[]) {
    // A first argument that names a command hands the rest of the line to it.
    if (argc >= 2) {
        for (size_t i = 0; i < sizeof COMMANDS / sizeof COMMANDS[0]; i++) {
            if (strcmp(argv[1], COMMANDS[i].name) == 0) {
                return COMMANDS[i].run(argv[0], argc - 2, argv + 2, stdout, stderr);
            }
        }
    }

    Today today = clock_today();
    Config cfg;

    switch (args_parse(argc, argv, &today, &cfg)) {
    case ARGS_HELP:
        usage_print(argv[0], stdout);
        return EXIT_SUCCESS;
    case ARGS_ERROR:
        if (cfg.error[0] != '\0') fprintf(stderr, "%s\n", cfg.error);
        if (cfg.show_usage) usage_print(argv[0], stderr);
        return EXIT_FAILURE;
    case ARGS_OK:
        break;
    }

    // The interactive browser owns the screen and loads its own data, so it
    // has to run before the normal view's load and print path.
    if (cfg.interactive) {
        TuiOptions options;
        options.start_year = cfg.year;
        options.start_month = cfg.month;
        options.today_valid = today.valid;
        options.today_year = today.year;
        options.today_month = today.month;
        options.today_day = today.day;
        options.events_path = cfg.events_path;
        options.holidays_path = cfg.holidays_path;
        options.use_events = cfg.use_events;
        options.use_holidays = cfg.use_holidays;
        options.monday_first = cfg.render.monday_first;
        options.show_weeks = cfg.render.show_weeks;
        options.use_color = cfg.render.use_color;
        return tui_run(&options);
    }

    EventList events;
    eventlist_init(&events);
    EventList holidays;
    eventlist_init(&holidays);

    if (!load_events(&cfg, &events) || !load_holidays(&cfg, &holidays)) {
        eventlist_free(&events);
        eventlist_free(&holidays);
        return EXIT_FAILURE;
    }

    // Piped output keeps the compact 20-column renderer: there is no terminal
    // width to read, and scripts that parse the output deserve a stable shape.
    // A real terminal gets the wide month, with the compact one as the
    // fallback when the window is too small for the grid.
    TermSize term;
    int have_term = term_size(&term);
    // Leave the last line empty in the wide month. Filling it puts the shell
    // prompt on the next line, which scrolls the title off the top on a
    // terminal whose height exactly matches the block.
    int draw_rows = (have_term && term.rows > 1) ? term.rows - 1 : term.rows;

    if (cfg.view == VIEW_YEAR) {
        if (have_term) {
            view_print_year_cols(stdout, cfg.year, &cfg.render, &today, &events, &holidays,
                                 view_year_columns(term.cols, &cfg.render), term.cols);
        } else {
            view_print_year(stdout, cfg.year, &cfg.render, &today, &events, &holidays);
        }
    } else if (have_term && wide_month_print(stdout, cfg.year, cfg.month, &cfg.render, &today,
                                             &events, &holidays, term.cols, draw_rows)) {
        // The wide renderer already wrote the month; nothing else to do.
    } else {
        view_print_month(stdout, cfg.year, cfg.month, &cfg.render, &today, &events, &holidays);
    }

    eventlist_free(&events);
    eventlist_free(&holidays);
    return EXIT_SUCCESS;
}