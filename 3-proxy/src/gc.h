#ifndef GC_H
#define GC_H

#include <stddef.h>

void *gc_alloc(size_t size, bool may_block);

void gc_free(void *ptr, size_t size);

void gc_shutdown(void);

void gc_init(size_t cache_limit);

// Notify GC that now it can collect some garbage if
// memory is needed
void gc_check();

size_t gc_memory_limit();

#endif
