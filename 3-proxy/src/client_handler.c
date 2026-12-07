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
    case STATUS_OK: break;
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

    int serv_fd = connect_to_server(&target);
    if (serv_fd == -1) {
        // logging has done in function
        send_error(sock_fd, 502, "Bad Gateway");
        goto out;
    }


    int out_len = snprintf(out, sizeof(out),
        "GET %s HTTP/1.0\r\n"
        "Host: " ADDR_FMT "\r\n"
        "Connection: close\r\n"
        "\r\n",
        target.path, ADDR_ARG(target.host, target.port)); 

    if (out_len < 0 /* overflowed */ || (size_t)out_len >= sizeof(out)) {
        send_error(sock_fd, 400, "Bad request");
        goto cleanup_serv;
    }
    
    if (send_all(serv_fd, out, out_len) == -1) {
        log_warn("Failed to send request to %s: %s", target.host, strerror(errno));
        send_error(sock_fd, 502, "Bad Gateway");
        goto cleanup_serv;
    }


    // wait response from server
    Http_Response resp;
    status = recv_response(serv_fd, &resp);

    if (status != STATUS_OK) {
        send_error(sock_fd, 502, "Bad Gateway");
        goto cleanup_serv;
    }

    // TODO: cache if resp.status_code == 200
    // TODO: what if server returns HTTP/1.1 -> need to replace to HTTP/1.0
    if (send_all(sock_fd, resp.buf, resp.buf_len) == 0) {
        for (;;) {
            // if server has something more than we can store in response buffer
            ssize_t n = read(serv_fd, out/* reuse this buffer */, sizeof(out));
            if (n == -1 && errno == EINTR) continue;
            if (n <= 0) break;
            if (send_all(sock_fd, out, n) == -1) break;
        }
    }

cleanup_serv:
    if (close(serv_fd) == -1) {
        plog_warn(peer, "Failed to close server socket (%d): %s", serv_fd, strerror(errno));
    }

out:
    if (close(sock_fd) == -1) {
        plog_warn(peer, "Failed to close socket (%d) for client: %s", sock_fd, strerror(errno));
    }
    plog_info(peer, "Conneciton closed");

    return nullptr;
}