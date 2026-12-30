#include "include/parallel_rows.h"

#include <pthread.h>
#include <stdlib.h>

typedef struct shared_work {
    row_function function;
    void *context;
    size_t row_count;
    atomic_size_t next_row;
    atomic_bool *cancelled;
} shared_work;

/* Rows have very different costs: every thread takes the next free one. */
static void *process_rows(void *opaque)
{
    shared_work *work = opaque;
    while (work->cancelled == NULL || !atomic_load(work->cancelled)) {
        size_t row = atomic_fetch_add_explicit(&work->next_row, 1, memory_order_relaxed);
        if (row >= work->row_count)
            break;
        work->function(work->context, row);
    }
    return NULL;
}

void parallel_rows(size_t row_count, size_t thread_count,
                   row_function function, void *context, atomic_bool *cancelled)
{
    shared_work work = {
        .function = function,
        .context = context,
        .row_count = row_count,
        .cancelled = cancelled
    };
    atomic_init(&work.next_row, 0);

    /* Without helpers the caller still does all the work, only slower. */
    size_t helper_count = thread_count > 1 ? thread_count - 1 : 0;
    pthread_t *helpers = malloc((helper_count + 1) * sizeof(*helpers));
    size_t started = 0;
    while (helpers != NULL && started < helper_count &&
           pthread_create(&helpers[started], NULL, process_rows, &work) == 0)
        ++started;

    process_rows(&work);
    for (size_t i = 0; i < started; ++i)
        pthread_join(helpers[i], NULL);
    free(helpers);
}
