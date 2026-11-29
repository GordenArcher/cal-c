#ifndef CAL_TUI_APP_APP_H
#define CAL_TUI_APP_APP_H

#include "tui/state/state.h"

// Runs the interactive month browser until the user quits. Returns an
// EXIT_* code; startup failures are printed before curses takes the screen.
int tui_run(const TuiOptions *options);

#endif
