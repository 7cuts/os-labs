#!/usr/bin/env bash

cc spinlock.c test.c queue-myspinlock.c mutex.c -lpthread -g -O2 -o spinlock || exit
cc spinlock.c test.c queue-mymutex.c mutex.c -lpthread -g -O2 -o mutex || exit


