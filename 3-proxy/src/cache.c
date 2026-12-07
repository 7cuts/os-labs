#define _GNU_SOURCE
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

pthread_rwlock_t hashmap_lock;
Cache_Entry *hashmap = nullptr;

static Cache_Block *create_cache_block() {

    Cache_Block *block = calloc(1, sizeof(*block));
    if (!block) {
        return nullptr;
    }


    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);

    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
    pthread_mutex_init(&block->mutex, &attr);
    pthread_mutexattr_destroy(&attr);

    pthread_cond_init(&block->data_available, NULL); // TODO: check cond attrs

    return block;
}

// returns file descriptor of a new connection 
// if fails return -1 
static int connect_to_server(const Http_Request_Target *target) {
    char peer[INET6_ADDRSTRLEN + 8 /* port*/];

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

static void *fetch_thread_start(void *arg) {
    Cache_Entry *entry = arg;
    Http_Request_Target *target = &entry->target;

    // TODO: do it for all blocks
    pthread_mutex_lock(&entry->block->mutex);
    entry->block->state = CACHE_BLOCK_IN_PROGRESS;
    pthread_mutex_unlock(&entry->block->mutex);
    
    // TODO: fetch data from server and update entry->size
    int sock_fd = connect_to_server(target);
    if (sock_fd == -1) {
        entry->block->state = CACHE_BLOCK_FAILED;
        return NULL;
    }


    char out[CLIENT_RESPONSE_BUF_SIZE];
    int out_len = snprintf(out, sizeof(out),
        "GET %s HTTP/1.0\r\n"
        "Host: " ADDR_FMT "\r\n"
        "Connection: close\r\n"
        "\r\n",
        target->path, ADDR_ARG(target->host, target->port)); 




    if (out_len < 0 /* overflowed */ || (size_t)out_len >= sizeof(out)) {
       // send_error(sock_fd, 400, "Bad request");
        pthread_mutex_lock(&entry->block->mutex);
        entry->block->state = CACHE_BLOCK_BAD_REQUEST;
        pthread_mutex_unlock(&entry->block->mutex);
        goto cleanup_sock;
        
    }
    
    if (send_all(sock_fd, out, out_len) == -1) {
        log_warn("Failed to send request to %s: %s", target->host, strerror(errno));
        pthread_mutex_lock(&entry->block->mutex);
        entry->block->state = CACHE_BLOCK_BAD_GATEWAY;
        pthread_mutex_unlock(&entry->block->mutex);
        goto cleanup_sock;
    }

    // wait response from server
    Http_Response resp;
    Status status = recv_response(sock_fd, &resp);

    if (status != STATUS_OK) {
        pthread_mutex_lock(&entry->block->mutex);
        entry->block->state = CACHE_BLOCK_NOT_200;
        pthread_mutex_unlock(&entry->block->mutex);
        goto cleanup_sock;
    }


    // TODO: cache if resp.status_code == 200
    // TODO: fetch additional part of content if res.buf is not enouogh!
    // TODO: what if server returns HTTP/1.1 -> need to replace to HTTP/1.0

cleanup_sock:

    if (close(sock_fd) == -1) {
        log_warn("Failed to close socket (fd=%d) in \"server\" thread: %s",
            sock_fd, strerror(errno));
    }

    // Do broadcast so all readers could read at least `size`
    // bytes of `data`. Reader should aquire mutex only 
    // for cheking `size` variable and then read data withou mutex.
    pthread_cond_broadcast(&entry->block->data_available);
    return NULL;
}

Cache_Block *fetch(Http_Request_Target *target) {
    pthread_t thread;
    Cache_Entry *entry; 


    pthread_rwlock_rdlock(&hashmap_lock);

    HASH_FIND(hh, hashmap, target, sizeof(*target), entry);

    if (entry) {
        entry->refcnt++;
        pthread_rwlock_unlock(&hashmap_lock);
        return entry->block;   
    }

    Cache_Block *block = create_cache_block(); 
    if (!block) {
        // not enough memory
        return nullptr;
    }

    entry = calloc(1, sizeof(*entry));
    entry->target = *target; // copy all arrays
    entry->refcnt = 1;
    entry->block = block;

    HASH_ADD(hh, hashmap, target, sizeof(entry->target), entry);

    pthread_rwlock_unlock(&hashmap_lock);
    
    int err = pthread_create(&thread, 
        NULL, 
        fetch_thread_start, 
        entry);

    if (err) {
        // TODO: handle thread creation problem. 
        // Maybe sleep on OOM condition? 
        log_error("Could not create new thread: %s", strerror(err));
        return nullptr;
    }

    return block;
}



