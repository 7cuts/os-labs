#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <string.h> // WARNING: do not remove. it is needed for strerror
#include <stdio.h>
#include <err.h>
#include <stdlib.h>

#include "storage.h"

#define handle_err(err, failed_func) do {                        \
    if (err) {                                       \
        printf("%s: %s failed: %s\n", __func__, failed_func, strerror(err));\
        abort();                                     \
    }                                                \
} while (0)

struct Node {
    struct Node *next;
    char value[MAX_VALUE_LEN + 1];
    union {
        pthread_mutex_t mutex;
        pthread_spinlock_t spinlock;
        pthread_rwlock_t rwlock;
    };
};


static void node_sync_init(Node *n) {
    int e;
#if defined(NODE_SYNC_MUTEX)
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_ERRORCHECK);
    e = pthread_mutex_init(&n->mutex, &a);
    pthread_mutexattr_destroy(&a);
#elif defined(NODE_SYNC_SPINLOCK)
    e = pthread_spin_init(&n->spinlock, PTHREAD_PROCESS_PRIVATE);
#elif defined(NODE_SYNC_RWLOCK)
    e = pthread_rwlock_init(&n->rwlock, NULL);
#else
    pthread_rwlockattr_t attr;
    pthread_rwlockattr_init(&attr);
    pthread_rwlockattr_setkind_np(&attr, PTHREAD_RWLOCK_PREFER_WRITER_NONRECURSIVE_NP);
    e = pthread_rwlock_init(&n->rwlock, &attr);
    pthread_rwlockattr_destroy(&attr);
#endif
    handle_err(e, "init");
}

static void node_sync_destroy(Node *n) {
    int e;
#if defined(NODE_SYNC_MUTEX)
    e = pthread_mutex_destroy(&n->mutex);
#elif defined(NODE_SYNC_SPINLOCK)
    e = pthread_spin_destroy(&n->spinlock);
#else
    e = pthread_rwlock_destroy(&n->rwlock);
#endif
    handle_err(e, "destroy");
}

static void node_wrlock(Node *n) {
    int e;
#if defined(NODE_SYNC_MUTEX)
    e = pthread_mutex_lock(&n->mutex);
#elif defined(NODE_SYNC_SPINLOCK)
    e = pthread_spin_lock(&n->spinlock);
#else
    e = pthread_rwlock_wrlock(&n->rwlock);
#endif
    handle_err(e, "wrlock");
}

static void node_rdlock(Node *n) {
    int e;
#if defined(NODE_SYNC_MUTEX)
    e = pthread_mutex_lock(&n->mutex);
#elif defined(NODE_SYNC_SPINLOCK)
    e = pthread_spin_lock(&n->spinlock);
#else
    e = pthread_rwlock_rdlock(&n->rwlock);
#endif
    handle_err(e, "rdlock");
}


static void node_unlock(Node *n) {
    int e;
#if defined(NODE_SYNC_MUTEX)
    e = pthread_mutex_unlock(&n->mutex);
#elif defined(NODE_SYNC_SPINLOCK)
    e = pthread_spin_unlock(&n->spinlock);
#else
    e = pthread_rwlock_unlock(&n->rwlock);
#endif
    handle_err(e, "unlock");
}


static Node *node_new(const char *value, size_t len) {
    Node *node = calloc(1, sizeof(*node));
    if (!node) {
        err(EXIT_FAILURE, "node_new: calloc() failed");
    }

    if (value) {
        assert(len <= MAX_VALUE_LEN);
        memcpy(node->value, value, len);
        node->value[len] = '\0';

    }

    node_sync_init(node);

    return node;
}

void storage_swap_with_next(Storage *s, size_t idx) {
    assert(s->len >= 2 && idx + 1 < s->len);

    Node *x = NULL, *prev, *a, *b;
    // (x)->(prev)->(a)->(b)

    if (idx == 0) {
        prev = s->first;
        node_wrlock(prev);
    } else {
        x = s->first;
        node_rdlock(x);
        for (size_t i = 0; i + 1 < idx; i++) {
            Node *n = x->next;
            node_rdlock(n);
            node_unlock(x);
            x = n;
        }
        prev = x->next;
        node_wrlock(prev);
    }

    a = prev->next;
    node_wrlock(a);
    b = a->next;
    node_wrlock(b);

    if (x) {
        node_unlock(x);
    }

    prev->next = b;
    a->next = b->next;
    b->next = a;

    node_unlock(b);
    node_unlock(a);
    node_unlock(prev);
}



static void
node_destroy(Node *n)
{
    assert(n);
    node_sync_destroy(n);
    free(n);
}

Storage *
storage_init()
{
    Storage *s = calloc(1, sizeof(*s));
    if (!s) {
        handle_err(errno, "malloc()");
    }

    s->first = node_new(NULL, 0);

    return s;
}

Node *
storage_add(Storage *s, Node *hint_last, const char *value)
{
    assert(s);

    size_t len = strlen(value);
    if (len > MAX_VALUE_LEN) {
        fprintf(stderr, "value length is to big for storage: %zu (maximum %d)\n", len, MAX_VALUE_LEN);
        abort();
    }
    // i assume that storage is not concurrent..
    Node *last;

    if (hint_last) {
        last = hint_last;
    } else {
        for (last = s->first; last->next; last=last->next)
            ;
    }
    last->next = node_new(value, len);
    s->len++;
    return last->next;
}

void
storage_destroy(Storage *s)
{
    assert(s);

    for (Node *n = s->first; n;) {
        Node *next = n->next;
        node_destroy(n);
        n = next;
    }

    free(s);
}

// return 1, 0, or -1
static inline int cmp(size_t a, size_t b) {
    return (a > b) - (a < b); // it is beautifull.
}

size_t storage_count_pairs(Storage *s, Order order) {
    size_t cnt = 0;

    Node *prev = s->first;
    node_rdlock(prev);

    Node *cur = prev->next;

    while (cur) {
        node_rdlock(cur);

        if (prev != s->first) {
            size_t len_a = strlen(prev->value);
            size_t len_b = strlen(cur->value);

            if (cmp(len_a, len_b) == order) {
                cnt++;
            }
        }

        node_unlock(prev);
        prev = cur;
        cur = prev->next;
    }

    node_unlock(prev);
    return cnt;
}
