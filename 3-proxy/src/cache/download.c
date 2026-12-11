#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <unistd.h>
#include "cache.h"
#include "shutdown_watcher.h"
#include "entry.h"
#include "listen.h"
#include "send.h"
#include "request_response.h"
#include "gc.h"


static int connect_to_server(const Http_Request_Target *target);
static void entry_publish(Cache_Entry *e, size_t added, Cache_Entry_State st);
static void entry_fail(Cache_Entry *e);
static int send_request(int fd, const Http_Request_Target *target);
static ssize_t get_content_length(const Http_Response *resp);


void download_cache_entry(Cache_Entry *e) {
    Conn conn;
    int fd = connect_to_server(&e->target);
    if (fd == -1) {
        entry_fail(e);
        return;
    }

    shutdown_watcher_conn_add(&conn, fd);

    if (send_request(fd, &e->target) == -1)
        goto fail;

    Http_Response resp;
    Status status = recv_response(fd, &resp);
    if (status != STATUS_SUCCESS) {
        log_warn("Bad response from %s (status %d)", e->target.host, status);
        goto fail;
    }

    if (resp.status_code != 200) {
        log_debug("Do not cache response because got status NOT OK status code: %d", resp.status_code);
        // hide it from hash table but let client receive it.
        entry_remove(e);
    }

    ssize_t expected = get_content_length(&resp);

    if (expected > gc_memory_limit()) {
        log_error("Server response is too big to fit in cache");
        goto fail; // TODO: may be set CACHE_ENTRY_TOO_BIG
    }

    size_t received = resp.buf_len - resp.nparsed;   // body bytes

    static_assert(sizeof(resp.buf) <= CACHE_BLOCK_SIZE);
    resp.buf[7] = '0'; // HTTP/1.x -> HTTP/1.0

    Cache_Block *cur = e->blk_head;
    size_t used = resp.buf_len;
    memcpy(cur->data, resp.buf, used);
    entry_publish(e, used, CACHE_ENTRY_IN_PROGRESS);

    for (;;) {
        if (used == CACHE_BLOCK_SIZE) {
            Cache_Block *next = gc_alloc(sizeof(*next), true /* may block */);
            if (!next) {
                log_error("Failed to allocate memory for request: " ADDR_FMT "%s", ADDR_ARG(e->target.host, e->target.port), e->target.path);
                goto fail;
            }
            cur->next = next;
            cur = next;
            used = 0;
        }

        ssize_t n = read(fd, cur->data + used, CACHE_BLOCK_SIZE - used);
        if (n == -1 && errno == EINTR)
            continue;
        if (n == -1) {
            log_error("Failed to read from %s: %s", e->target.host, strerror(errno));
            goto fail;
        }
        if (n == 0)
            break;

        used += n;
        received += n;
        entry_publish(e, n, CACHE_ENTRY_IN_PROGRESS);
    }

    if (shutdown_wathcer_stopping()) {
        goto fail;
    }

    if (expected >= 0 && received != (size_t)expected) {
        log_warn("Got more then `Content-Length` in response from " ADDR_FMT ": %zu of %zd bytes",
                  ADDR_ARG(e->target.host, e->target.port), received, expected);
        goto fail;
    }

    entry_publish(e, 0, CACHE_ENTRY_FINISHED);
    goto out;

fail:
    entry_fail(e);
out:
    shutdown_watcher_conn_remove(&conn);
    if (close(fd) == -1)
        log_warn("Failed to close server socket: %s", strerror(errno));
    else
        listener_wake();
}

// returns file descriptor of a new connection
// if fails return -1
static int connect_to_server(const Http_Request_Target *target) {

    struct addrinfo hint = {
        .ai_family = AF_UNSPEC, // IPv4 or IPv6
        .ai_socktype = SOCK_STREAM, // TCP
    };

    struct addrinfo *res;
    int err = getaddrinfo(target->host, target->port, &hint, &res);
    if (err) {
        log_warn("Failed to getaddrinfo(): %s", gai_strerror(err));
        return -1;
    }

    int fd = -1;
    for (struct addrinfo *ptr = res; ptr != nullptr; ptr = ptr->ai_next) {
        fd = socket(ptr->ai_family, ptr->ai_socktype, ptr->ai_protocol);

        if (fd == -1) {
            log_warn("Failed to create socket while connecting to server");
            continue;
        }

        if (errno == EMFILE || errno == ENFILE) {
            log_warn("Failed to create socket: %s", strerror(errno));
        }

        err = connect(fd, ptr->ai_addr, ptr->ai_addrlen);
        if (err == 0) {
            break;
        }

        if (close(fd) == -1) {
            log_warn("Could not close socket for server connection: %s", strerror(errno));
        } else {
            listener_wake();
        }
        fd = -1;
    }

    if (err)  {
        log_general(errno == ENETUNREACH  ? LEVEL_WARN :
                errno == ETIMEDOUT    ? LEVEL_WARN :
                errno == ECONNREFUSED ? LEVEL_WARN : LEVEL_ERROR,
                "Failed to connect to " ADDR_FMT " due to: %s",
                ADDR_ARG(target->host, target->port), strerror(errno));
    }

    freeaddrinfo(res);
    return fd;
}

static void entry_publish(Cache_Entry *e, size_t added, Cache_Entry_State st) {
        MUTEX_CHECKED_LOCK(&e->mutex);

        e->size += added;
        e->state = st;

        MUTEX_CHECKED_UNLOCK(&e->mutex);

        pthread_cond_broadcast(&e->entry_changed);
}

static void entry_fail(Cache_Entry *e) {
    entry_remove(e);
    entry_publish(e, 0, CACHE_ENTRY_FAILED);
}

static int send_request(int fd, const Http_Request_Target *target) {
    char out[CLIENT_REQUSET_BUF_SIZE];
    int len = snprintf(out, sizeof(out),
        "GET %s HTTP/1.0\r\n"
        "Host: " ADDR_FMT "\r\n"
        "Connection: close\r\n"
        "\r\n",
        target->path, ADDR_ARG(target->host, target->port));

    if (len < 0 || (size_t)len >= sizeof(out)) {
        log_error("Request to %s is too big", target->host);
        return -1;
    }
    if (send_all(fd, out, len) == -1) {
        log_error("Failed to send request to %s: %s", target->host, strerror(errno));
        return -1;
    }
    return 0;
}


// -1 if no Content-Length header or it is incorrect
static ssize_t get_content_length(const Http_Response *resp) {
    for (size_t i = 0; i < resp->num_headers; i++) {
        const struct phr_header *h = &resp->headers[i];

        if (h->name_len != 14 || strncasecmp(h->name, "Content-Length", 14) != 0)
            continue;

        char tmp[32];
        if (h->value_len == 0 || h->value_len >= sizeof(tmp))
            return -1;
        memcpy(tmp, h->value, h->value_len);
        tmp[h->value_len] = '\0';

        char *end;
        errno = 0;
        long long v = strtoll(tmp, &end, 10);
        static_assert(sizeof(ssize_t) == sizeof(v));

        return (errno || *end != '\0' || v < 0) ? -1 : v;
    }
    return -1;
}
