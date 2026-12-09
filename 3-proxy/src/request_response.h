#ifndef REQUEST_RESPONSE_H
#define REQUEST_RESPONSE_H

#include <stddef.h>

#include "proxy_defs.h"
#include "parser/picohttpparser.h"

typedef enum Status {
    STATUS_SUCCESS,
    STATUS_PARSE_ERR,
    STATUS_IO_ERR,
    STATUS_EOF,
    STATUS_TOO_LONG_ERR
} Status;


typedef struct Http_Request {
    int         nparsed;
    int         minor_version;

    char        buf[CLIENT_REQUSET_BUF_SIZE];
    size_t      buf_len; 
    size_t      prev_buf_len;

    const char *method; // points into buf
    size_t      method_len;

    const char *path;   // points into buf
    size_t      path_len;

    struct phr_header headers[CLIENT_REQUEST_MAX_HEADERS];
    size_t      num_headers;
} Http_Request;

typedef struct Http_Response {
    // status, headers, 2 empty strings. buf + nparsed is the start of a body
    int         nparsed; 
    int         minor_version;
    int         status_code;

    char        buf[CACHE_BLOCK_SIZE];
    size_t      buf_len;
    size_t      prev_buf_len;

    const char  *msg; // points into buf
    size_t      msg_len;

    struct phr_header headers[CLIENT_RESPONSE_MAX_HEADERS]; // data also points to buf
    size_t      num_headers;

} Http_Response;


Status recv_response(int sock_fd, Http_Response *resp);
Status recv_request(int sock_fd, Http_Request *req);


#endif