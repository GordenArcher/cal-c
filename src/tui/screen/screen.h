#ifndef CAL_TUI_SCREEN_SCREEN_H
#define CAL_TUI_SCREEN_SCREEN_H

// Colour pair numbers are shared with the month renderer. Keeping them here
// means the renderer never has to re-initialise colours.
enum { TUI_PAIR_WEEKEND = 1 };

// Owns the ncurses lifecycle. Colours are initialised only when the caller
// asked for them and the terminal can actually show them.
int tui_screen_open(int use_color);
void tui_screen_close(void);

#endif
