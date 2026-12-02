#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "proxy_defs.h"

#define CLIENT_HANDLER_BUF_SIZE 1024

void *client_thread_start(void *arg) {
    int sock_fd = (int)(intptr_t)arg;

    char buf[CLIENT_HANDLER_BUF_SIZE];

    // just simple echo server for now...
    for (;;) {
        int nread = read(sock_fd, buf, CLIENT_HANDLER_BUF_SIZE);


        if (nread < 0) {
            if (errno == EINTR) {
                log_warn("Read from client was interrupted!");
                break;
            }
            log_error("Failed to read from client: %s", strerror(errno));
            break;
        }

        if (nread == 0) {
            log_info("Connection closed");
            break;
        }


        int nwrite = write(sock_fd, buf, nread);


        if (nwrite < 0) {
            log_error("Failed to write to client: %s", strerror(errno));
            // do not break because read will probably fail 
        }
    }

    if (close(sock_fd) == -1) {
        log_warn("Failed to close client socket: %s", strerror(errno));
    }
    return NULL;
}