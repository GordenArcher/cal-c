# mycal

[![CI](https://github.com/GordenArcher/cal-c/actions/workflows/ci.yml/badge.svg)](https://github.com/GordenArcher/cal-c/actions/workflows/ci.yml)

A rich terminal calendar written in C. Show a month or a whole year, highlight today, keep your own events and a shared holidays layer, and display ISO week numbers. Browse everything with the arrow keys in the interactive mode. Needs a C compiler, a POSIX system and ncurses.

![mycal showing November 2026, with today circled in red](assets/mycal.png)

The terminal-sized month fills the window; piped output keeps the compact shape, described under [Screen size](#screen-size).

## Features

- Month view and year view that fill the terminal width; the year uses 3, 4 or 6 months per row
- Today is highlighted, weekends are colored
- **Events**: days with events are underlined and listed under the month
- `mycal add 12-25 Christmas` to add an event without opening a file
- `mycal list` shows events by number, `mycal remove 2` deletes one safely
- `mycal list 11 2026` filters a listing, `mycal remove 2 5` deletes several safely
- **Holidays**: a read-only layer from `~/.cal_holidays`, bold in the grid, with fixed dates and movable rules (Easter, nth and last weekday)
- **Interactive mode**: `mycal -i` browses months and years with the arrow keys, filling the terminal with events and holidays inline
- **Terminal sized**: plain month and year views widen to the window too; piped output keeps the compact layout
- ISO 8601 week numbers, including year-boundary weeks
- Sunday-first or Monday-first layout
- Month names accepted as input (`oct`, `october`)
- Colors turn off automatically when piped, or with `-n` / `NO_COLOR`
- Hand-rolled date math, works for any year from 1 to 9999

## Build

Requires `gcc` or `clang`, `make`, and the wide-character ncurses development headers. On Debian and Ubuntu: `sudo apt-get install libncurses-dev`. On macOS the system ncurses ships with the Xcode command line tools. The plain views do not use ncurses, but the binary links it for `-i`.

```bash
make          # builds build/mycal
make test     # builds and runs the test suite
```

## Usage

```bash
mycal [options] [[month] year]
mycal -i [[month] year]
mycal add [-e FILE] DATE LABEL...
mycal list [-e FILE] [[month] year]
mycal remove [-e FILE] LINE...
```

| Command            | Result                                |
| ------------------ | ------------------------------------- |
| `mycal`              | Current month                         |
| `mycal 10 2026`      | October 2026                          |
| `mycal oct 2026`     | October 2026 (month names work)       |
| `mycal 10`           | October of the current year           |
| `mycal 2026`         | The whole year                        |
| `mycal -m 10 2026`   | October 2026, Monday first            |
| `mycal -w 2026`      | Whole year with ISO week numbers      |
| `mycal -mw 2026`     | Monday first plus week numbers        |
| `mycal -i 10 2026`   | Interactive browser, starting there   |
| `mycal list 11 2026` | Events in November 2026               |
| `mycal list 2026`    | Events in 2026, including yearly ones |
| `mycal remove 2 5`   | Remove two events by line number      |

### Options

| Flag                  | Description                                        |
| --------------------- | -------------------------------------------------- |
| `-m`                  | Monday as the first day of the week                |
| `-w`                  | Show ISO week numbers                              |
| `-n`, `--no-color`    | Disable colors (also honours the `NO_COLOR` env)   |
| `-i`, `--interactive` | Browse months with the arrow keys                  |
| `-e`, `--events FILE` | Read events from FILE                              |
| `--no-events`         | Do not load any events                             |
| `-H`, `--holidays FILE` | Read holidays from FILE                          |
| `--no-holidays`       | Do not load any holidays                           |
| `-h`, `--help`        | Show help                                          |

Short flags can be combined, so `-mw` is the same as `-m -w`.

### Screen size

When stdout is a terminal, the month view fills the window: day cells widen, event days carry a cyan `●`, holidays a gold `★`, and today is a red circle. Piped output keeps the fixed 20-column block, so scripts and diffs see the same bytes every time. The year view uses 3, 4 or 6 months per row depending on the width.

### Single argument rule

One argument is ambiguous, so it is resolved like this: if it parses as a month (1 to 12, or a name of 3+ letters) it is a month of the current year, otherwise it is treated as a year. That means `mycal 10` is October and `mycal 2026` is the whole year. Years 1 to 12 need the two-argument form, for example `mycal 1 5`.

## Events

Events live in a plain text file, one per line:

```
# my events
2026-10-15|Team offsite       <- one specific day
12-25|Christmas               <- every year
02-29|Leap day                <- every year, only appears in leap years
```

- Blank lines and lines starting with `#` are ignored.
- The label may contain anything except line breaks, including `|`.
- A line that cannot be read is skipped with a warning (`file:LINE: reason`), it never hides the rest of the file.

**Which file is used**, first match wins:

1. `-e FILE` on the command line
2. the `CAL_EVENTS` environment variable
3. `~/.cal_events`

A missing default file just means "no events yet". A missing file you named with `-e` is an error.

**What you see:** in the compact view, event days are underlined and listed under the grid. In the terminal-sized view they carry a cyan dot instead. The year view only styles the day number, because twelve legends would bury the calendar. Styles stack, so an event on today or on a weekend keeps its highlight.

**Adding events:**

```bash
mycal add 12-25 Christmas              # every year
mycal add 2026-10-15 Team offsite      # one day, quotes are optional
mycal add -e work.txt 2026-10-20 Sprint review
```

The label is joined with single spaces and trimmed. Invalid dates, empty labels, labels with line breaks and labels over 127 characters are refused before anything is written.

**Listing and removing:**

```bash
mycal list              # every event in the file
mycal list 11 2026      # only November 2026
mycal list 2026         # the whole year
mycal list nov          # November of this year
```

```
   2  2026-12-25   Christmas
   4  every 12-31  New Year's Eve
   6  2026-10-15   Team offsite
```

```bash
mycal remove 4
```

The number is the **line in the file**, not a position in the list. That is why the gaps above are fine: line 3 is a blank line and line 5 is a comment or a typo. It is the same number the loader prints in a warning (`file:5: ...`) and the one your editor shows, so there is only one numbering to learn.

A yearly event (`MM-DD`) matches every year in a filter, while a dated one only matches its own year. If nothing matches, `list` says so and exits successfully.

Because they are file lines, the numbers below a removed event move up by one. `remove` says so, and `list` shows the new numbers.

You can remove several events in one run:

```bash
mycal remove 2 5 7
```

They are removed in file order, duplicate numbers are ignored after the first, and the file is updated in one atomic pass. If any number is not a real event, nothing is written at all, so a typo in the second of three numbers cannot leave a partial removal.

Removing is careful with your file:

- Every number must point at a real event. A comment, a blank line, a typo or a number past the end refuses the whole run and changes nothing.
- Every other byte stays exactly as it was: your comments, your typos, Windows line endings, a missing final newline.
- The new file is written next to the old one and swapped in with a rename, so a crash or a full disk leaves your original untouched.
- A symlinked events file stays a symlink, and file permissions are kept.

## Holidays

Holidays are a read-only layer on top of events. They live in their own file and never appear in `mycal list` or `mycal remove`, so a shared holiday calendar cannot be edited by accident.

```
# shared holidays
12-25|Christmas
easter|Easter
easter+1|Easter Monday
4th-thu-11|Thanksgiving       <- 4th Thursday of November
last-mon-5|Memorial Day       <- last Monday of May
2027-03-15|Company day        <- one year only
```

The date may be:

| Form | Meaning |
| ---- | ------- |
| `YYYY-MM-DD` | one specific day |
| `MM-DD` | every year, `02-29` only in leap years |
| `easter` | Easter Sunday |
| `easter+N`, `easter-N` | N days after or before Easter, up to 100 |
| `1st-mon-1` to `5th-mon-1` | the nth weekday of a month |
| `last-mon-5` | the last weekday of a month |

Weekday names are `sun` to `sat`, or spelled out, in any case. A rule with no day in the requested year is skipped quietly: a 5th Monday that February does not have, a `02-29` in a common year, or an offset that lands outside the year.

**Which file is used**, first match wins:

1. `-H FILE` on the command line
2. the `CAL_HOLIDAYS` environment variable
3. `~/.cal_holidays`

A missing default file means no holidays. A missing file you named with `-H` is an error. `--no-holidays` skips the layer for one run.

**What you see:** in the compact view holiday days are bold and event days underlined; a day with both gets both. In the terminal-sized view they become a gold `★` and a cyan `●` under the day. Bold was picked for the compact view because it stacks with today's reverse video and the red weekends, so a holiday on either one never loses its highlight. Legends use the same markers and put holidays before events on a shared day.

## Interactive mode

```bash
mycal -i              # start on the current month
mycal -i 10 2026      # start on October 2026
```

The browser uses the same events and holidays files as the plain views, and `-e`, `-H`, `--no-events`, `--no-holidays`, `-m`, `-w` and `-n` all still apply. Changing the year reloads the holiday rules, because Easter and the weekday rules resolve against that year.

The month fills the window instead of sitting in a fixed 20-column block. Cells widen with the terminal, week rows gain breathing room, and the block centers as the window grows. Event days carry a cyan `●` under the number, holidays a gold `★`; the legend uses the same two markers.

Today gets the most room. On a layout with breathing space it is a three-row block circle: a red arc above, a red band with the white date, and a red arc below. A terminal cell is about twice as tall as it is wide, so six columns by three rows reads as round. Compact layouts fall back to a one-row red capsule with rounded ends. Without color it falls back to reverse video with parentheses.

| Key | Action |
| --- | ------ |
| `Left` / `Right`, `h` / `l` | Previous / next month |
| `Up` / `Down`, `k` / `j` | Previous / next year |
| `PgUp` / `PgDn` | Previous / next year |
| `t`, `Home` | Jump to today |
| `m` | Toggle Monday first |
| `w` | Toggle ISO week numbers |
| `?` | Show this key map |
| `q`, `Esc`, `Ctrl-C` | Quit |

The footer holds the key hints and any file error; errors go there instead of tearing down the screen. Below 32x20, or 35x20 with week numbers, a message shows the size it needs instead of a cut-off calendar.

## Exit codes

| Code | Meaning                                                      |
| ---- | ------------------------------------------------------------ |
| 0    | Success                                                      |
| 1    | Invalid input, unreadable named events or holidays file, or clock error |

## Install

```bash
sudo make install          # installs to /usr/local/bin/mycal
sudo make uninstall
make install PREFIX=$HOME/.local   # no sudo, per-user install
```

The program is called `mycal` on purpose: Linux and macOS already ship a `mycal` in `/usr/bin`, and a program with the same name either shadows it or loses to it depending on `PATH`. To use another name, run `make install BIN_NAME=whatever`.

The events file keeps its original names (`~/.cal_events`, `CAL_EVENTS`). They describe your data, not the program, so renaming the binary never orphans events you already saved.

## Testing

```bash
make test
```

```
ok    tests/render/test_month.c (425 checks)
ok    tests/render/wide/test_month.c (18 checks)
ok    tests/render/test_view.c (52 checks)
ok    tests/tui/test_state.c (54 checks)
ok    tests/holidays/test_rules.c (74 checks)
ok    tests/cli/commands/test_list.c (45 checks)
ok    tests/cli/commands/test_remove.c (89 checks)
ok    tests/events/test_store.c (161 checks)
...
ok    tests/smoke/smoke.sh (54 checks)
```

Every `tests/**/test_*.c` is its own program with its own `main()`, linked against the whole program except `main.c`. There is no framework, only a few small headers in `tests/support/` (assertion macros, test data builders, and a helper that runs a subcommand and captures what it printed). All of them run even when one fails, and `make test` exits non-zero if any did.

What is covered:

- **Calendar math**: known dates checked against Python, and a walk over every single day from 0001-01-01 to 9999-12-31 checking weekday, day-of-year and ISO week stay consistent between neighbours.
- **Events**: parsing and formatting edge cases, reading, appending and removing in real files (missing trailing newline, overlong lines, CRLF, bad lines, symlinks, permissions, a failing write), single and multiple removal, path resolution.
- **Holidays**: rule parsing against known Easter dates, offsets, nth and last weekday, bad rules, rules that do not land in the requested year, loading with warnings, and path resolution.
- **Rendering**: output captured from `view_*` into a temp file, constant line widths (the year view depends on it), underline and bold rules, today and weekend stacking, the holiday marker in the legend, and the wide month (terminal width, marks, today chip, legend).
- **Year layout**: the 3, 4 and 6 column counts, and a four-column year still printing all twelve months.
- **Command line**: flag parsing, the shared month/year target rule, list filters, every error message, and the `add`, `list` and `remove` commands working together, including a group removal that must refuse atomically when one number is bad.
- **Interactive**: the key map, layout geometry (cell growth, week stride, centering, minimum size), month and year wrapping, clamping at 1 and 9999, the today jump, layout toggles, holiday reloading per year, and startup errors for named files. The curses drawing itself is checked by hand, since it needs a terminal.
- **End to end**: `tests/smoke/smoke.sh` runs the real binary through add, list, view, remove and holidays, since `main.c` is the one file the unit tests cannot link against. It runs under the sanitizers too.

To catch memory bugs, run the same suite under the AddressSanitizer and UndefinedBehaviorSanitizer:

```bash
make sanitize
```

It builds into `build/sanitize/`, separate from the normal build, so the two never get mixed. (Mixing them is what causes a pile of `undefined symbol ___asan_*` link errors.) Leak detection is not available on every platform, for example Apple Silicon Macs, but invalid memory access and undefined behavior are still caught.

GitHub Actions runs `make test` and `make sanitize` on Ubuntu and macOS for every push and pull request (`.github/workflows/ci.yml`).

## Project structure

```
cal-c/
├── .github/
│   └── workflows/
│       └── ci.yml              # build, test and sanitizers on Ubuntu and macOS
├── src/
│   ├── main.c                  # wiring only: dispatch the command, own all printing
│   ├── core/                   # no terminal code, depends on nothing above it
│   │   ├── calendar/
│   │   │   ├── calendar.h      # constants, names, date math, ISO week
│   │   │   └── calendar.c
│   │   ├── clock/
│   │   │   ├── clock.h         # today's date from the system clock
│   │   │   └── clock.c
│   │   ├── file/
│   │   │   ├── readline.h      # one logical line, overlong tails discarded
│   │   │   └── readline.c
│   │   └── path/
│   │       ├── path.h          # explicit -> env -> ~/name, pure string work
│   │       └── path.c
│   ├── events/                 # the events feature (depends on core)
│   │   ├── model/
│   │   │   ├── event.h         # Event, EventList, "does it occur on this day"
│   │   │   └── event.c
│   │   ├── format/
│   │   │   ├── format.h        # text <-> Event, pure, no I/O
│   │   │   └── format.c
│   │   └── store/
│   │       ├── store.h         # load, append, remove, find the events file
│   │       └── store.c
│   ├── holidays/               # read-only layer (depends on events)
│   │   ├── rules/
│   │   │   ├── rules.h         # fixed dates, Easter offsets, nth/last weekday
│   │   │   └── rules.c
│   │   └── store/
│   │       ├── store.h         # expand a holiday file into concrete dates
│   │       └── store.c
│   ├── render/                 # everything that draws (depends on core, events, holidays)
│   │   ├── style/
│   │   │   ├── options.h       # RenderOptions
│   │   │   ├── style.h         # ANSI codes, gated on color on/off
│   │   │   └── style.c
│   │   ├── line/
│   │   │   ├── line.h          # fixed-width line buffer
│   │   │   └── line.c
│   │   ├── layout/
│   │   │   ├── layout.h        # cell width, week stride, centering
│   │   │   └── layout.c
│   │   ├── wide/
│   │   │   └── month/
│   │   │       ├── month.h     # terminal-sized ANSI month
│   │   │       └── month.c
│   │   ├── month/
│   │   │   ├── month.h         # renders one month block
│   │   │   └── month.c
│   │   └── view/
│   │       ├── view.h          # month view (with legend) and year view
│   │       └── view.c
│   ├── tui/                    # interactive front end (depends on render, holidays, events)
│   │   ├── app/
│   │   │   ├── app.h           # run loop and frame composition
│   │   │   └── app.c
│   │   ├── state/
│   │   │   ├── state.h         # visible month, loaded data, navigation
│   │   │   └── state.c
│   │   ├── screen/
│   │   │   ├── screen.h        # ncurses lifecycle and colour pairs
│   │   │   └── screen.c
│   │   ├── month/
│   │   │   ├── month.h         # wide grid, dot/star marks, today chip
│   │   │   └── month.c
│   │   ├── keys/
│   │   │   ├── keys.h          # key code to action, pure
│   │   │   └── keys.c
│   │   └── help/
│   │       ├── help.h          # modal key map
│   │       └── help.c
│   └── cli/                    # command line (depends on render, holidays, events)
│       ├── args/
│       │   ├── args.h          # flags and positional args into a Config
│       │   └── args.c
│       ├── parse/
│       │   ├── parse.h         # month, year and line number parsing
│       │   └── parse.c
│       ├── usage/
│       │   ├── usage.h         # help text
│       │   └── usage.c
│       └── commands/           # one folder per subcommand
│           ├── add/
│           │   ├── add.h       # mycal add
│           │   └── add.c
│           ├── list/
│           │   ├── list.h      # mycal list
│           │   └── list.c
│           ├── remove/
│           │   ├── remove.h    # mycal remove
│           │   └── remove.c
│           └── target/
│               ├── target.h    # the shared "which events file" rule
│               └── target.c
├── tests/
│   ├── support/
│   │   ├── test.h              # assertion macros and temp file helpers
│   │   ├── fixtures.h          # shared test data builders
│   │   └── command.h           # run a subcommand and capture what it printed
│   ├── core/
│   │   ├── test_calendar.c
│   │   ├── test_path.c
│   │   └── test_readline.c
│   ├── events/
│   │   ├── test_event.c
│   │   ├── test_format.c
│   │   └── test_store.c
│   ├── holidays/
│   │   ├── test_rules.c
│   │   └── test_store.c
│   ├── render/
│   │   ├── test_layout.c
│   │   ├── test_month.c
│   │   ├── test_view.c
│   │   └── wide/
│   │       └── test_month.c
│   ├── tui/
│   │   ├── test_keys.c
│   │   └── test_state.c
│   ├── cli/
│   │   ├── test_parse.c
│   │   ├── test_args.c
│   │   └── commands/
│   │       ├── test_add.c
│   │       ├── test_list.c
│   │       └── test_remove.c
│   └── smoke/
│       └── smoke.sh            # the real binary, end to end
├── assets/
│   └── mycal.png               # README screenshot
├── LICENSE
├── Makefile                    # build, run, test, sanitize, install, clean
├── README.md
└── .gitignore
```

`build/` is created by `make` and is git-ignored.

### Rules

- **Dependencies point one way:** `main` -> `cli` -> `render` -> `holidays` -> `events` -> `core`, with `main` -> `tui` -> `render` for the interactive front end. `core` never includes anything above it, so the date math, path lookup and line reader can be tested or reused without dragging in terminal code or the features. If you catch yourself including upward, the code is in the wrong folder.
- **Only `main.c` touches stdout and stderr** (plus the modules that take a `FILE *`). Argument parsing returns its error message instead of printing it, and the views and the `add`, `list` and `remove` commands write to a `FILE *` they are given, which is what makes them testable. The interactive front end is the one exception: it owns the terminal through ncurses, and a startup failure is printed before curses starts.
- **At most 3 files per folder.** When a folder is full, the new module gets its own subfolder.
- **Includes are written from the `src` root** (`#include "core/calendar/calendar.h"`), never with `../`.

### Adding a file

Drop a `.c` file anywhere under `src/` and `make` picks it up at any depth. A new `tests/<domain>/test_<name>.c` is picked up the same way. A new subcommand is a folder under `src/cli/commands/` plus one line in the table in `main.c`.

## How it works

- **Day of week**: Sakamoto's algorithm, chosen over Zeller because it has no negative-modulo edge cases.
- **ISO week**: computed from day-of-year and ISO weekday, with explicit handling for days that belong to the previous or next year's week.
- **No `mktime`**: it depends on `time_t` limits and the local timezone, so years far from 1970 behave badly. Pure arithmetic does not.
- **Year view alignment**: every compact month line is padded to a constant visible width, so 3, 4 or 6 months can be printed side by side even though the lines contain invisible ANSI color codes. A test guards this for every month and layout.
- **One grid, two front ends**: `render/layout` owns the cell width, week stride and centering. The curses month and the terminal-sized ANSI month both use it, so they cannot drift apart. Piped output deliberately keeps the old 20-column renderer, because a pipe has no width and scripts expect a stable shape.
- **Terminal circles**: a character cell is roughly twice as tall as it is wide, so a six-column, three-row block reads as round. Today uses that shape when the layout has a free row above the week, and a one-row capsule when it does not.
- **Safe appends**: `mycal add` checks whether the file ends with a newline first, so a hand-edited file never gets two events glued onto one line.
- **Safe removal**: `mycal remove` copies the file without the chosen lines into a temp file next to it, syncs it to disk and renames it over the original. A rename is atomic, so you get the old file or the new one, never half of each. With several numbers, every one is checked first and a bad one discards the temp file, so a typo cannot leave a partial removal. The path is resolved first, so a symlinked events file is updated in place and stays a symlink.
- **Holiday rules**: resolved at load time into concrete dates, so the renderer never sees a rule. Easter uses the anonymous Gregorian computus; an offset walks one day at a time under a small cap; the nth weekday comes from the first weekday of the month and the last from the last day. A rule that lands outside the requested year is skipped rather than relabelled.
- **Bold holidays**: holidays are bold and events underlined because both attributes stack. A color for holidays would be painted over by the red weekend or the reverse today style, hiding the one thing the color was meant to show.
- **Curses instead of ANSI**: the interactive view shares the date math and the event and holiday lists, but draws cells with ncurses attributes. That is why `tui/month` exists instead of reusing the ANSI line builder: curses wants attributes per cell, not preformatted strings full of escape codes. `render/layout` owns the width and height arithmetic, so both front ends share the same cells, week spacing and minimum size, and the geometry is tested without a terminal.
- **Round today**: a cell is roughly twice as tall as it is wide, so a circle needs about two columns per row. Today uses a six-column, three-row block shape when the week has a free row above it, and a one-row capsule otherwise. The white date sits in the middle red band.
- **Holidays per year**: events are loaded once because a yearly event is valid for every year on screen. Holiday rules are expanded for the visible year, so moving into a new year reloads them and a `2026-12-31` holiday does not follow you into 2027.

## Roadmap

- [x] Events file with marked days and a legend
- [x] `mycal add`
- [x] Test suite
- [x] `mycal list` and `mycal remove` to manage events without a text editor
- [x] Holidays layer loaded from data files, so movable holidays are not hardcoded
- [x] Interactive mode with arrow-key month navigation (ncurses)
- [x] CI that runs `make test` and `make sanitize` on every push
- [x] Filter `list` by month or year, and remove several events at once

## License

MIT, see [LICENSE](LICENSE).
