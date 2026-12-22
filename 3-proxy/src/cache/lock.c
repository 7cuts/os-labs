#define _GNU_SOURCE
#include <pthread.h>
#include "cache.h"

pthread_mutex_t cache_lock = PTHREAD_ERRORCHECK_MUTEX_INITIALIZER_NP;
Cache_Entry *hashmap = nullptr;
