#ifndef LRU_H
#define LRU_H

#include "cache.h"

typedef struct {
    Cache_Entry *head;
    Cache_Entry *tail;
} LRU_List;

// caller should acquire the cache lock
void lru_remove(Cache_Entry *e);

// caller should acquire the cache lock
void lru_prepend(Cache_Entry *e);

// caller should acquire the cache lock
void lru_touch(Cache_Entry *e);

#endif
