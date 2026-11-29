#include <assert.h>
#include <stdio.h>
#include <pthread.h>

// BUILD COMMAND
// cc main.c -lpthread -g 


void *yielding_func(void *arg) {
    for (;;) {
        sched_yield();
    }
} 

int main() {
    pthread_t thread;
    puts("spwan thread");
    int r = pthread_create(&thread, NULL, yielding_func, NULL);
    assert(r == 0);

    puts("joining thread...");
    r = pthread_join(thread, NULL);
    assert(r == 0);
    
    puts("thread joined");

    return 0;
}