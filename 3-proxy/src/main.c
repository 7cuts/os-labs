#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "cache.h"
#include "master.h"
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

    master_init(); // master thread should be the first inited thread
    gc_init(CACHE_SIZE_MB * 1024 * 1024);
    listen_init(backlog_size);

    master_wait_threads();

    cache_destroy();


    return 0;
}
