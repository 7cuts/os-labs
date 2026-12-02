#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netdb.h>
#include <unistd.h>

#include "proxy_defs.h"
#include "lib/picohttpparser.h"

#define CLIENT_HANDLER_BUF_SIZE 4096

#define PICOHTTP_ERR -1
#define PICOHTTP_CONT -2

typedef struct http_request {
    int         nparsed;
    int         minor_version;
    char        buf[4096];
    const char *method;
    const char *path;
    size_t      buf_len; 
    size_t prev_buf_len;
    size_t      method_len;
    size_t      path_len;
    struct phr_header headers[100];
    size_t      num_headers;
} Http_Request;

typedef enum req_status {
    REQ_OK,
    REQ_PARSE_ERR,
    REQ_IO_ERR,
    REQ_EOF,
    REQ_TOO_LONG_ERR
} Req_Status;

static Req_Status parse_request(int sock_fd, Http_Request *req) {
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

typedef struct target {
    char host[256];
    char port[8];
    char path[2048];
} Target;

// simple url parser. may be it can produce more good errors
// but i do not have time to do it right now...
static bool parse_target(const char *url, size_t len, Target *t) {
    const char scheme[] = "http://";
    const size_t scheme_len = sizeof(scheme) - 1;

    if (len <= scheme_len 
        || strncasecmp(url, scheme, len < scheme_len ? len : scheme_len) != 0) {
        return false;
    }

    const char *p = url + scheme_len;
    const char *end = url + len;

    // authority
    const char *slash = memchr(p, '/', end - p);
    const char *auth_end = slash ? slash : end;

    // user:pass@
    const char *at = memchr(p, '@', auth_end - p); 
    if (at) {
        p = at + 1;
    }    

    const char *host_start, *host_end, *port_start, *port_end;
    if (p < auth_end && *p == '[') {
        host_start = p + 1;
        const char *rb = memchr(p, ']', auth_end - p);
        if(!rb) {
            return -1;
        } 
        host_end = rb;

        if (rb + 1 < auth_end) {
            if (rb[1] != ':') {
                return -1;
            }
            port_start = rb + 2;
        }
    } else {
        const char *colon = memchr(p, ':', auth_end - p);
        host_end = colon ? colon : auth_end;
    }

    size_t host_len = host_end - host_start;
    if (host_len == 0 || host_len >= sizeof(t->host)) {
        return false;
    }

    memcpy(t->host, host_start, host_len);
    t->host[host_len] = '\0';

    if (port_start && port_start < auth_end) {
        size_t port_len = auth_end - port_start;
        if (port_len >= sizeof(t->port)) {
            return -1;
        }
     
        memcpy(t->port, port_start, port_len);
        t->port[port_len] = '\0';

        for (size_t i = 0; i < port_len; i++) {
            if (t->port[i] < '0' || t->port[i] > '9') {
               return false;
            }
        }
    } else {
        strcpy(t->port, "80");
    }

    if (slash) {
        size_t path_len = end - slash;
        if (path_len >= sizeof(t->path)) {
            return false;
        }
        memcpy(t->path, slash, path_len);
        t->path[path_len] = '\0';
    } else {
        assert(sizeof(t->path) > 30); // idk why 30. just some not so small number...
        t->path[0] = '/';
        t->path[1] = '\0';
    }

    return true;
}

static inline bool is_get_method(const char *method, size_t method_len) {
    return (method_len == 3 && strncmp(method, "GET", 3) == 0);
}

// 0 on success
// -1 and errno is set on error
static int send_all(int sock_fd, const char *buf, size_t len) {
    for(ssize_t nsend; len > 0; buf += nsend, len-=nsend) {
        nsend = send(sock_fd, buf, len, MSG_NOSIGNAL);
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
static int send_error(int sock_fd, int code, const char *reason) {
    char head[256];
    int head_len = snprintf(head, sizeof(head), 
        "HTTP/1.0 %d %s\r\n"
        "Content-Length: 0\r\n"
        "Connection: close\r\n"
        "\r\n",
        code, reason);
    send_all(sock_fd, head, head_len);
}

// returns file descriptor of a new connection 
// if fails return -1 
static int connect_to_server(int sock_fd, const Http_Request *req, const Target *target) {
    if (!is_get_method(req->method, req->method_len)) {
        // send 501 to client
        send_error(sock_fd, 501, "Not implemented");
        return -1;
    }


    struct addrinfo hint = {
        .ai_family = AF_UNSPEC, // IPv4 or IPv6
        .ai_socktype = SOCK_STREAM, // TCP
    };

    struct addrinfo *res;
    int err = getaddrinfo(target.host, target.port, &hint, &res);
    if (err) {
        log_error("Failed to getaddrinfo(): %s", gai_strerror(errno));
        return -1;
    }

    int fd = -1;
    for (struct addrinfo *ptr = res; ptr != NULL; ptr = ptr->ai_next) {
        fd = socket(ptr->ai_family, ptr->ai_socktype, ptr->ai_protocol);

        if (fd == -1) {
            continue;
        }

        err = connect(fd, ptr->ai_addr, ptr->ai_addrlen);
        if (err == 0) {
            break;
        } 

        log_error("Could not create socket for connection to server: %s. May by out of socket limit?", strerror(errno));

        if (close(fd) == -1) {
            log_warn("Could not to close socket for server connection: %s", strerror(errno));
        }
        fd = -1;
    }

    freeaddrinfo(res);
    return fd;
}



    
    // 1. parse path, server and optionally port
    // 2. check if we using GET method. otherwise return 501 (Not Implemented)
    // 3. getaddrinfo() -> connect() to server 
    // 4. GET /path HTTP/1.0. 
    //    
    //    Host: host name
    //    Connection: close
    // 5. Read response and immediately send it to client
    // 6. Close outgoing socket and return.


void *client_thread_start(void *arg) {
    int sock_fd = (int)(intptr_t)arg;
    assert(sock_fd > 0);
    char out[4096];

    Http_Request req = {0};
    Req_Status status = parse_request(sock_fd, &req);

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

    Target target;
    if (!parse_target(req.path, req.path_len, &target)) {
        log_warn("Failed to parse target from url: %.*s", 
            (int)req.path_len, req.path);
        return NULL;
    }

    int serv_fd = connect_to_server(sock_fd, &req, &target);
    if (serv_fd == -1) {
        log_error("Failed to connect to server!");
        goto out;
    }


    int out_len = snprintf(out, sizeof(out),
        "GET %s HTTP/1.0\r\n"
        "Host: %s:%s\r\n"
        "Connection: close\r\n"
        "\r\n",
        target.path, target.host, target.port); 
    
        if (send_all(sock_fd, out, out_len) == -1) {
            log_warn("Failed to send request to %s: %s", target.host, strerror(errno));
            send_error(sock_fd, 502, "Bad Gateway");
            close(serv_fd);
        }
        // wait response here...

out:
    if (close(sock_fd) == -1) {
        log_warn("Failed to close socket (%d) for client: %s", sock_fd, strerror(errno));
    }
    log_info("Connection TODO closed");


    return NULL;
}