#define _GNU_SOURCE
#include <assert.h>
#include <pthread.h>
#include "cache.h"
#include "gc.h"
#include "lru.h"

// from lock.c
extern pthread_mutex_t cache_lock;
extern Cache_Entry* hashmap;

const char *entry_state2str(Cache_Entry_State state) {
    switch (state) {
    case CACHE_ENTRY_IN_PROGRESS: return "in progress";
    case CACHE_ENTRY_FINISHED:    return "finished";
    case CACHE_ENTRY_FAILED:      return "failed";
    case CACHE_ENTRY_NOT_200:     return "not 200";
    default: return "unknown";
    }
}


void entry_destroy(Cache_Entry *e) {
    for (Cache_Block *b = e->blk_head, *next; b; b = next) {
        next = b->next;
        gc_free(b, sizeof(*b));
    }
    pthread_cond_destroy(&e->entry_changed);
    int err = pthread_mutex_destroy(&e->mutex);
    if (err) log_fatal("pthread_mutex_destroy() failed: %s:", strerror(err));
    gc_free(e, sizeof(*e));
}


// DO NOT free entry after removing it from hash.
// There is a chance that some other threads using
// entry right now. When we delete it, we make it
// unreachable for other threads that want to HASH_FIND it.
//
// Entry could be freed in 4 cases:
//   1) Nobody have seen entry yet. (i.e. it hasn't been published)
//   2) GC holds the lock, and it founds that entry->refcnt == 0
//   3) Last reader notices then --entry->refcnt == 0 && !entry->in_cache.
//      That means even a GC does not know about this entry. Probably it was
//      removed due to error. (check the entry->state)
//   4) i am not sure about it... but maybe we shuould do something special when
//      proxy is terminating ...
void entry_remove(Cache_Entry *e) {
    MUTEX_CHECKED_LOCK(&cache_lock);
    if (e->in_cache) {
        HASH_DEL(hashmap, e);
        lru_remove(e);
        e->in_cache = false;
    }
    MUTEX_CHECKED_UNLOCK(&cache_lock);
}


void entry_release(Cache_Entry *e) {
    MUTEX_CHECKED_LOCK(&cache_lock);
    bool destroy = --e->refcnt == 0 && !e->in_cache;
    if (e->in_cache) {
        lru_touch(e);
    }
    bool idle = e->in_cache && e->refcnt == 0;
    MUTEX_CHECKED_UNLOCK(&cache_lock);

    if (destroy) {
        assert(!idle);
        // entry is not in LRU because when we remove entry from map
        // we also remove it from lru list so we can safely destroy it... right?
        entry_destroy(e);
    }

    if (idle)
        gc_check();
}


Cache_Entry *entry_create(const Http_Request_Target *target) {
    Cache_Entry *e = gc_alloc(sizeof(*e), false);
    if (!e)
        return nullptr;

    memset(e, 0, sizeof(*e));

    e->blk_head = gc_alloc(sizeof(*e->blk_head), false);
    if (!e->blk_head) {
        gc_free(e, sizeof(*e));
        return nullptr;
    }

    memset(e->blk_head, 0, sizeof (*e->blk_head));

    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK_NP);
    pthread_mutex_init(&e->mutex, &attr);
    pthread_mutexattr_destroy(&attr);

    pthread_cond_init(&e->entry_changed, NULL);
    e->target = *target;
    e->state = CACHE_ENTRY_IN_PROGRESS;
    e->refcnt = 2;  // client and fetching thread
    return e;
}
