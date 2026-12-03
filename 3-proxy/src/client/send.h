#ifndef SEND_H
#define SEND_H


#include <stddef.h>

// return 0 on success. -1 and errno is set on error
int send_all(int sock_fd, const char *buf, size_t len);

// return 0 on success. -1 and errno is set on error
int send_error(int sock_fd, int code, const char *reason);


#endif