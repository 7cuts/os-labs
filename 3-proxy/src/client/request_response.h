#ifndef REQUEST_RESPONSE_H
#define REQUEST_RESPONSE_H

#include <stddef.h>

#include "../proxy_defs.h"
#include "../parser/picohttpparser.h"

typedef enum Status {
    STATUS_OK,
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
    int         nparsed; // status, headers, 2 empty strings
    int         minor_version;
    int         status_code;

    char        buf[CLIENT_RESPONSE_BUF_SIZE];
    size_t      buf_len;
    size_t      prev_buf_len;

    const char  *msg; // points into buf
    size_t      msg_len;

    struct phr_header headers[CLIENT_RESPONSE_MAX_HEADERS];
    size_t      num_headers;

} Http_Response;


Status recv_response(int sock_fd, Http_Response *resp);
Status recv_request(int sock_fd, Http_Request *req);


#endif