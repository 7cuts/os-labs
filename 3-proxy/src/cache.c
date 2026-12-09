#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <netinet/in.h>
#include <unistd.h>

#include "proxy_defs.h"
#include "cache.h"
#include "log.h"
#include "send.h"
#include "request_response.h"
#include "uthash.h"

pthread_rwlock_t hashmap_lock = PTHREAD_RWLOCK_INITIALIZER;
Cache_Entry *hashmap = nullptr;

static void entry_destroy(Cache_Entry *e) {
    for (Cache_Block *b = e->block, *next; b; b = next) {
        next = b->next;
        free(b);
    }
    pthread_cond_destroy(&e->data_available);
    int err = pthread_mutex_destroy(&e->mutex);
    if (err) log_fatal("pthread_mutex_destroy() failed: %s:", strerror(err));
    free(e);
}

static Cache_Entry *entry_create(const Http_Request_Target *target) {
    Cache_Entry *e = calloc(1, sizeof(*e));
    if (!e)
        return nullptr;

    e->block = calloc(1, sizeof(*e->block));
    if (!e->block) {
        free(e);
        return nullptr;
    }

    pthread_mutex_init(&e->mutex, NULL);
    pthread_cond_init(&e->data_available, NULL);
    e->target = *target;
    e->state = CACHE_ENTRY_IN_PROGRESS;
    e->refcnt = 2;  // client and fetching thread
    return e;
}


// returns file descriptor of a new connection 
// if fails return -1 
static int connect_to_server(const Http_Request_Target *target) {
    char peer[INET6_ADDRSTRLEN + 8 /* port*/];
    snprintf(peer, sizeof(peer), ADDR_FMT, ADDR_ARG(target->host, target->port));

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
    for (struct addrinfo *ptr = res; ptr != nullptr; ptr = ptr->ai_next) {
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

// DO NOT free entry after removing it from hash.
// There is a chance that some other threads using 
// entry right now. When we delete it, we make it 
// unreachable for other threads that want to HASH_FIND it. 
// 
// Entry could be freed in 3 cases:
//   1) Nobody have seen entry yet. (i.e. it hasn't been published)
//   2) GC holds the lock, and it founds that entry->refcnt == 0
//   3) Last reader notices then --entrt->refcnt == 0 && !entry->in_map.
//      That means even a GC does not know about this entry. Probably it was
//      removed due to error. (check the entry->state)
//   4) i am not sure about it... but maybe we shuould do something special when
//      proxy is terminating ...
static void entry_remove(Cache_Entry *e) {
    pthread_rwlock_wrlock(&hashmap_lock);
    if (e->in_map) {
        HASH_DEL(hashmap, e);
        e->in_map = false;
    }
    pthread_rwlock_unlock(&hashmap_lock);
}

static void entry_publish(Cache_Entry *e, size_t added, Cache_Entry_State st) {
        int err = pthread_mutex_lock(&e->mutex);
        if (err) log_fatal("pthread_mutex_lock() failed: %s", strerror(err));

        e->size += added;
        e->state = st;

        err = pthread_mutex_unlock(&e->mutex);
        if (err) log_fatal("pthread_mutex_unlock() failed: %s", strerror(err));

        pthread_cond_broadcast(&e->data_available);
}

static void entry_fail(Cache_Entry *e) {
    entry_remove(e);
    entry_publish(e, 0, CACHE_ENTRY_FAILED);
}

// -1, если заголовка нет или он некорректен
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

static void download(Cache_Entry *e) {
    int fd = connect_to_server(&e->target);
    if (fd == -1) {
        entry_fail(e);
        return;
    }

    if (send_request(fd, &e->target) == -1)
        goto fail;

    Http_Response resp;
    Status status = recv_response(fd, &resp);
    if (status != STATUS_SUCCESS) {
        log_error("Bad response from %s (status %d)", e->target.host, status);
        goto fail;
    }

    if (resp.status_code != 200) {
        // somebody is still waiting but do not cache this answer
        entry_remove(e);
    }

    ssize_t expected = get_content_length(&resp);
    size_t received = resp.buf_len - resp.nparsed;   // body bytes

    static_assert(sizeof(resp.buf) <= CACHE_BLOCK_SIZE);
    resp.buf[7] = '0'; // HTTP/1.x -> HTTP/1.0

    Cache_Block *cur = e->block;
    size_t blk_offset = resp.buf_len;                      
    memcpy(cur->data, resp.buf, blk_offset);
    entry_publish(e, blk_offset, CACHE_ENTRY_IN_PROGRESS);

    for (;;) {
        if (blk_offset == CACHE_BLOCK_SIZE) {
            Cache_Block *next = calloc(1, sizeof(*next));
            if (!next) {
                log_error("Failed to allocate cache block");
                goto fail;
            }
            cur->next = next;
            cur = next;
            blk_offset = 0;
        }

        ssize_t n = read(fd, cur->data + blk_offset, CACHE_BLOCK_SIZE - blk_offset);
        if (n == -1 && errno == EINTR)
            continue;
        if (n == -1) {
            log_error("Failed to read from %s: %s", e->target.host, strerror(errno));
            goto fail;
        }
        if (n == 0)
            break;

        blk_offset += n;
        received += n;
        entry_publish(e, n, CACHE_ENTRY_IN_PROGRESS);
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
    if (close(fd) == -1)
        log_warn("Failed to close server socket: %s", strerror(errno));
}

static void *fetch_thread_start(void *arg) {
    Cache_Entry *entry = arg;
    download(entry);
    entry_release(entry);
    return NULL;
}

Cache_Entry *fetch(const Http_Request_Target *target) {
    Cache_Entry *entry; 

    pthread_rwlock_wrlock(&hashmap_lock);

    HASH_FIND(hh, hashmap, target, sizeof(*target), entry);

    if (entry) {
        entry->refcnt++;
        goto out;
    }


    entry = entry_create(target);
    if (!entry) {
        goto out;
    }


    pthread_t thread;
    int err = pthread_create(&thread, NULL, fetch_thread_start, entry);

    if (err) {
        log_error("Could not create new thread: %s", strerror(err));
        entry_destroy(entry); // nobody have seen the entry yet
        entry = nullptr;
        goto out;
    }
    pthread_detach(thread);


    HASH_ADD(hh, hashmap, target, sizeof(entry->target), entry);

out:
    pthread_rwlock_unlock(&hashmap_lock);
    return entry;
}



void entry_release(Cache_Entry *e) {
    pthread_rwlock_wrlock(&hashmap_lock);
    bool destroy = --e->refcnt == 0 && !e->in_map;
    pthread_rwlock_unlock(&hashmap_lock);

    if (destroy)
        entry_destroy(e);
}

