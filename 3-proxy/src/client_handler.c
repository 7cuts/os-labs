#include "cache.h"
#include <pthread.h>
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <assert.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netdb.h>
#include <unistd.h>

#include "request_response.h"
#include "target.h"
#include "send.h"
#include "proxy_defs.h"
#include "log.h"
#include "peer.h"


_Thread_local char peer[INET6_ADDRSTRLEN + 8 /*port len*/];


static inline bool is_get_method(const char *method, size_t method_len) {
    return (method_len == 3 && strncmp(method, "GET", 3) == 0);
}

static size_t min(size_t a, size_t b) {
    return a < b ? a : b;
}

#define blk_offset(sent) ((sent) % CACHE_BLOCK_SIZE) 

#define MUTEX_CHECKED_LOCK(mutex) do { int ___err = pthread_mutex_lock(mutex); if (___err) log_fatal("%s: pthread_mutex_lock() failed: %s", __func__, strerror(___err)); } while (0)
#define MUTEX_CHECKED_UNLOCK(mutex) do { int ___err = pthread_mutex_unlock(mutex); if (___err) log_fatal("%s: pthread_mutex_unlock() failed: %s", __func__, strerror(___err)); } while (0)

static bool stream_to_client(int sock_fd, Cache_Entry *e) {
    size_t sent = 0;
    Cache_Block *blk = e->blk_head;
    bool end_of_block = false;
    int err;
    for (;;) {
        MUTEX_CHECKED_LOCK(&e->mutex);

        while (e->size == sent) {

            if (e->state == CACHE_ENTRY_FAILED) {
                MUTEX_CHECKED_UNLOCK(&e->mutex);
                return false;
            }

            if (e->state == CACHE_ENTRY_FINISHED) {
                // we streamed the whole file
                MUTEX_CHECKED_UNLOCK(&e->mutex);
                return true;
            }

            assert(e->size >= sent);
            pthread_cond_wait(&e->data_available, &e->mutex);
        }
        size_t avail = e->size; // remember the size
        MUTEX_CHECKED_UNLOCK(&e->mutex);


        assert(avail > sent); // if it is false... how do we get out of loop above???? 
        while (avail > sent) {
            if (end_of_block) {
                // if we still have data available and our block
                // is finished, that means new block with some data 
                // should already exists. and blk->next is a read-only pointer
                // because this block is finished by the fetcher thread.
                assert(blk->next);
                blk = blk->next;
                end_of_block = false;
            }
            size_t to_send = min(CACHE_BLOCK_SIZE - blk_offset(sent), avail - sent);
            err = send_all(sock_fd, blk->data + blk_offset(sent), to_send);
            if (err == -1) {
                return false;
            } 
            sent += to_send;

            assert(blk_offset(sent) < CACHE_BLOCK_SIZE);
            if (blk_offset(sent) == 0) {
                end_of_block = true;
            }
        }
    } 

    assert(false && "Unreachable");
}


// TODO: reuse 1 buffer for requset, send and response. not 3 separate buffers 
void *client_thread_start(void *arg) {
    int sock_fd = (int)(intptr_t)arg;
    assert(sock_fd > 0);

    peer2str(sock_fd, peer, sizeof(peer));
    plog_info(peer, "Connected");

    Http_Request req = {0};
    Status status = recv_request(sock_fd, &req);

    switch(status) {
    case STATUS_SUCCESS: break;
    case STATUS_PARSE_ERR: 
        plog_warn(peer, "Failed to parse request(probably syntax error)");
        goto out;
    case STATUS_IO_ERR: 
        plog_error(peer, "IO error while parsing request: %s", strerror(errno));
        goto out;
    case STATUS_EOF: 
        goto out;
    case STATUS_TOO_LONG_ERR: 
        plog_warn(peer, "Request is too long");
        goto out;
    }

    if (!is_get_method(req.method, req.method_len)) {
        plog_warn(peer, "Not a GET method. Sending 501: Not implemented.");
        send_error(sock_fd, 501, "Not implemented");
        goto out;
    }

    Http_Request_Target target;
    // since we youse target as key in the hash table we
    // should zero all padding bytes in this structure to 
    // make bytes in `target` structure simillar on every 
    // connection with the same target
    memset(&target, 0, sizeof(target)); 
    if (!parse_target(req.path, req.path_len, &target)) {
        plog_warn(peer, "Failed to parse target in http request: %.*s", 
            (int)req.path_len, req.path);
        goto out;
    }

    // TODO: wait on a cache block
    Cache_Entry *entry = entry_fetch(&target);
    if (!entry) {
        send_error(sock_fd, 500, "TODO: what error should i send?");
        goto out;
    }

    stream_to_client(sock_fd, entry);
    entry_release(entry);


out:
    if (close(sock_fd) == -1) {
        plog_warn(peer, "Failed to close socket (%d) for client: %s", sock_fd, strerror(errno));
    }
    plog_info(peer, "Conneciton closed");

    return nullptr;
}