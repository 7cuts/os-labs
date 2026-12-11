#include <errno.h>
#include <string.h>
#include <unistd.h>

#include "request_response.h"
#include "log.h"

#define PICOHTTP_ERR -1
#define PICOHTTP_CONT -2

Status recv_response(int sock_fd, Http_Response *resp) {
    memset(resp, 0, sizeof(*resp)); // TODO: do i really need it?
    resp->num_headers = CLIENT_RESPONSE_MAX_HEADERS; // phr_parse_response accept this as in-out param

    for (;;) {
        ssize_t nread;
        while ((nread = read(sock_fd, resp->buf + resp->buf_len, sizeof(resp->buf) - resp->buf_len)) == -1
            && errno == EINTR)
            ;

        if (nread == 0)
            return STATUS_EOF;

        if (nread < 0)
            return STATUS_IO_ERR;


        resp->prev_buf_len = resp->buf_len;
        resp->buf_len += nread;

        resp->nparsed = phr_parse_response(resp->buf, resp->buf_len,
            &resp->minor_version,
            &resp->status_code,
            &resp->msg, &resp->msg_len,
            resp->headers, &resp->num_headers, resp->prev_buf_len);

        if (resp->nparsed > 0)
            return STATUS_SUCCESS;


        if (resp->nparsed == PICOHTTP_ERR)
            return STATUS_PARSE_ERR;


        if(resp->nparsed != PICOHTTP_CONT) {
            log_fatal("Unknown PICOHTTP erorr: %d", resp->nparsed);
        }

        if (resp->buf_len == sizeof(resp->buf))
            return STATUS_TOO_LONG_ERR;
    }
}
