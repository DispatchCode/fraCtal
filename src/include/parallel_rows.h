#ifndef FRACTAL_PARALLEL_ROWS_H
#define FRACTAL_PARALLEL_ROWS_H

#include <stdatomic.h>
#include <stddef.h>

typedef void (*row_function)(void *context, size_t row);

/* Calls function once for every row in [0, row_count), from thread_count
 * threads including the caller, and returns when all of them have finished.
 * Skips the remaining rows if cancelled, which may be NULL, becomes true. */
void parallel_rows(size_t row_count, size_t thread_count,
                   row_function function, void *context, atomic_bool *cancelled);

#endif
