#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "proxy_defs.h"

#include "log.h"
#include "listen.h"

int main(int argc, char **argv) {

    if (errno = 0, log_init(nullptr /* to stderr*/) == false) {
        fprintf(stderr, "ERROR: failed to init logger. errrno = %s", strerror(errno));
        return 1;
    }

    int backlog_size = 20;
    listen_thread_start((void*)(intptr_t)backlog_size);
    
    return 0;
}
