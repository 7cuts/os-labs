#ifndef TARGET_H
#define TARGET_H

#include <stddef.h>

typedef struct Target {
    char host[256];
    char port[8];
    char path[2048];
} Target;


bool parse_target(const char *url, size_t len, Target *t);

#endif