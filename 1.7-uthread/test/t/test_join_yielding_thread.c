#define _POSIX_C_SOURCE 199309L
#include "../test.h"
#include <limits.h>
#include <string.h>
#include <time.h>

#define WORKING_TIME_SECS 6

static inline double delta_time(struct timespec start, struct timespec end) {
    return (end.tv_sec - start.tv_sec) +
        (end.tv_nsec - start.tv_nsec) / 1e9;
}

static void *
start_func(void *arg)
{
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    // just random long loop
    for (;;) {
        uthread_yield();
        clock_gettime(CLOCK_MONOTONIC, &end);


        if (delta_time(start, end) > WORKING_TIME_SECS) {
            break;            
        }
    }
}


TEST(test_join_yielding_thread) {

    uthread_t thread;
    int r = uthread_create(&thread, start_func, NULL, "thread");
    if (r != 0) {
        FAIL("uthread create failed: %s", strerror(-r));
    }

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    intptr_t retval;
    r = uthread_join(thread, (void*) &retval);
    if (r != 0) {
        FAIL("uthread join failed: %s", strerror(-r));
    }
    clock_gettime(CLOCK_MONOTONIC, &end);

    double elapsed = delta_time(start, end);
    if (elapsed >= WORKING_TIME_SECS) {
      OK("Thread was not joined in %d seconds\n", WORKING_TIME_SECS);
    }

    FAIL("Thread was joined too fast (%.4lf seconds)."
        " Expected at least %d seconds\n", elapsed, WORKING_TIME_SECS);
}


