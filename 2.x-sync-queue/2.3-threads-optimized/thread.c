#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <string.h>
#include <errno.h>
#include <sys/types.h>
#include <unistd.h>
#include <stdbool.h>

#include "storage.h"

// WARINNG: I didn't make this variables atomic because
// they are accessed only by one thread.
#define NUM_COUNTERS 3
#define COUNTER_IDX_ASC 0
#define COUNTER_IDX_DESC 1
#define COUNTER_IDX_EQ 2
unsigned long counter_iters_cnt[NUM_COUNTERS];

#define NUM_SWAPPERS 3
unsigned long swapper_cnts[NUM_SWAPPERS];

typedef struct CounterArg {
    Storage *storage;
    Order order;

    size_t idx; // in counters and pairs array
} CounterArg;

typedef struct SwapperArg {
    Storage *s;
    size_t idx; // index in swappers_cnts array
} SwapperArg;


void *thread_counter(void *arg) {
    CounterArg *carg = (CounterArg *) arg;

    for (;;) {
        storage_count_pairs(carg->storage, carg->order);
        counter_iters_cnt[carg->idx]++;
        pthread_testcancel();
    }

    assert(false && "Unreachable");
    return NULL;
}


void *thread_swapper(void *arg) {

    SwapperArg *swag = arg; // SWapper ArGuemnt
    Storage *s = swag->s;

    for (;;) {
        size_t idx = rand() % (s->len - 1);
        storage_swap_with_next(s, idx);
        swapper_cnts[swag->idx]++;
        pthread_testcancel();
    }
}



int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "Usage:\n\t%s <storage size> <working seconds>\n", argv[0]);
        exit(1);
    }

    long long n = strtoll(argv[1], NULL, 10);
    int secs = atoi(argv[2]);

    if (n < 10) {
        fprintf(stderr, "Too low storage size.\n");
        exit(1);
    }
    if (n > 10000000000LL) {
        fprintf(stderr, "Storage size is too big.\n");
    }

    if (secs <= 0) {
        fprintf(stderr, "Too low seconds.\n");
        exit(1);
    }
    if (secs >= 100) {
        fprintf(stderr, "Too big seconds.\n");
        exit(1);
    }

    srand(time(NULL));

    Storage *s = storage_init();

    // generate random data
    char buf[MAX_VALUE_LEN + 1] = {0};
    memset(buf, 'a', MAX_VALUE_LEN);
    Node *last_hint = NULL;
    for (ssize_t i = 0; i < n; i++) {
        size_t len = rand() % (MAX_VALUE_LEN - 1);
        buf[len] = '\0';
        last_hint = storage_add(s, last_hint, buf);
        buf[len] = 'a';
    }

    // creating threads

    pthread_t tid[NUM_COUNTERS + NUM_SWAPPERS];
    CounterArg carg[NUM_COUNTERS];
    SwapperArg swag[NUM_SWAPPERS];
    Order orders[NUM_COUNTERS] = { ORDER_ASC, ORDER_DESC, ORDER_EQ };


    for (int i = 0; i < NUM_COUNTERS; i++) {
        carg[i] = (CounterArg){s, orders[i], i};
        int e = pthread_create(&tid[i], NULL, thread_counter, &carg[i]);
        if (e) {
            fprintf(stderr, "pthread_create: %s\n", strerror(e));
            exit(1);
        }
    }

    for (int i = 0; i < NUM_SWAPPERS; i++) {
        swag[i] = (SwapperArg){s, i};
        int e = pthread_create(&tid[NUM_COUNTERS + i], NULL, thread_swapper, &swag[i]);
        if (e) {
            fprintf(stderr, "pthread_create: %s\n", strerror(e));
            exit(1);
        }
    }




    sleep(secs); // cool timer. XD

    for (int i = 0; i < NUM_COUNTERS + NUM_SWAPPERS; i++) {
        pthread_cancel(tid[i]);
    }


    for (int i = 0; i < NUM_COUNTERS + NUM_SWAPPERS; i++) {
        void *retval;
        pthread_join(tid[i], &retval);

        assert(retval == PTHREAD_CANCELED);
        int e = pthread_join(tid[i], NULL);
        if (e) {
            fprintf(stderr, "pthread_join: %s\n", strerror(e));
        }
    }

    printf("iters asc|desc|eq = %lu %lu %lu   swaps = %lu %lu %lu\n",
            counter_iters_cnt[0], counter_iters_cnt[1], counter_iters_cnt[2],
            swapper_cnts[0], swapper_cnts[1], swapper_cnts[2]);

    storage_destroy(s);

    return 0;
}
