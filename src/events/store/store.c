// realpath and fsync are POSIX, not C11. Needs to be defined before any include.
#define _POSIX_C_SOURCE 200809L

#include "events/store/store.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "core/file/readline.h"
#include "core/path/path.h"
#include "events/format/format.h"

enum {
    PERMISSION_BITS = 07777,
    TEMP_SUFFIX_CAP = 8     // room for ".tmp" and the terminating NUL
};

#define DEFAULT_FILE_NAME ".cal_events"
#define ENV_EVENTS_PATH   "CAL_EVENTS"

// The holiday store resolves its own file with the same rule, so the lookup
// itself lives in core/path and this is only the events naming.
int store_resolve_path(const char *explicit_path, char *buf, size_t cap) {
    return path_first_available(explicit_path, getenv(ENV_EVENTS_PATH),
                                getenv("HOME"), DEFAULT_FILE_NAME, buf, cap);
}

static void warn_line(FILE *warn, const char *path, int lineno, const char *reason) {
    if (warn) fprintf(warn, "%s:%d: %s, line skipped\n", path, lineno, reason);
}

StoreStatus store_load(const char *path, EventList *out, FILE *warn) {
    FILE *f = fopen(path, "r");
    if (!f) return (errno == ENOENT) ? STORE_NOT_FOUND : STORE_ERROR;

    char buf[FORMAT_LINE_CAP];
    int lineno = 0;

    LineStatus line_status;
    while ((line_status = file_read_line(f, buf, sizeof buf)) != LINE_EOF) {
        lineno++;

        if (line_status == LINE_TOO_LONG) {
            warn_line(warn, path, lineno, "line too long");
            continue;
        }

        Event event;
        FormatStatus status = format_parse_line(buf, &event);

        if (status == FORMAT_SKIP) continue;
        if (status != FORMAT_OK) {
            warn_line(warn, path, lineno, format_status_message(status));
            continue;
        }

        event.source_line = lineno;
        if (eventlist_add(out, &event) != 0) {
            fclose(f);
            return STORE_ERROR;
        }
    }

    int failed = ferror(f);
    fclose(f);
    return failed ? STORE_ERROR : STORE_OK;
}

StoreStatus store_append(const char *path, const Event *event) {
    char line[FORMAT_LINE_CAP];
    if (format_line(event, line, sizeof line) < 0) return STORE_ERROR;

    // "a+" creates the file if missing and lets us peek at the last byte
    // while every write still goes to the end.
    FILE *f = fopen(path, "a+");
    if (!f) return STORE_ERROR;

    // A hand-edited file may not end with a newline. Without this check our
    // line would be glued onto the last existing event and both would break.
    if (fseek(f, -1L, SEEK_END) == 0) {
        int last = fgetc(f);
        // C requires a seek between reading and writing on the same stream.
        fseek(f, 0L, SEEK_END);
        if (last != '\n' && last != EOF) fputc('\n', f);
    }

    if (fprintf(f, "%s\n", line) < 0) {
        fclose(f);
        return STORE_ERROR;
    }
    return fclose(f) == 0 ? STORE_OK : STORE_ERROR;
}

