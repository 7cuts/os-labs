#ifndef CACHE_H
#define CACHE_H

#define _GNU_SOURCE
#include <pthread.h>
#include <stdatomic.h>

#include "proxy_defs.h"
#include "target.h"
#include "uthash.h"

typedef enum {
    CACHE_BLOCK_FINISHED,
    CACHE_BLOCK_IN_PROGRESS,

    // I use it only if fetching thread got a network error
    CACHE_BLOCK_FAILED, 

    CACHE_BLOCK_NOT_200,
    CACHE_BLOCK_BAD_REQUEST,
    CACHE_BLOCK_BAD_GATEWAY

} Cache_Block_State;

typedef struct Cache_Block {
    char data[CACHE_BLOCK_SIZE];
    size_t size;
    struct Cache_Block *next;

    Cache_Block_State state;

    pthread_mutex_t mutex;
    pthread_cond_t data_available;
} Cache_Block;

typedef struct {
    Http_Request_Target target;

    Cache_Block *block; 

    atomic_uint refcnt;

    // Make this struct hashable
    UT_hash_handle hh;
} Cache_Entry;

Cache_Block *fetch(Http_Request_Target *request_target);


#endif