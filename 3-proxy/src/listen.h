#ifndef LISTEN_H
#define LISTEN_H

#include <stddef.h>
#include <stdint.h>

void listen_init(uint16_t port, int backlog_size);

// call this funtion when you close a file descriptor
void listener_wake();

#endif
