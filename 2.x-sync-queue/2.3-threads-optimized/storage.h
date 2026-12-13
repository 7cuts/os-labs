#ifndef STORAGE_H
#define STORAGE_H

#include <pthread.h>

#define MAX_VALUE_LEN 99

#if (defined(NODE_SYNC_MUTEX) + defined(NODE_SYNC_SPINLOCK) + \
     defined(NODE_SYNC_RWLOCK) + defined(NODE_SYNC_RWLOCK_PREFER_WRITER)) != 1
#error "Exactly one of NODE_SYNC_* must be defined"
#endif

typedef struct Node Node; // definition in storage.c
typedef struct Storage {
    // `first` node is always contain NULL value. 
    // i need it because i want to all nodes having prev node.
    // if they does not, code grows so much because i need to 
    // additionally synchronize with storage first element. 
    // This empty node allow me to use general code evertywhere in swapper. 
    Node *first;
    size_t len;
} Storage;

// It should match strcmp() result!!!
typedef enum Order {
    ORDER_ASC = 1,
    ORDER_DESC = -1,
    ORDER_EQ = 0,
} Order;

void storage_swap_with_next(Storage *s, size_t idx);

size_t storage_count_pairs(Storage *s, Order order);

Storage *storage_init();

Node *storage_add(Storage *s, Node *hint_last /* dirty hack*/, const char *value);

void storage_destroy(Storage *s);

#endif

