#ifndef CACHE_H
#define CACHE_H

#define _GNU_SOURCE
#include <pthread.h>
#include <stdatomic.h>

#include "proxy_defs.h"
#include "target.h"
#include "uthash.h"


typedef enum {
    CACHE_ENTRY_IN_PROGRESS,
    CACHE_ENTRY_FINISHED,

    // if network error happend or not enough memory
    CACHE_ENTRY_FAILED,

    CACHE_ENTRY_NOT_200,

} Cache_Entry_State;

typedef struct Cache_Block {
    struct Cache_Block *next;
    char data[CACHE_BLOCK_SIZE];
} Cache_Block;

typedef struct Cache_Entry {
    Http_Request_Target target; // the key

    struct Cache_Entry *lru_next;
    struct Cache_Entry *lru_prev; // head->prev should be not null

    Cache_Block *blk_head;  // linked list of blocks

    // protect everything except already
    // downloaded data in blocks less then `size`
    pthread_mutex_t mutex;

    // size % CACHE_BLOCK_SIZE - offset inside the block
    // size / CACHE_BLOCK_SIZE - number of the block
    size_t size;

    Cache_Entry_State state;
    pthread_cond_t entry_changed; // conditions for readers to sleep

    struct Cache_Entry *gc_next;

    unsigned int refcnt;
    bool in_cache;

    bool oom; // it'll set by HASH_ADD when allocation fails
    // Make this struct hashable
    UT_hash_handle hh;
} Cache_Entry;

Cache_Entry *entry_fetch(const Http_Request_Target *target);
void entry_release(Cache_Entry *e);

void cache_destroy();

#endif
