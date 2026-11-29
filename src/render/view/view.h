#ifndef CAL_RENDER_VIEW_VIEW_H
#define CAL_RENDER_VIEW_VIEW_H

#include <stdio.h>

#include "core/clock/clock.h"
#include "events/model/event.h"
#include "render/style/options.h"

// Both views write to out instead of assuming stdout, so tests can capture
// the output in a temp file. events and holidays may be NULL.
void view_print_month(FILE *out, int year, int month, const RenderOptions *opts,
                      const Today *today, const EventList *events,
                      const EventList *holidays);

// The year view underlines event days and bolds holiday days, but prints no
// legend. A legend for twelve months at once would bury the grid, use the
// month view to read the labels.
void view_print_year(FILE *out, int year, const RenderOptions *opts,
                     const Today *today, const EventList *events,
                     const EventList *holidays);

// How many 20-column month blocks fit across a terminal, rounded to 3, 4 or 6
// so the twelve months always fill complete rows.
int view_year_columns(int cols, const RenderOptions *opts);

// Same as view_print_year with an explicit column count. Used by main to fill
// a terminal; the plain wrapper keeps the three-column piped layout.
void view_print_year_cols(FILE *out, int year, const RenderOptions *opts,
                          const Today *today, const EventList *events,
                          const EventList *holidays, int columns, int cols);

#endif