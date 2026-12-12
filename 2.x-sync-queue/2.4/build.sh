#!/usr/bin/env bash

cc spinlock.c test.c queue-myspinlock.c mutex.c -lpthread -g -O2 -o spinlock || exit
cc spinlock.c test.c queue-mymutex.c mutex.c -lpthread -g -O2 -o mutex || exit
cc spinlock.c test.c queue.c -lpthread -g -O2 -o nothing || exit

cc cycle.c mutex.c spinlock.c -lpthread -g -O0 -o cycle || exit

