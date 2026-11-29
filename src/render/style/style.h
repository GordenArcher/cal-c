#ifndef CAL_RENDER_STYLE_STYLE_H
#define CAL_RENDER_STYLE_STYLE_H

#include "render/style/options.h"

#define ANSI_RESET     "\033[0m"
#define ANSI_BOLD      "\033[1m"
#define ANSI_DIM       "\033[2m"
#define ANSI_UNDERLINE "\033[4m"
#define ANSI_REVERSE   "\033[7m"
#define ANSI_RED       "\033[31m"
// The wide plain view uses the same three accents as the curses one: cyan for
// events, yellow for holidays, white on red for today and the circle.
#define ANSI_CYAN      "\033[36m"
#define ANSI_YELLOW    "\033[1;33m"
#define ANSI_WHITE_ON_RED "\033[37;41m"

// Returns the code when color is on, "" when off.
const char *style_apply(const RenderOptions *opts, const char *code);

#endif