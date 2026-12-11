#define _GNU_SOURCE
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <time.h>
#include <netdb.h>
#include <netinet/in.h>
#include <unistd.h>
#include "proxy_defs.h"
#include "cache.h"
#include "log.h"
#include "shutdown_watcher.h"
#include "entry.h"
#include "lru.h"
// for more info: https://troydhanson.github.io/uthash/userguide.html -> "Out of memory" section
// Если у HASH_ADD не получится саллоцировать память под свои внутренние нужды,
// то он не упадёт с ошибкой, а выполнит `uthash_nonfatal_oom(elt)`. В данном случае,
// в Cache_Etry будет выставлен флажок OOM. Сама entry аллоцирована, но для добавления её в хэш-таблицу
// памяти не хватило
#ifdef HASH_NONFATAL_OOM
#undef HASH_NONFATAL_OOM
#endif
#define HASH_NONFATAL_OOM 1
#define uthash_nonfatal_oom(elt) ((elt)->oom = true)
#include "uthash.h"



extern Cache_Entry *hashmap;
extern pthread_mutex_t cache_lock;
extern LRU_List lru;

extern void download_cache_entry(Cache_Entry *e);

static void *fetch_thread_start(void *arg) {
    Cache_Entry *entry = arg;

    MUTEX_CHECKED_LOCK(&cache_lock);
    Cache_Entry *out;
    HASH_FIND(hh, hashmap, &entry->target, sizeof(entry->target), out);

    if (!out) {
        // see comments after HASH_ADD below for more info
        entry_destroy(entry);
        MUTEX_CHECKED_UNLOCK(&cache_lock);
        master_thread_done();
        return nullptr;
    }
    MUTEX_CHECKED_UNLOCK(&cache_lock);

    download_cache_entry(entry);
    entry_release(entry);
    master_thread_done();
    return nullptr;
}


Cache_Entry *cache_fetch(const Http_Request_Target *target) {
    Cache_Entry *entry;

    MUTEX_CHECKED_LOCK(&cache_lock);

    HASH_FIND(hh, hashmap, target, sizeof(*target), entry);

    if (entry) {
        log_debug("Find available cache entry for " ADDR_FMT "%s", ADDR_ARG(target->host, target->port), target->path);
        lru_touch(entry);
        entry->refcnt++;
        goto out;
    }

    entry = entry_create(target);
    if (!entry)
        goto out;

    pthread_t thread;
    int err = pthread_create(&thread, NULL, fetch_thread_start, entry);
    if (err) {
        log_error("Could not create new thread: %s", strerror(err));
        entry_destroy(entry); // nobody have seen the entry yet
        entry = nullptr;
        goto out;
    }
    shutdown_watcher_thread_add();
    pthread_detach(thread);


    HASH_ADD(hh, hashmap, target, sizeof(entry->target), entry);
    if (entry->oom) {
        // that means entry was not added to hash table
        // see #include <uthash.h> for explanation
        //
        // the fetch thread should check the hash table
        // if entry appeared in it via HASH_FIND. if it doesn't
        // that means we failed here. (there is no chanse that he'll
        // miss the entry becuase we're holding the cache_lock right now)
        //
        // the fetch thread should destroy entry (in arg) and quit
        entry = nullptr;
        goto out;
    }
    lru_prepend(entry);
    entry->in_cache = true;


out:
    MUTEX_CHECKED_UNLOCK(&cache_lock);
    return entry;
}


size_t cache_evict_lru(size_t want) {
    if (want == 0) {
        return 0;
    }
    size_t got = 0;

    // lock cache for this operation
    MUTEX_CHECKED_LOCK(&cache_lock);
    Cache_Entry *e = lru.tail;
    Cache_Entry *victims = nullptr;
    while (got < want && e != nullptr) {
        Cache_Entry *prev = e->lru_prev;
        MUTEX_CHECKED_LOCK(&e->mutex);

        if (e->state == CACHE_ENTRY_FINISHED && e->refcnt == 0) {
            // if `e` int the end of lru list - it is last recenrly used
            HASH_DEL(hashmap, e);
            e->in_cache = false;
            e->gc_next = victims;
            victims = e;
            lru_remove(e);

            size_t nblocks = e->size / CACHE_BLOCK_SIZE;
            size_t extra_block = e->size % CACHE_BLOCK_SIZE != 0;
            got += (nblocks + extra_block) * sizeof(Cache_Block) + sizeof(*e);
        }

        MUTEX_CHECKED_UNLOCK(&e->mutex);

        e = prev;
    }
    MUTEX_CHECKED_UNLOCK(&cache_lock);



    for (Cache_Entry *v = victims, *next; v != nullptr; v = next) {
        next = v->gc_next; // next is important! if we remove it, there will be use after free.
        entry_destroy(v);
    }

    return got;
}

void cache_destroy() {
    Cache_Entry *e, *iter;

    HASH_ITER(hh, hashmap, e, iter) {
        if (e->refcnt != 0) {
            log_error("Somebody is holding the cache enrty while it is beeing destroyed...");
        }
        HASH_DEL(hashmap, e);
        lru_remove(e);
        entry_destroy(e);
    }
}

// debug thing
void *cache_monitor_thread(void *arg) {
    for (;;) {
        sleep(4);
        MUTEX_CHECKED_LOCK(&cache_lock);
        log_debug("========== LRU LIST BEGIN ==========");
        log_debug("# size(mb)   in_cache    refcnt    state");
        size_t i = 0;
        for (auto e = lru.tail; e; e = e->lru_prev, i++) {
            log_debug("%d %6.2f   %4d    %5d         %s = %d",
                i,
                (float)e->size / 1024 / 1024,
                e->in_cache,
                e->refcnt,
                entry_state2str(e->state), e->state);
        }
        log_debug("=========== LRU LIST END ===========");
        MUTEX_CHECKED_UNLOCK(&cache_lock);
    }
}
