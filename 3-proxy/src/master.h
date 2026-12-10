#ifndef master_H
#define master_H

typedef struct Conn {
    struct Conn *prev, *next;
    int fd;
} Conn;

void master_init();
bool master_stopping();
void master_set_listener(int fd);
void master_conn_add(Conn *c, int fd);
void master_conn_remove(Conn *c);
void master_thread_add();
void master_thread_done();
void master_wait_threads();
#endif
