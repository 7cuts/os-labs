#define _GNU_SOURCE
#include <semaphore.h>
#include <sched.h>
#include <pthread.h>
#include <assert.h>

#define QUEUE_SYNC_SEMAPHORE// WARNING!!! do not forget to define it during compilation.
#include "queue.h"


#define SEM_UNLOCKED 1
#define SEM_LOCKED 0

// semaphore is locked when it equals to 0. 
// if it is already locked, thread will be blocked on sem
// until somebody sem_post() on this semaphore
void lock(queue_t *q) {
	int sval;
	sem_getvalue(&q->sem, &sval);
	assert(sval == SEM_UNLOCKED || sval == SEM_LOCKED);

	sem_wait(&q->sem);
}

void unlock(queue_t *q) {
	int sval;
	sem_getvalue(&q->sem, &sval);
	assert(sval == SEM_LOCKED);
	sem_post(&q->sem);
}

void *qmonitor(void *arg) {
	queue_t *q = (queue_t *)arg;

	printf("qmonitor: [%d %d %d]\n", getpid(), getppid(), gettid());

	while (1) {
	    lock(q);
		queue_print_stats(q);
		unlock(q);

		sleep(1);
	}

	return NULL;
}

queue_t* queue_init(long max_count) {
	int err;

	queue_t *q = malloc(sizeof(queue_t));
	if (!q) {
		printf("Cannot allocate memory for a queue\n");
		abort();
	}

	q->first = NULL;
	q->last = NULL;
	q->max_count = max_count;
	q->count = 0;

	q->add_attempts = q->get_attempts = 0;
	q->add_count = q->get_count = 0;


	
	err = sem_init(&q->sem, 0 /* not pshared*/, 1 /* unlocked*/); 
	if (err) {
		printf("queue_init: pthread_mutex_init() failed: %s\n", strerror(err));
		abort();
	}

	err = pthread_create(&q->qmonitor_tid, NULL, qmonitor, q);
	if (err) {
		printf("queue_init: pthread_create() failed: %s\n", strerror(err));
		abort();
	}

	return q;
}

void queue_destroy(queue_t *q) {
    int err;
    if (!q)  {
        return;
    }

    err = pthread_cancel(q->qmonitor_tid);
    assert(err == 0);

    err = pthread_join(q->qmonitor_tid, NULL);
    if (err) {
        printf("Cannot destroy queue: could not join qmonitor thread: %s\n", strerror(err));
        abort();
    }

    qnode_t *node = q->first;
    while (node) {
        qnode_t *next = node->next;
        free(node);
        node = next;
    }

    // not necessary but it is good tone i think
    q->first = NULL;
    q->last = NULL;
    q->count = 0;
	int sval;
	sem_getvalue(&q->sem, &sval);
	err = sval == SEM_LOCKED ? EBUSY : 0;
    if (err) {
        // Somebody is holding the semaphore. Strange ....
        printf("Cannot destroy queue: somebody is holding the mutex: %s", strerror(err));
        abort();
    }
    sem_destroy(&q->sem);

    free(q);

    printf(":: queue freed\n");
}

int queue_add(queue_t *q, int val) {
    pthread_testcancel();
	q->add_attempts++;

	assert(q->count <= q->max_count);


	// Если добавить это. То количество add и get count уменшьается :(
	// Идея была в том, чтобы делать базовую проверку до malloc... А потом снова
	// lock(q);
	// if (q->count == q->max_count) {
	// 	unlock(q);
	// 	usleep(1);
	// 	return 0;
	// }
	// unlock(q); 

	qnode_t *new = malloc(sizeof(qnode_t));
	if (!new) {
		printf("Cannot allocate memory for new node\n");
		abort();
	}
	new->val = val;
	new->next = NULL;

	lock(q);
	if (q->count == q->max_count) {
	    unlock(q);
		usleep(1);
		free(new);
	    return 0;
	}

	if (!q->first) {
        q->first = q->last = new;
	}
	else {
		q->last->next = new;
		q->last = q->last->next;
	}

	q->count++;
	unlock(q);

	q->add_count++;

	return 1;
}

int queue_get(queue_t *q, int *val) {
    pthread_testcancel();
	q->get_attempts++;

	assert(q->count >= 0);

	lock(q);
	if (q->count == 0) {
	    unlock(q);
	    usleep(10);
		//sched_yield();
		pthread_testcancel();
	    return 0;
	}

	qnode_t *tmp = q->first;

	*val = tmp->val;
	q->first = q->first->next;

	q->count--;
	q->get_count++;
	unlock(q);

	free(tmp);
	return 1;
}

void queue_print_stats(queue_t *q) {
	printf("queue stats: current size %ld; attempts: (%ld %ld %ld); counts (%ld %ld %ld)\n",
		q->count,
		q->add_attempts, q->get_attempts, q->add_attempts - q->get_attempts,
		q->add_count, q->get_count, q->add_count -q->get_count);
}
