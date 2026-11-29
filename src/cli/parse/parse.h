#ifndef CAL_CLI_PARSE_PARSE_H
#define CAL_CLI_PARSE_PARSE_H

#include "core/clock/clock.h"

// Both return 1 and fill *out on success, 0 on bad input.
int parse_month(const char *s, int *out);
int parse_year(const char *s, int *out);

// A line number as shown by "list": a whole number of 1 or more.
int parse_line_number(const char *s, int *out);

typedef enum {
    MONTH_YEAR_OK,
    MONTH_YEAR_NEEDS_CLOCK,
    MONTH_YEAR_BAD,
    MONTH_YEAR_BAD_MONTH,
    MONTH_YEAR_BAD_YEAR
} MonthYearStatus;

typedef struct {
    int month;
    int year;
    int has_month;    // 0 means the caller asked for a whole year
} MonthYear;

// Parses the [[month] year] tail shared by the calendar and list commands.
// One argument is ambiguous by nature: a month means that month in the current
// year, anything else is a year. Two arguments are month then year. count may
// be 0, which asks for the current month.
MonthYearStatus parse_month_year(const char *args[], int count, const Today *today,
                                 MonthYear *out);

#endif