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

#include "proxy_defs.h"
#include "lib/picohttpparser.h"

_Thread_local char peer[INET6_ADDRSTRLEN + 8 /*port len*/];

#define CLIENT_REQUSET_BUF_SIZE 4096
#define CLIENT_RESPONSE_BUF_SIZE 8192
#define CLIENT_REQUEST_MAX_HEADERS 100
#define CLIENT_RESPONSE_MAX_HEADERS 100

#define PICOHTTP_ERR -1
#define PICOHTTP_CONT -2

// host: example.com or [::1]
#define HOST_FMT          "%s%s%s"
#define HOST_ARG(host)    (host_is_ipv6(host) ? "[" : ""), (host), (host_is_ipv6(host) ? "]" : "")

// host:port
#define ADDR_FMT              HOST_FMT ":%s"
#define ADDR_ARG(host, port)  HOST_ARG(host), (port)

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

typedef enum Status {
    STATUS_OK,
    STATUS_PARSE_ERR,
    STATUS_IO_ERR,
    STATUS_EOF,
    STATUS_TOO_LONG_ERR
} Status;

static Status recv_response(int sock_fd, Http_Response *resp) {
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
            return STATUS_OK;
        

        if (resp->nparsed == PICOHTTP_ERR)  
            return STATUS_PARSE_ERR;
        

        assert(resp->nparsed == PICOHTTP_CONT);

        if (resp->buf_len == sizeof(resp->buf)) 
            return STATUS_TOO_LONG_ERR;
    }
}

static Status recv_request(int sock_fd, Http_Request *req) {
    memset(req, 0, sizeof(*req)); // TODO: do i really nied it?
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
            return STATUS_OK;
        } else if (req->nparsed == PICOHTTP_ERR) {
            return STATUS_PARSE_ERR;
        } 
          
        // request is incomplete. continue the lopp
        assert(req->nparsed == PICOHTTP_CONT);

        if (req->buf_len == sizeof(req->buf)) {
            return STATUS_TOO_LONG_ERR;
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

    // author;
    const char *slash = memchr(p, '/', end - p);
    const char *auth_end = slash ? slash : end;

    // user:pass@
    const char *at = memchr(p, '@', auth_end - p); 
    if (at) {
        p = at + 1;
    }    

    const char *host_start = p, *host_end, *port_start = NULL; 
    if (p < auth_end && *p == '[') {    // for IPv6: [::1]:PORT
        host_start = p + 1;
        const char *rb = memchr(p, ']', auth_end - p);
        if(!rb) {
            return false;
        } 
        host_end = rb;

        if (rb + 1 < auth_end) {
            if (rb[1] != ':') {
                return false;
            }
            port_start = rb + 2;
        }
    } else {
        const char *colon = memchr(p, ':', auth_end - p);
        host_end = colon ? colon : auth_end;
        if (colon) port_start = colon + 1;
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
            return false;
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
    while (len > 0) {
        ssize_t nsend = send(sock_fd, buf, len, MSG_NOSIGNAL);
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
    
    return send_all(sock_fd, head, head_len);
}

static inline bool host_is_ipv6(const char *host) {
    return strchr(host, ':') != NULL;
}



// returns file descriptor of a new connection 
// if fails return -1 
static int connect_to_server(const Target *target) {
    struct addrinfo hint = {
        .ai_family = AF_UNSPEC, // IPv4 or IPv6
        .ai_socktype = SOCK_STREAM, // TCP
    };

    struct addrinfo *res;
    int err = getaddrinfo(target->host, target->port, &hint, &res);
    if (err) {
        plog_error(peer, "Failed to getaddrinfo(): %s", gai_strerror(err));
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

        plog_general(peer,
                    errno == ENETUNREACH  ? LEVEL_INFO : 
                    errno == ETIMEDOUT    ? LEVEL_INFO :
                    errno == ECONNREFUSED ? LEVEL_INFO : LEVEL_ERROR,
                    "Failed to connect to " ADDR_FMT " due to: %s",
                    ADDR_ARG(target->host, target->port), strerror(errno));



        if (close(fd) == -1) {
            plog_warn(peer, "Could not close socket for server connection: %s", strerror(errno));
        }
        fd = -1;
    }

    freeaddrinfo(res);
    return fd;
}

static void format_peer(int sock_fd, char *buf, size_t buf_len) {
    struct sockaddr s;
    socklen_t s_len = sizeof(s);

    if (getpeername(sock_fd, &s, &s_len) == -1) {
        log_error("Cannot get peer name from socket (%d): %s", sock_fd, strerror(errno));
        snprintf(buf, buf_len, "?unknown?");
        return;
    }

    char ip[INET6_ADDRSTRLEN];
    uint16_t port;

    if (s.sa_family == AF_INET) {
        struct sockaddr_in *sin = (struct sockaddr_in *)&s;
        inet_ntop(AF_INET, &sin->sin_addr, ip, sizeof(ip));
        port = ntohs(sin->sin_port);
    } else if (s.sa_family == AF_INET6) {
        struct sockaddr_in6 *sin6 = (struct sockaddr_in6 *)&s;
        inet_ntop(AF_INET6, &sin6, ip, sizeof(ip));
        port = ntohs(sin6->sin6_port);
    } else {
        log_error("unknown socket family: %d", s.sa_family);
        snprintf(buf, buf_len, "?unknown_family?");
        return;
    }
    snprintf(buf, buf_len, "%s:%u", ip, port);
}

// TODO: reuse 1 buffer for requset, send and response. not 3 separate buffers 
void *client_thread_start(void *arg) {
    int sock_fd = (int)(intptr_t)arg;
    assert(sock_fd > 0);
    char out[4096];

    format_peer(sock_fd, peer, sizeof(peer));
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

    Target target;
    if (!parse_target(req.path, req.path_len, &target)) {
        plog_warn(peer, "Failed to parse url: %.*s", 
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
            // if server has something more 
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

    return NULL;
}