#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <time.h>
#include <netdb.h>
#include <netinet/in.h>
#include <unistd.h>
#include "proxy_defs.h"
#include "gc.h"
#include "cache.h"
#include "log.h"
#include "send.h"
#include "request_response.h"
#include "master.h"
#include "listen.h"

// for more info: https://troydhanson.github.io/uthash/userguide.html -> "Out of memory" section
// Если у HASH_ADD не получится саллоцировать память под свои внутренние нужды,
// то он не упадёт с ошибкой, а выполнит `uthash_nonfatal_oom(elt)`. В данном случае,
// в Cache_Etry будет выставлен флажок OOM. Сама entry аллоцирована, но для добавления её в хэш-таблицу
// памяти не хватило
#define HASH_NONFATAL_OOM 1
#define uthash_nonfatal_oom(elt) ((elt)->oom = true)
#include "uthash.h"

pthread_mutex_t cache_lock = PTHREAD_ERRORCHECK_MUTEX_INITIALIZER_NP;
Cache_Entry *hashmap = nullptr;

typedef struct {
    Cache_Entry *head;
    Cache_Entry *tail;
} LRU_List;

LRU_List lru;

static void lru_remove(Cache_Entry *e) {
    if (e->lru_prev) e->lru_prev->lru_next = e->lru_next;
    else         lru.head = e->lru_next;

    if (e->lru_next) e->lru_next->lru_prev = e->lru_prev;
    else         lru.tail = e->lru_prev;

    e->lru_prev = e->lru_next = nullptr;
}

static void lru_prepend(Cache_Entry *e) {
    assert(e->lru_prev == nullptr && e->lru_next == nullptr);

    e->lru_next = lru.head;
    if (lru.head) lru.head->lru_prev = e;
    if (!lru.head) lru.tail = e;

    lru.head = e;
}

// caller should acquire the cache lock
static void lru_touch(Cache_Entry *e) {
    lru_remove(e);
    lru_prepend(e);
}

static const char *entry_state2str(Cache_Entry_State state) {
    switch (state) {
    case CACHE_ENTRY_IN_PROGRESS: return "in progress";
    case CACHE_ENTRY_FINISHED:    return "finished";
    case CACHE_ENTRY_FAILED:      return "failed";
    case CACHE_ENTRY_NOT_200:     return "not 200";
    default: return "unknown";
    }
}


static void entry_destroy(Cache_Entry *e) {
    for (Cache_Block *b = e->blk_head, *next; b; b = next) {
        next = b->next;
        gc_free(b, sizeof(*b));
    }
    pthread_cond_destroy(&e->entry_changed);
    int err = pthread_mutex_destroy(&e->mutex);
    if (err) log_fatal("pthread_mutex_destroy() failed: %s:", strerror(err));
    gc_free(e, sizeof(*e));
}

static Cache_Entry *entry_create(const Http_Request_Target *target) {
    Cache_Entry *e = gc_alloc(sizeof(*e), false);
    if (!e)
        return nullptr;

    memset(e, 0, sizeof(*e));

    e->blk_head = gc_alloc(sizeof(*e->blk_head), false);
    if (!e->blk_head) {
        gc_free(e, sizeof(*e));
        return nullptr;
    }

    memset(e->blk_head, 0, sizeof (*e->blk_head));

    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK_NP);
    pthread_mutex_init(&e->mutex, &attr);
    pthread_mutexattr_destroy(&attr);

    pthread_cond_init(&e->entry_changed, NULL);
    e->target = *target;
    e->state = CACHE_ENTRY_IN_PROGRESS;
    e->refcnt = 2;  // client and fetching thread
    return e;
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

