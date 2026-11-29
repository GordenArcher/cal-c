#ifndef CAL_CORE_TERM_SIZE_H
#define CAL_CORE_TERM_SIZE_H

typedef struct {
    int cols;
    int rows;
} TermSize;

// Reads the size of the terminal stdout is attached to. Returns 0 when stdout
// is not a terminal or the size is unusable, so piped output can keep its
// fixed layout instead of guessing.
int term_size(TermSize *size);

#endif
