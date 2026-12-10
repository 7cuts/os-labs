#include <ctype.h>
#include <errno.h>
#include <getopt.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "cache.h"
#include "master.h"
#include "proxy_defs.h"
#include "log.h"
#include "listen.h"
#include "gc.h"

#define DEFAULT_CACHE_SIZE ((size_t)128 * 1024 * 1024)
#define MIN_CACHE_BLOCKS   10
#define MIN_CACHE_SIZE     ((size_t)MIN_CACHE_BLOCKS * CACHE_BLOCK_SIZE)

extern void *cache_monitor_thread(void *arg);

static void print_usage(FILE *out, const char *prog) {
    fprintf(out,
            "Usage: %s [--cache-size SIZE[K|M|G]]\n"
            "  --cache-size  cache size, default unit is M (default: %zuM, min: %zu bytes)\n"
            "  -h, --help    show this help\n",
            prog,
            DEFAULT_CACHE_SIZE / (1024 * 1024),
            MIN_CACHE_SIZE);
}

static bool parse_size(const char *str, size_t *out) {
    if (!isdigit((unsigned char)str[0])) {
        return false;
    }

    char *end = nullptr;
    errno = 0;
    unsigned long long value = strtoull(str, &end, 10);
    if (errno != 0) {
        return false;
    }

    size_t multiplier = 1024 * 1024;
    if (*end != '\0') {
        switch (toupper((unsigned char)*end)) {
            case 'K': multiplier = 1024; break;
            case 'M': multiplier = 1024 * 1024; break;
            case 'G': multiplier = 1024 * 1024 * 1024; break;
            default: return false;
        }
        if (end[1] != '\0') {
            return false;
        }
    }

    if (value > SIZE_MAX / multiplier) {
        return false;
    }

    *out = (size_t)value * multiplier;
    return true;
}

int main(int argc, char **argv) {
    size_t cache_size = DEFAULT_CACHE_SIZE;

    static const struct option long_options[] = {
        {"cache-size", required_argument, nullptr, 'c'},
        {"help",       no_argument,       nullptr, 'h'},
        {nullptr,      0,                 nullptr, 0},
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "h", long_options, nullptr)) != -1) {
        switch (opt) {
            case 'c':
                if (!parse_size(optarg, &cache_size)) {
                    fprintf(stderr, "ERROR: invalid cache size: '%s'\n", optarg);
                    return 1;
                }
                break;
            case 'h':
                print_usage(stdout, argv[0]);
                return 0;
            default:
                print_usage(stderr, argv[0]);
                return 1;
        }
    }

    if (optind < argc) {
        fprintf(stderr, "ERROR: unexpected argument: '%s'\n", argv[optind]);
        print_usage(stderr, argv[0]);
        return 1;
    }

    if (cache_size < MIN_CACHE_SIZE) {
        fprintf(stderr, "ERROR: cache size must be at least %d blocks (%zu bytes)\n",
                MIN_CACHE_BLOCKS, MIN_CACHE_SIZE);
        return 1;
    }

    if (errno = 0, log_init(nullptr /* to stderr*/) == false) {
        fprintf(stderr, "ERROR: failed to init logger. errno = %s\n", strerror(errno));
        return 1;
    }


    master_init(); // master thread should be the first inited thread
    gc_init(cache_size);
    listen_init(SOMAXCONN);

    master_wait_threads();

    cache_destroy();

    return 0;
}
