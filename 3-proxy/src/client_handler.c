#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "proxy_defs.h"
#include "lib/picohttpparser.h"

#define CLIENT_HANDLER_BUF_SIZE 4096

#define PICOHTTP_ERR -1
#define PICOHTTP_CONT -2

typedef struct http_request {
    int         nparsed;
    char        buf[4096];
    size_t      buf_len; 
    size_t prev_buf_len;
    const char *method;
    size_t      method_len;
    const char *path;
    size_t      path_len;
    int         minor_version;
    struct phr_header headers[100];
    size_t      num_headers;
} http_request;

typedef enum req_status {
    REQ_OK,
    REQ_PARSE_ERR,
    REQ_IO_ERR,
    REQ_EOF,
    REQ_TOO_LONG_ERR
} req_status;

static req_status parse_request(int sock_fd, http_request *req) {
    ssize_t nread;
    for (;;) {
        // read the requeset
        while ((nread = read(sock_fd, req->buf + req->buf_len, sizeof(req->buf) - req->buf_len)) == -1 
            && errno == EINTR)
            ; 
        
        if (nread == 0) {
            return REQ_EOF;
        }
        if (nread < 0) {
            return REQ_IO_ERR;
        }

        req->prev_buf_len = req->buf_len;
        req->buf_len += nread;

        // parse the request
        req->num_headers = sizeof(req->headers) / sizeof(req->headers[0]); 

        req->nparsed = phr_parse_request(req->buf, req->buf_len, 
            &req->method, &req->method_len,
            &req->path, &req->path_len,
            &req->minor_version,
            req->headers, &req->num_headers,
            req->prev_buf_len);

        if (req->nparsed > 0) {
            // successfully parsed the request
            return REQ_OK;
        } else if (req->nparsed == PICOHTTP_ERR) {
            return REQ_PARSE_ERR;
        } 
          
        // request is incomplete. continue the lopp
        assert(req->nparsed == PICOHTTP_CONT);

        if (req->buf_len == sizeof(req->buf)) {
            return REQ_TOO_LONG_ERR;
        }
    }
}

void *client_thread_start(void *arg) {
    int sock_fd = (int)(intptr_t)arg;
    assert(sock_fd > 0);

    http_request req = {0};
    req_status status = parse_request(sock_fd, &req);

    switch(status) {
    case REQ_OK: break;
    case REQ_PARSE_ERR: 
        log_warn("Failed to parse request from connection (probably syntax error)");
        goto out;
    case REQ_IO_ERR: 
        log_error("IO error while parsing request from connection: %s", strerror(errno));
        goto out;
    case REQ_EOF: 
        goto out;
    case REQ_TOO_LONG_ERR: 
        log_warn("Failed to parse request from connection: it is too long");
        goto out;
    }

    printf(">>>>> new request <<<<<<\n");
    printf("request is %d bytes long\n", req.nparsed);
    printf("method is %.*s\n", (int)req.method_len, req.method);
    printf("path is %.*s\n", (int)req.path_len, req.path);
    printf("HTTP version is 1.%d\n", req.minor_version);
    printf("headers:\n");
    for (size_t i = 0; i != req.num_headers; ++i) {
        printf("\t%.*s: %.*s\n", (int)req.headers[i].name_len, req.headers[i].name,
            (int)req.headers[i].value_len, req.headers[i].value);
    }
out:
    if (close(sock_fd) == -1) {
        log_warn("Failed to close socket (%d) for client: %s", sock_fd, strerror(errno));
    }
    log_info("Connection TODO closed");


    return NULL;
}