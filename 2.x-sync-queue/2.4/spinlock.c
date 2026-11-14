#include "spinlock.h"
#include <asm-generic/errno-base.h>
#include <stdatomic.h>
#include <stdbool.h>

#define UNLOCKED 0
#define LOCKED 1

static bool
a_cas(_Atomic(uint32_t) *ptr, uint32_t expected, uint32_t desired)
{
    return atomic_compare_exchange_strong(ptr, &expected, desired);
}


void my_spinlock_lock(my_spinlock_t *spinlock) {
    while (!a_cas(&spinlock->state, UNLOCKED, LOCKED))
        ; // nothing
}

void my_spinlock_unlock(my_spinlock_t *spinlock) {
    spinlock->state = UNLOCKED;
}


int my_spinlock_trylock(my_spinlock_t *spinlock) {
    int success_locked = a_cas(&spinlock->state, UNLOCKED, LOCKED);
    return success_locked ? 0 : EBUSY;
}
