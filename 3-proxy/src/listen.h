#ifndef LISTEN_H
#define LISTEN_H

#include <stddef.h>

void listen_init(int backlog_size);

// call this funtion when you close a file descriptor
void listener_wake();

#endif
