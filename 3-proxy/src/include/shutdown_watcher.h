#ifndef master_H
#define master_H

typedef struct Conn {
    struct Conn *prev, *next;
    int fd;
} Conn;

void shutdown_watcher_init();
bool shutdown_wathcer_stopping();
void shutdown_watcher_set_listener(int fd);
void shutdown_watcher_conn_add(Conn *c, int fd);
void shutdown_watcher_conn_remove(Conn *c);
void shutdown_watcher_thread_add();
void master_thread_done();
void shutdown_watcher_wait_threads();
#endif
