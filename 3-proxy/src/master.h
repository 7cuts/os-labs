#ifndef master_H
#define master_H

typedef struct Conn {
    struct Conn *prev, *next;
    int fd;
} Conn;

void master_init(void);
bool master_stopping(void);
void master_set_listener(int fd);
void master_conn_add(Conn *c, int fd);
void master_conn_remove(Conn *c);
void master_thread_add(void);
void master_thread_done(void);
void master_wait_threads(void);
#endif
