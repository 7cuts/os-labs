#define _GNU_SOURCE
#include <sched.h>
#include <pthread.h>
#include <assert.h>

#define QUEUE_SYNC_CONDVAR // WARNING!!! do not forget to define it during compilation.
#include "queue.h"

static void cleanup_mutex(void *arg) {
    pthread_mutex_unlock((pthread_mutex_t *) arg);
}

void *qmonitor(void *arg) {
    pthread_cancel(pthread_self());
	queue_t *q = (queue_t *)arg;

	printf("qmonitor: [%d %d %d]\n", getpid(), getppid(), gettid());

	while (1) {
	    pthread_mutex_lock(&q->mutex);
		queue_print_stats(q);
		pthread_mutex_unlock(&q->mutex);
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


	pthread_mutexattr_t attr;
	pthread_mutexattr_init(&attr);
	err = pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
	assert(err == 0);

	err = pthread_mutex_init(&q->mutex, &attr);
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
    err = pthread_mutex_trylock(&q->mutex);
    if (err) {
        // Somebody is holding the mutex. Strange ....
        printf("Cannot destroy queue: somebody is holding the mutex: %s", strerror(err));
        abort();
    }
    pthread_mutex_unlock(&q->mutex);
    pthread_mutex_destroy(&q->mutex);

    free(q);

    printf(":: queue freed\n");
}

int queue_add(queue_t *q, int val) {
    pthread_testcancel();
    int err;

	q->add_attempts++;

	assert(q->count <= q->max_count);

	qnode_t *new = malloc(sizeof(qnode_t));
	if (!new) {
		printf("Cannot allocate memory for new node\n");
		abort();
	}
	new->val = val;
	new->next = NULL;

	pthread_mutex_lock(&q->mutex);
	pthread_cleanup_push(cleanup_mutex, &q->mutex);
	while (q->count == q->max_count) {
		err = pthread_cond_wait(&q->cond_queue_full, &q->mutex);
		if (err) {
		    printf("queue_add: pthread_cond_wait() failed: %s\n", strerror(err));
			abort();
		}
	}

	if (!q->first) {
        //printf("writer: queue_add(): q->first == NULL\n");
        q->first = q->last = new;
	}
	else {
		q->last->next = new;
		q->last = q->last->next;
	}

	q->count++;

	pthread_cleanup_pop(0);
	pthread_mutex_unlock(&q->mutex);
	// signal than now queue is not empty
	pthread_cond_signal(&q->cond_queue_empty);

	q->add_count++;

	return 1;
}

int queue_get(queue_t *q, int *val) {
    pthread_testcancel();
    int err;
    qnode_t *tmp;
	q->get_attempts++;

	assert(q->count >= 0);

	pthread_mutex_lock(&q->mutex);

	// because pthread_cond_wait is a cancellation point
	pthread_cleanup_push(cleanup_mutex, &q->mutex);

	while (q->count == 0) {
	    err = pthread_cond_wait(&q->cond_queue_empty, &q->mutex);
    	if (err) {
    	    printf("queue_add: pthread_cond_wait() failed: %s\n", strerror(err));
    		abort();
    	}
	}

	tmp = q->first;

	*val = tmp->val;
	q->first = q->first->next;

	q->count--;
	q->get_count++;

	pthread_cleanup_pop(0);
	pthread_mutex_unlock(&q->mutex);

	// signal that now queue is not empty
	pthread_cond_signal(&q->cond_queue_full);

	free(tmp);
	return 1;
}

void queue_print_stats(queue_t *q) {
	printf("queue stats: current size %ld; attempts: (%ld %ld %ld); counts (%ld %ld %ld)\n",
		q->count,
		q->add_attempts, q->get_attempts, q->add_attempts - q->get_attempts,
		q->add_count, q->get_count, q->add_count -q->get_count);
}
