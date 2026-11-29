#ifndef CAL_RENDER_WIDE_MONTH_MONTH_H
#define CAL_RENDER_WIDE_MONTH_MONTH_H

#include <stdio.h>

#include "core/clock/clock.h"
#include "events/model/event.h"
#include "render/style/options.h"

// Prints a month sized to the terminal instead of the fixed 20-column block
// used for pipes. Returns 0 when the terminal cannot hold the smallest wide
// grid, so main can fall back to the compact view.
int wide_month_print(FILE *out, int year, int month, const RenderOptions *opts,
                     const Today *today, const EventList *events,
                     const EventList *holidays, int cols, int rows);

#endif
