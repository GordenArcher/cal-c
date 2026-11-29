#include "cli/commands/remove/remove.h"

#include <stdlib.h>

#include "cli/commands/target/target.h"
#include "cli/parse/parse.h"
#include "events/format/format.h"
#include "events/model/event.h"
#include "events/store/store.h"

static void print_remove_usage(const char *prog, FILE *to) {
    fprintf(to,
        "Usage: %s remove [-e FILE] LINE...\n"
        "\n"
        "  LINE  one or more numbers shown by '%s list'\n",
        prog, prog);
}

int remove_run(const char *prog, int argc, char *argv[], FILE *out, FILE *err) {
    const char *explicit_path;
    int next;

    if (!target_parse(argc, argv, &explicit_path, &next, err) || argc - next < 1) {
        print_remove_usage(prog, err);
        return EXIT_FAILURE;
    }

    int count = argc - next;
    int *lines = malloc((size_t)count * sizeof *lines);
    if (!lines) {
        fprintf(err, "Out of memory\n");
        return EXIT_FAILURE;
    }

    for (int i = 0; i < count; i++) {
        if (!parse_line_number(argv[next + i], &lines[i])) {
            fprintf(err, "Invalid line number: %s\n", argv[next + i]);
            print_remove_usage(prog, err);
            free(lines);
            return EXIT_FAILURE;
        }
    }

    char path[STORE_PATH_CAP];
    if (!target_resolve(explicit_path, path, sizeof path, err)) {
        free(lines);
        return EXIT_FAILURE;
    }

    EventList removed;
    int bad_line = 0;
    RemoveStatus status = store_remove_many(path, lines, count, &removed, &bad_line);
    free(lines);

    switch (status) {
    case REMOVE_OK:
        for (size_t i = 0; i < removed.count; i++) {
            char text[FORMAT_LINE_CAP];
            format_line(&removed.items[i], text, sizeof text);
            fprintf(out, "Removed from %s: %s\n", path, text);
        }

        // Numbers are file lines, so everything below a removed one moved up.
        // Saying so is cheaper than someone deleting the wrong event because
        // they trusted an old listing.
        if (removed.count == 1) {
            fprintf(out, "Line numbers below it have moved up, run '%s list' to see them again.\n", prog);
        } else {
            fprintf(out, "Line numbers below the removed events have moved up, run '%s list' to see them again.\n", prog);
        }

        eventlist_free(&removed);
        return EXIT_SUCCESS;
    case REMOVE_NO_SUCH_EVENT:
        fprintf(err, "Line %d of %s is not an event (run '%s list' to see the numbers)\n",
                bad_line, path, prog);
        fprintf(err, "Nothing was changed.\n");
        eventlist_free(&removed);
        return EXIT_FAILURE;
    case REMOVE_FILE_NOT_FOUND:
        eventlist_free(&removed);
        fprintf(err, "Cannot open events file: %s\n", path);
        return EXIT_FAILURE;
    case REMOVE_ERROR:
        eventlist_free(&removed);
        fprintf(err, "Could not update %s\n", path);
        return EXIT_FAILURE;
    }
    return EXIT_FAILURE;
}
