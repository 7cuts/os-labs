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
#include <pthread.h>
#include <netdb.h>
#include <unistd.h>
#include "request_response.h"
#include "target.h"
#include "send.h"
#include "proxy_defs.h"
#include "log.h"
#include "listen.h"
#include "peer.h"
#include "cache.h"
#include "shutdown_watcher.h"
#include "entry.h"


thread_local char peer[INET6_ADDRSTRLEN + 8 /*port len*/];
thread_local Conn conn;


static inline bool is_get_method(const char *method, size_t method_len) {
    return (method_len == 3 && strncmp(method, "GET", 3) == 0);
}

static size_t min(size_t a, size_t b) {
    return a < b ? a : b;
}

static void abort_client(int client_fd, size_t sent) {
    if (sent == 0) {
        send_error(client_fd, 502, "Bad Gateway");
        return;
    }
    shutdown(client_fd, SHUT_RDWR);
}

static bool stream_to_client(int sock_fd, Cache_Entry *e) {
    size_t sent = 0;
    Cache_Block *blk = e->blk_head;

    for (;;) {
        MUTEX_CHECKED_LOCK(&e->mutex);
        while (e->size == sent && e->state == CACHE_ENTRY_IN_PROGRESS) {
            pthread_cond_wait(&e->entry_changed, &e->mutex);
        }

        Cache_Entry_State state = e->state;
        size_t avail = e->size;
        MUTEX_CHECKED_UNLOCK(&e->mutex);

        if (state == CACHE_ENTRY_FAILED) {
            abort_client(sock_fd, sent);
            return false;
        }
        if (avail == sent) {
            assert(state == CACHE_ENTRY_FINISHED);
            return true;
        }

        size_t off = sent % CACHE_BLOCK_SIZE;
        if (off == 0 && sent > 0) {
            blk = blk->next; // avail > send ==> blk-next != nullptr
        }

        size_t to_send = min(CACHE_BLOCK_SIZE - off, avail - sent);
        if (send_all(sock_fd, blk->data + off, to_send) == -1)
            return false;
        sent += to_send;
    }
}


// TODO: reuse 1 buffer for requset, send and response. not 3 separate buffers
void *client_thread_start(void *arg) {
    int client_fd = (int)(intptr_t)arg;
    assert(client_fd > 0);

    shutdown_watcher_conn_add(&conn, client_fd);

    peer2str(client_fd, peer, sizeof(peer));
    plog_info(peer, "Connected");

    Http_Request req = {0};
    Status status = recv_request(client_fd, &req);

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
        send_error(client_fd, 501, "Not implemented");
        goto out;
    }

    Http_Request_Target target;
    // since we use target as key in the hash table we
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
    Cache_Entry *entry = cache_fetch(&target);
    if (!entry) {
        send_error(client_fd, 500, "TODO: what error should i send?");
        goto out;
    }

    stream_to_client(client_fd, entry);
    entry_release(entry);

out:
    shutdown_watcher_conn_remove(&conn);
    if (close(client_fd) == -1) {
        plog_warn(peer, "Failed to close socket (%d) for client: %s", client_fd, strerror(errno));
    } else {
        listener_wake();
    }
    plog_info(peer, "Conneciton closed");

    return nullptr;
}
