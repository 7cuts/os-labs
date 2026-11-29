
#include <errno.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/types.h>

#include "send.h"

// 0 on success
// -1 and errno is set on error
int send_all(int sock_fd, const char *buf, size_t len) {
    while (len > 0) {
        ssize_t nsend = send(sock_fd, buf, len, MSG_NOSIGNAL);
        if (nsend == -1) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }

        buf += nsend;
        len -= nsend;
    }
    return 0;
}
