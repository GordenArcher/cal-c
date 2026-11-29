#ifndef CAL_TUI_HELP_HELP_H
#define CAL_TUI_HELP_HELP_H

// Draws the key map in a centred box and waits for one key. Uses stdscr
// because the popup is modal; the caller simply redraws afterwards.
void tui_help_show(void);

#endif