// Copies the file to a temp file next to it, leaving out every wanted line,
// then swaps the temp file in with rename(). rename is atomic within one
// filesystem, so a crash at any point leaves either the old file or the new
// one, never a half-written mix. A bad line number aborts before the rename,
// so a typo in the second of three numbers cannot leave a partial removal.
// This assumes one user at a time: two runs removing at the same moment would
// share the same temp name.
static RemoveStatus remove_lines(const char *target, const int *lines, int count,
                                 EventList *removed, int *bad_line) {
    FILE *in = fopen(target, "r");
    if (!in) return REMOVE_ERROR;

    // One flag per requested line. A number can be repeated on the command
    // line; marking all matching entries lets the final check still pass.
    int *found = calloc((size_t)count, sizeof *found);
    if (!found) {
        fclose(in);
        return REMOVE_ERROR;
    }

    char temp_path[STORE_PATH_CAP + TEMP_SUFFIX_CAP];
    if (snprintf(temp_path, sizeof temp_path, "%s.tmp", target) >= (int)sizeof temp_path) {
        free(found);
        fclose(in);
        return REMOVE_ERROR;
    }

    FILE *out = fopen(temp_path, "w");
    if (!out) {
        free(found);
        fclose(in);
        return REMOVE_ERROR;
    }

    // A new file gets default permissions. Copy the original's so a 0600
    // events file does not quietly become world readable.
    struct stat original;
    if (stat(target, &original) == 0) chmod(temp_path, original.st_mode & PERMISSION_BITS);

    char buf[FORMAT_LINE_CAP];
    int lineno = 0;
    int at_line_start = 1;
    int skipping = 0;
    int write_failed = 0;
    int memory_failed = 0;
    int invalid = 0;
    int invalid_line = 0;

    while (fgets(buf, sizeof buf, in)) {
        size_t len = strlen(buf);

        // fgets can hand back a line in several pieces. Only the first piece
        // starts a new line, and only a piece ending in a newline ends it.
        if (at_line_start) {
            lineno++;

            int wanted = 0;
            for (int i = 0; i < count; i++) {
                if (lines[i] == lineno) wanted = 1;
            }

            if (wanted) {
                int whole = (len < sizeof buf - 1) || buf[len - 1] == '\n';
                Event event;

                // An overlong line is never a valid event, so refusing here
                // also refuses to guess which part was meant.
                if (!whole || format_parse_line(buf, &event) != FORMAT_OK) {
                    invalid = 1;
                    invalid_line = lineno;
                    break;
                }

                event.source_line = lineno;
                if (removed && eventlist_add(removed, &event) != 0) {
                    memory_failed = 1;
                    break;
                }

                for (int i = 0; i < count; i++) {
                    if (lines[i] == lineno) found[i] = 1;
                }
                skipping = 1;
            }
        }

        at_line_start = (len > 0 && buf[len - 1] == '\n');

        if (!skipping && fputs(buf, out) == EOF) write_failed = 1;
        if (at_line_start) skipping = 0;
    }

    int read_failed = ferror(in);
    fclose(in);

    if (invalid || memory_failed) {
        fclose(out);
        remove(temp_path);
        free(found);
        if (invalid && bad_line) *bad_line = invalid_line;
        return invalid ? REMOVE_NO_SUCH_EVENT : REMOVE_ERROR;
    }

    // A number past the end of the file was never seen. Treat it exactly like
    // a line that exists but is not an event, so the caller has one message.
    for (int i = 0; i < count; i++) {
        if (!found[i]) {
            fclose(out);
            remove(temp_path);
            free(found);
            if (bad_line) *bad_line = lines[i];
            return REMOVE_NO_SUCH_EVENT;
        }
    }

    // ferror catches a write that failed earlier: once the buffer has been
    // flushed and failed, a later fflush finds nothing left to write and
    // reports success. fsync before the rename: without it, a power cut right
    // after the swap can leave an empty file on some filesystems.
    if (fflush(out) != 0 || ferror(out) || fsync(fileno(out)) != 0) write_failed = 1;
    if (fclose(out) != 0) write_failed = 1;

    free(found);

    if (read_failed || write_failed) {
        remove(temp_path);
        return REMOVE_ERROR;
    }
    if (rename(temp_path, target) != 0) {
        remove(temp_path);
        return REMOVE_ERROR;
    }
    return REMOVE_OK;
}

RemoveStatus store_remove_many(const char *path, const int *lines, int count,
                               EventList *removed, int *bad_line) {
    if (removed) eventlist_init(removed);
    if (bad_line) *bad_line = 0;
    if (count <= 0) return REMOVE_ERROR;

    // Resolve symlinks first. Plenty of people keep ~/.cal_events as a symlink
    // into a dotfiles repo, and renaming a temp file over the link itself
    // would silently replace the link with a regular file.
    char *target = realpath(path, NULL);
    if (!target) return (errno == ENOENT) ? REMOVE_FILE_NOT_FOUND : REMOVE_ERROR;

    RemoveStatus status = remove_lines(target, lines, count, removed, bad_line);
    free(target);

    // A failed run must not leave the caller with half of the removed events.
    if (status != REMOVE_OK && removed) {
        eventlist_free(removed);
        eventlist_init(removed);
    }
    return status;
}

RemoveStatus store_remove(const char *path, int line, Event *removed) {
    EventList list;
    RemoveStatus status = store_remove_many(path, &line, 1, &list, NULL);

    if (status == REMOVE_OK && removed && list.count > 0) *removed = list.items[0];

    eventlist_free(&list);
    return status;
}
