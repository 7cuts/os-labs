#ifndef SPINLOCK_H
#define SPINLOCK_H

#include <stdint.h>
#include <stdatomic.h>

typedef struct my_spinlock_t {
    _Atomic(uint32_t) state;
} my_spinlock_t;


void my_spinlock_lock(my_spinlock_t *spinlock);

void my_spinlock_unlock(my_spinlock_t *spinlock);

/* Return EBUSY if locked */
int my_spinlock_trylock(my_spinlock_t *spinlock);

#endif
