#ifndef TARGET_H
#define TARGET_H

#include <stddef.h>

typedef struct Http_Request_Target {
    char host[256];
    char port[8];
    char path[2048];
} Http_Request_Target;


bool parse_target(const char *url, size_t len, Http_Request_Target *t);

#endif