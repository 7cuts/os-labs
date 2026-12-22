#include <assert.h>
#include "cache.h"
#include "lru.h"

LRU_List lru;

void lru_remove(Cache_Entry *e) {
    if (e->lru_prev) e->lru_prev->lru_next = e->lru_next;
    else         lru.head = e->lru_next;

    if (e->lru_next) e->lru_next->lru_prev = e->lru_prev;
    else         lru.tail = e->lru_prev;

    e->lru_prev = e->lru_next = nullptr;
}

void lru_prepend(Cache_Entry *e) {
    assert(e->lru_prev == nullptr && e->lru_next == nullptr);

    e->lru_next = lru.head;
    if (lru.head) lru.head->lru_prev = e;
    if (!lru.head) lru.tail = e;

    lru.head = e;
}

// caller should acquire the cache lock
void lru_touch(Cache_Entry *e) {
    lru_remove(e);
    lru_prepend(e);
}
