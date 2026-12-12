#include <assert.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mutex.h"
#include "spinlock.h"

#define NUM_THREADS 100L
#define NUM_ITERS 10000L

typedef enum Mode {
    MODE_NOSYNC,
    MODE_MYMUTEX,
    MODE_MYSPINLOCK,

    MODE_COUNT
} Mode;

Mode lock_mode;

#define usage(stream, progname) \
    fprintf((stream), "usage: \n\t%s: [%d - no sync, %d - with mymutex, %d - with myspinlock]", (progname), MODE_NOSYNC, MODE_MYMUTEX, MODE_MYSPINLOCK);

mythread_mutex_t my_mutex;
my_spinlock_t my_spin;
static long global_cnt; 

static void *thread_count(void *arg) {

    int err;
    switch (lock_mode) {
    case MODE_NOSYNC: 
        for (int i = 0; i < NUM_ITERS; i++) {
            global_cnt++; 
        }
        break;
    case MODE_MYMUTEX:
        for (int i = 0; i < NUM_ITERS; i++) {
            err = mythread_mutex_lock(&my_mutex);
            assert(!err);

            global_cnt++; 

            err = mythread_mutex_unlock(&my_mutex);
            assert(!err);
        }
        break;
    case MODE_MYSPINLOCK:
        for (int i = 0; i < NUM_ITERS; i++) {
            my_spinlock_lock(&my_spin);

            global_cnt++; 

            my_spinlock_unlock(&my_spin);
        }
        break;
    }


    return NULL;
}


int main(int argc, char **argv) {

    pthread_t threads[NUM_THREADS];

    if (argc != 2) {
        usage(stderr, argv[0]);
        return 1;
    }

    int mode = atoi(argv[1]);
    if (mode < 0 || mode >= MODE_COUNT) {
        fprintf(stderr, "Unknown mode: %d\n", mode);
        usage(stderr, argv[0]);
        return 1;
    }
    lock_mode = (Mode)mode;

    for (int i = 0; i < NUM_THREADS; i++) {
        int err = pthread_create(&threads[i], NULL, thread_count, NULL);
        if (err) {
            fprintf(stderr, "pthread_create failed: %s\n", strerror(err));
            return 1;
        }
    }

    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }

    printf("sync: %s, count = %ld, expected = %ld\n", 
        lock_mode == MODE_MYSPINLOCK ? "spinlock" : 
        lock_mode == MODE_NOSYNC ? "no" : 
        lock_mode == MODE_MYMUTEX ? "my_mytex" : "unknown", 
        global_cnt, NUM_ITERS * NUM_THREADS);
    return 0;
} 