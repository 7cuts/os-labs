#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>

#include "log.h"

#include "target.h"

// simple url parser. may be it can produce more good errors
// but i do not have time to do it right now...
bool parse_target(const char *url, size_t len, Http_Request_Target *t) {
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

    const char *host_start = p, *host_end, *port_start = nullptr; 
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
        if (sizeof(t->path) < 30) {
            log_fatal("buf for path is too small");
        }
        t->path[0] = '/';
        t->path[1] = '\0';
    }

    return true;
}