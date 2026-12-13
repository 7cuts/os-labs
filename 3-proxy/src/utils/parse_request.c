
#include <errno.h>
#include <string.h>
#include <unistd.h>

#include "request_response.h"
#include "log.h"

#define PICOHTTP_ERR -1
#define PICOHTTP_CONT -2

Status recv_request(int sock_fd, Http_Request *req) {
    memset(req, 0, sizeof(*req)); // it is for the hashing purposes. может быть я уже делаю это где-то но мне лень смотреть
    ssize_t nread;
    for (;;) {
        // read the requeset
        while ((nread = read(sock_fd, req->buf + req->buf_len, sizeof(req->buf) - req->buf_len)) == -1
            && errno == EINTR)
            ;

        if (nread == 0) {
            return STATUS_EOF;
        }
        if (nread < 0) {
            return STATUS_IO_ERR;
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
            return STATUS_SUCCESS;
        } else if (req->nparsed == PICOHTTP_ERR) {
            return STATUS_PARSE_ERR;
        }
        // request is incomplete. continue the lopp

        if(req->nparsed != PICOHTTP_CONT) {
            log_fatal("Unknown PICOHTTP erorr: %d", req->nparsed);
        }

        if (req->buf_len == sizeof(req->buf)) {
            return STATUS_TOO_LONG_ERR;
        }
    }
}
