#define _GNU_SOURCE
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <sys/socket.h>
#include <unistd.h>

#include "proxy_defs.h"
#include "shutdown_watcher.h"
#include "gc.h"

#define SHUTDOWN_TIMEOUT_SECONDS 10

static pthread_mutex_t lock = PTHREAD_ERRORCHECK_MUTEX_INITIALIZER_NP;
static pthread_cond_t all_done = PTHREAD_COND_INITIALIZER;
static Conn *conns;
static size_t threads;
static int listener = -1;
static atomic_bool stopping;
static sigset_t set;


static void *shutdown_watcher_main(void *arg) {
    int sig;
    sigwait(&set, &sig);
    alarm(SHUTDOWN_TIMEOUT_SECONDS); // SIGALARM will kill the process
    log_info("Got signal %d, shutting down...", sig);

    MUTEX_CHECKED_LOCK(&lock);
    stopping = true;
    if (listener != -1) {
        shutdown(listener, SHUT_RDWR); // accept will fail
    }
    size_t cnt_cons = 0;
    for (Conn *c = conns; c; c = c->next) {
        cnt_cons++;
        shutdown(c->fd, SHUT_RDWR);
    }
    MUTEX_CHECKED_UNLOCK(&lock);

    log_info("Requested to stop %zu conns", cnt_cons);
    gc_shutdown();

    sigwait(&set, &sig);
    _exit(1);  // second signal
}

void shutdown_watcher_init() {
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &set, NULL); // threads will inherit this mask

    pthread_t t;
    int err = pthread_create(&t, NULL, shutdown_watcher_main, NULL);
    if (err) log_fatal("Could not create signal thread: %s", strerror(err));
    pthread_detach(t);
}

bool shutdown_wathcer_stopping() {
    return stopping;
}

void shutdown_watcher_set_listener(int fd) {
    MUTEX_CHECKED_LOCK(&lock);
    listener = fd;
    if (stopping && fd != -1) shutdown(fd, SHUT_RDWR);
    MUTEX_CHECKED_UNLOCK(&lock);
}

// add conection to the head of list
void shutdown_watcher_conn_add(Conn *c, int fd) {
    MUTEX_CHECKED_LOCK(&lock);
    *c = (Conn){ .next = conns, .fd = fd };
    if (conns) conns->prev = c;
    conns = c;
    if (stopping) shutdown(c->fd, SHUT_RDWR);
    MUTEX_CHECKED_UNLOCK(&lock);
}

void shutdown_watcher_conn_remove(Conn *c) {
    MUTEX_CHECKED_LOCK(&lock);
    if (c->prev) c->prev->next = c->next;
    else         conns = c->next;
    if (c->next) c->next->prev = c->prev;
    MUTEX_CHECKED_UNLOCK(&lock);
}

void shutdown_watcher_thread_add() {
    MUTEX_CHECKED_LOCK(&lock);
    threads++;
    MUTEX_CHECKED_UNLOCK(&lock);
}

void master_thread_done() {
    MUTEX_CHECKED_LOCK(&lock);
    if (--threads == 0) pthread_cond_signal(&all_done);
    MUTEX_CHECKED_UNLOCK(&lock);
}

void shutdown_watcher_wait_threads() {
    MUTEX_CHECKED_LOCK(&lock);
    while (threads > 0) pthread_cond_wait(&all_done, &lock);
    MUTEX_CHECKED_UNLOCK(&lock);
}
