#ifndef PROXY_DEFS_H
#define PROXY_DEFS_H

#include <stdbool.h>
#include <string.h>


#define CLIENT_REQUSET_BUF_SIZE 4096
#define CLIENT_RESPONSE_BUF_SIZE 8192
#define CLIENT_REQUEST_MAX_HEADERS 100
#define CLIENT_RESPONSE_MAX_HEADERS 100

#define CACHE_BLOCK_SIZE 1024

// for printf: print example.com or [::1]

static inline bool host_is_ipv6(const char *host) {
    return strchr(host, ':') != nullptr;
}

#define HOST_FMT          "%s%s%s"
#define HOST_ARG(host)    (host_is_ipv6(host) ? "[" : ""), (host), (host_is_ipv6(host) ? "]" : "")
// host:port
#define ADDR_FMT              HOST_FMT ":%s"
#define ADDR_ARG(host, port)  HOST_ARG(host), (port)



#endif // PROXY_DEFS_H