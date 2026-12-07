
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

// return 0 on success. -1 and errno is set on error
int send_error(int sock_fd, int code, const char *reason) {
    char head[256];
    int head_len = snprintf(head, sizeof(head), 
        "HTTP/1.0 %d %s\r\n"
        "Content-Length: 0\r\n"
        "Connection: close\r\n"
        "\r\n",
        code, reason);
    
    return send_all(sock_fd, head, head_len);
}