#define _GNU_SOURCE
#include <pthread.h>
#include <stdatomic.h>
#include <errno.h>

#include "proxy_defs.h"
#include "shutdown_watcher.h"
#include "gc.h"

// from cache.c
extern size_t cache_evict_lru(size_t want);

static size_t low_mark,  // GC will try to free memory to low_mark
              high_mark, // if allocated > high_mark, we run GC
              limit,     // maximum allocated memory
              allocated; // currenty allocated memoty

static pthread_mutex_t lock = PTHREAD_ERRORCHECK_MUTEX_INITIALIZER_NP;

static pthread_cond_t wake_gc = PTHREAD_COND_INITIALIZER,
                      space_freed = PTHREAD_COND_INITIALIZER;

static pthread_t thread;

static bool requested,
            stopping,
            oom;


static void request_gc(void) {
    if (!requested) {
        requested = true;
        pthread_cond_signal(&wake_gc);
    }
}


static bool try_reserve(size_t sz) {
    bool ok = sz <= limit - allocated;
    if (ok)
        allocated += sz;
    if (!ok || allocated > high_mark)
        request_gc();
    return ok;
}


void gc_check() {
    MUTEX_CHECKED_LOCK(&lock);
    if (allocated > high_mark) {
        request_gc();
    }
    MUTEX_CHECKED_UNLOCK(&lock);
}


size_t gc_memory_limit() {
    return limit;
}


static void unreserve(size_t sz) {
    allocated -= sz;
    pthread_cond_broadcast(&space_freed);
}


void *gc_alloc(size_t size, bool may_block) {
    MUTEX_CHECKED_LOCK(&lock);

    bool ok = try_reserve(size);
    if (!ok) {
        if (may_block) {
            struct timespec daedline;
            clock_gettime(CLOCK_REALTIME, &daedline);
            daedline.tv_sec += GC_WAIT_SECONDS;

            while (!stopping && !(ok = try_reserve(size))) {
                if (pthread_cond_timedwait(&space_freed, &lock, &daedline) == ETIMEDOUT) {
                    ok = try_reserve(size);
                    break;
                }
            }
        }
    }

    MUTEX_CHECKED_UNLOCK(&lock);

    if (!ok) {
        return nullptr;
    }

    void *p = calloc(1, size);
    if (!p) {
        // our limit is good but malloc own memory is not enough
        MUTEX_CHECKED_LOCK(&lock);
        unreserve(size);
        oom = true;
        request_gc();
        MUTEX_CHECKED_UNLOCK(&lock);
    }
    return p;
}

void gc_free(void *p, size_t size) {
    free(p);
    MUTEX_CHECKED_LOCK(&lock);
    unreserve(size);
    MUTEX_CHECKED_UNLOCK(&lock);
}

static void *gc_main(void *arg) {
    (void)arg;
    for (;;) {
        MUTEX_CHECKED_LOCK(&lock);
        while (!requested && !stopping) {
            pthread_cond_wait(&wake_gc, &lock);
        }
        if (stopping) {
            MUTEX_CHECKED_UNLOCK(&lock);
            return NULL;
        }
        requested = false;

        size_t want = 0;
        if (oom) {
            // try to free as much as possible
            // see where "oom" appears in cache.c for more info
            want = allocated;
            oom = false;
        } else if (allocated > low_mark) {
            want = allocated - low_mark;
        }
        MUTEX_CHECKED_UNLOCK(&lock);

        size_t freed = cache_evict_lru(want);
        log_debug("GC: freed %.2f MBytes", (float)freed / 1024 / 1024);
    }
}


void gc_init(size_t cache_limit) {
    limit     = cache_limit;
    high_mark = cache_limit / 10 * 8; // 80 %
    low_mark  = cache_limit / 10 * 4; // 40 %
    int err = pthread_create(&thread, NULL, gc_main, NULL);
    if (err) log_fatal("Could not create gc thread: %s", strerror(err));
    shutdown_watcher_thread_add();
}

void gc_shutdown(void) {
    MUTEX_CHECKED_LOCK(&lock);
    stopping = true;

    // notify gc
    pthread_cond_signal(&wake_gc);
    // notify all thrads who waits gc
    pthread_cond_broadcast(&space_freed);
    MUTEX_CHECKED_UNLOCK(&lock);

    int err = pthread_join(thread, NULL);
    if (err) {
        log_warn("Failed to stop GC thread: %s", strerror(err));
    } else {
        log_info("GC thread stopped");
    }

    master_thread_done();
}
