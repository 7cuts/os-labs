#include <errno.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/types.h>

#include "send.h"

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
