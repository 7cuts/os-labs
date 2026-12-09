#define _GNU_SOURCE
#include <arpa/inet.h>
#include <assert.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netdb.h>
#include <unistd.h>

#include "request_response.h"
#include "target.h"
#include "send.h"
#include "proxy_defs.h"
#include "log.h"
#include "peer.h"


_Thread_local char peer[INET6_ADDRSTRLEN + 8 /*port len*/];


static inline bool is_get_method(const char *method, size_t method_len) {
    return (method_len == 3 && strncmp(method, "GET", 3) == 0);
}




// TODO: reuse 1 buffer for requset, send and response. not 3 separate buffers 
void *client_thread_start(void *arg) {
    int sock_fd = (int)(intptr_t)arg;
    assert(sock_fd > 0);
    char out[4096];

    peer2str(sock_fd, peer, sizeof(peer));
    plog_info(peer, "Connected");

    Http_Request req = {0};
    Status status = recv_request(sock_fd, &req);

    switch(status) {
    case STATUS_SUCCESS: break;
    case STATUS_PARSE_ERR: 
        plog_warn(peer, "Failed to parse request(probably syntax error)");
        goto out;
    case STATUS_IO_ERR: 
        plog_error(peer, "IO error while parsing request: %s", strerror(errno));
        goto out;
    case STATUS_EOF: 
        goto out;
    case STATUS_TOO_LONG_ERR: 
        plog_warn(peer, "Request is too long");
        goto out;
    }

    if (!is_get_method(req.method, req.method_len)) {
        plog_warn(peer, "Not a GET method. Sending 501: Not implemented.");
        send_error(sock_fd, 501, "Not implemented");
        goto out;
    }

    Http_Request_Target target;
    if (!parse_target(req.path, req.path_len, &target)) {
        plog_warn(peer, "Failed to parse target in http request: %.*s", 
            (int)req.path_len, req.path);
        goto out;
    }

    // TODO: wait on a cache block

out:
    if (close(sock_fd) == -1) {
        plog_warn(peer, "Failed to close socket (%d) for client: %s", sock_fd, strerror(errno));
    }
    plog_info(peer, "Conneciton closed");

    return nullptr;
}