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
#include "shutdown_watcher.h"
#include "proxy_defs.h"
#include "log.h"
#include "listen.h"
#include "gc.h"

#define DEFAULT_CACHE_SIZE ((size_t)512 * 1024 * 1024)
#define MIN_CACHE_BLOCKS   30
#define MIN_CACHE_SIZE     ((size_t)MIN_CACHE_BLOCKS * CACHE_BLOCK_SIZE)
#define DEFAULT_PORT 8080

extern void *cache_monitor_thread(void *arg);

static void print_usage(FILE *out, const char *prog) {
    fprintf(out,
            "Usage: %s [-p PORT] [--cache-size SIZE[K|M|G]]\n"
            "  -p, --port    port to listen on, 1..65535 (default: %d)\n"
            "  --cache-size  cache size, default unit is M (default: %zuM, min: %zu bytes)\n"
            "  -h, --help    show this help\n",
            prog,
            DEFAULT_PORT,
            DEFAULT_CACHE_SIZE / (1024 * 1024),
            MIN_CACHE_SIZE);
}

static bool parse_port(const char *str, uint16_t *out) {
    if (!isdigit((unsigned char)str[0])) {
        return false;
    }

    char *end = nullptr;
    errno = 0;
    unsigned long value = strtoul(str, &end, 10);
    if (errno != 0 || *end != '\0' || value == 0 || value > UINT16_MAX) {
        return false;
    }

    *out = (uint16_t)value;
    return true;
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

    if (errno = 0, log_init(nullptr /* to stderr*/) == false) {
        log_error("failed to init logger. errno = %s", strerror(errno));
        return 1;
    }

    size_t cache_size = 0;
    uint16_t port = DEFAULT_PORT;

    static const struct option long_options[] = {
        {"cache-size", required_argument, nullptr, 'c'},
        {"help",       no_argument,       nullptr, 'h'},
        {"port",       required_argument, nullptr, 'p'},
        {nullptr,      0,                 nullptr, 0},
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "h", long_options, nullptr)) != -1) {
        switch (opt) {
            case 'c':
                if (!parse_size(optarg, &cache_size)) {
                    log_error("invalid cache size: '%s'", optarg);
                    return 1;
                }
                break;
            case 'p':
                if (!parse_port(optarg, &port)) {
                    log_error("invalid port: '%s'", optarg);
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

    if (cache_size == 0) {
         cache_size = DEFAULT_CACHE_SIZE;
         log_info("Using defaule cache size: %.2f MB", (float) cache_size / 1024 / 1024 );
    }

    if (optind < argc) {
        log_error("unexpected argument: '%s'", argv[optind]);
        print_usage(stderr, argv[0]);
        return 1;
    }

    if (cache_size < MIN_CACHE_SIZE) {
        log_error("cache size must be at least %d blocks (%zu bytes)",
                MIN_CACHE_BLOCKS, MIN_CACHE_SIZE);
        return 1;
    }



    shutdown_watcher_init(); // master thread should be the first inited thread
    gc_init(cache_size);
    listen_init(port, SOMAXCONN);

    shutdown_watcher_wait_threads();

    cache_destroy();

    return 0;
}