// DO NOT free entry after removing it from hash.
// There is a chance that some other threads using
// entry right now. When we delete it, we make it
// unreachable for other threads that want to HASH_FIND it.
//
// Entry could be freed in 4 cases:
//   1) Nobody have seen entry yet. (i.e. it hasn't been published)
//   2) GC holds the lock, and it founds that entry->refcnt == 0
//   3) Last reader notices then --entry->refcnt == 0 && !entry->in_cache.
//      That means even a GC does not know about this entry. Probably it was
//      removed due to error. (check the entry->state)
//   4) i am not sure about it... but maybe we shuould do something special when
//      proxy is terminating ...
static void entry_remove(Cache_Entry *e) {
    MUTEX_CHECKED_LOCK(&cache_lock);
    if (e->in_cache) {
        HASH_DEL(hashmap, e);
        lru_remove(e);
        e->in_cache = false;
    }
    MUTEX_CHECKED_UNLOCK(&cache_lock);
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

size_t cache_evict_lru(size_t want) {
    if (want == 0) {
        return 0;
    }
    size_t got = 0;

    // lock cache for this operation
    MUTEX_CHECKED_LOCK(&cache_lock);
    Cache_Entry *e = lru.tail;
    Cache_Entry *victims = nullptr;
    while (got < want && e != nullptr) {
        Cache_Entry *prev = e->lru_prev;
        MUTEX_CHECKED_LOCK(&e->mutex);

        if (e->state == CACHE_ENTRY_FINISHED && e->refcnt == 0) {
            // if `e` int the end of lru list - it is last recenrly used
            HASH_DEL(hashmap, e);
            e->in_cache = false;
            e->gc_next = victims;
            victims = e;
            lru_remove(e);

            size_t nblocks = e->size / CACHE_BLOCK_SIZE;
            size_t extra_block = e->size % CACHE_BLOCK_SIZE != 0;
            got += (nblocks + extra_block) * sizeof(Cache_Block) + sizeof(*e);
        }

        MUTEX_CHECKED_UNLOCK(&e->mutex);

        e = prev;
    }
    MUTEX_CHECKED_UNLOCK(&cache_lock);



    for (Cache_Entry *v = victims, *next; v != nullptr; v = next) {
        next = v->gc_next; // next is important! if we remove it, there will be use after free.
        entry_destroy(v);
    }

    return got;
}

static void download(Cache_Entry *e) {
    Conn conn;
    int fd = connect_to_server(&e->target);
    if (fd == -1) {
        entry_fail(e);
        return;
    }

    master_conn_add(&conn, fd);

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

    if (master_stopping()) {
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
    master_conn_remove(&conn);
    if (close(fd) == -1)
        log_warn("Failed to close server socket: %s", strerror(errno));
    else
        listener_wake();
}

void cache_destroy() {
    Cache_Entry *e, *iter;

    HASH_ITER(hh, hashmap, e, iter) {
        if (e->refcnt != 0) {
            log_error("Somebody is holding the cache enrty while it is beeing destroyed...");
        }
        HASH_DEL(hashmap, e);
        lru_remove(e);
        entry_destroy(e);
    }
}

// debug thing. not used by default
void *cache_monitor_thread(void *arg) {
    for (;;) {
        sleep(4);
        MUTEX_CHECKED_LOCK(&cache_lock);
        log_debug("========== LRU LIST BEGIN ==========");
        log_debug("# size(mb)   in_cache    refcnt    state");
        size_t i = 0;
        for (auto e = lru.tail; e; e = e->lru_prev, i++) {
            log_debug("%d %6.2f   %4d    %5d         %s = %d",
                i,
                (float)e->size / 1024 / 1024,
                e->in_cache,
                e->refcnt,
                entry_state2str(e->state), e->state);
        }
        log_debug("=========== LRU LIST END ===========");
        MUTEX_CHECKED_UNLOCK(&cache_lock);
    }
}


static void *fetch_thread_start(void *arg) {
    Cache_Entry *entry = arg;

    MUTEX_CHECKED_LOCK(&cache_lock);
    Cache_Entry *out;
    HASH_FIND(hh, hashmap, &entry->target, sizeof(entry->target), out);

    if (!out) {
        // see comments after HASH_ADD below for more info
        entry_destroy(entry);
        MUTEX_CHECKED_UNLOCK(&cache_lock);
        master_thread_done();
        return nullptr;
    }
    MUTEX_CHECKED_UNLOCK(&cache_lock);

    download(entry);
    entry_release(entry);
    master_thread_done();
    return nullptr;
}

Cache_Entry *entry_fetch(const Http_Request_Target *target) {
    Cache_Entry *entry;

    MUTEX_CHECKED_LOCK(&cache_lock);

    HASH_FIND(hh, hashmap, target, sizeof(*target), entry);

    if (entry) {
        log_debug("Find available cache entry for " ADDR_FMT "%s", ADDR_ARG(target->host, target->port), target->path);
        lru_touch(entry);
        entry->refcnt++;
        goto out;
    }

    entry = entry_create(target);
    if (!entry)
        goto out;



    pthread_t thread;
    int err = pthread_create(&thread, NULL, fetch_thread_start, entry);
    if (err) {
        log_error("Could not create new thread: %s", strerror(err));
        entry_destroy(entry); // nobody have seen the entry yet
        entry = nullptr;
        goto out;
    }
    master_thread_add();
    pthread_detach(thread);


    HASH_ADD(hh, hashmap, target, sizeof(entry->target), entry);
    if (entry->oom) {
        // that means entry was not added to hash table
        // see #include <uthash.h> for explanation
        //
        // the fetch thread should check the hash table
        // if entry appeared in it via HASH_FIND. if it doesn't
        // that means we failed here. (there is no chanse that he'll
        // miss the entry becuase we're holding the cache_lock right now)
        //
        // the fetch thread should destroy entry (in arg) and quit
        entry = nullptr;
        goto out;
    }
    lru_prepend(entry);
    entry->in_cache = true;


out:
    MUTEX_CHECKED_UNLOCK(&cache_lock);
    return entry;
}



void entry_release(Cache_Entry *e) {
    MUTEX_CHECKED_LOCK(&cache_lock);
    bool destroy = --e->refcnt == 0 && !e->in_cache;
    if (e->in_cache) {
        lru_touch(e);
    }
    bool idle = e->in_cache && e->refcnt == 0;
    MUTEX_CHECKED_UNLOCK(&cache_lock);

    if (destroy) {
        assert(!idle);
        // entry is not in LRU because when we remove entry from map
        // we also remove it from lru list so we can safely destroy it... right?
        entry_destroy(e);
    }

    if (idle)
        gc_check();

}
