#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "proxy_defs.h"

#include "log.h"
#include "listen.h"
#include "gc.h"

#define CACHE_SIZE_MB 1200

extern void *cache_monitor_thread(void *arg);

int main(int argc, char **argv) {

    if (errno = 0, log_init(nullptr /* to stderr*/) == false) {
        fprintf(stderr, "ERROR: failed to init logger. errrno = %s", strerror(errno));
        return 1;
    }

    int backlog_size = 20;
    gc_init(CACHE_SIZE_MB * 1024 * 1024);


    pthread_t cm_tid;
    pthread_create(&cm_tid, NULL, cache_monitor_thread, NULL);

    // endless loop
    listen_thread_start((void*)(intptr_t)backlog_size);


    return 0;
}
