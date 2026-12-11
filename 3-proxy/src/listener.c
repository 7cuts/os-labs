#define _GNU_SOURCE
#include <assert.h>
#include <pthread.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <sys/socket.h>
#include <unistd.h>
#include <netinet/in.h>
#include "proxy_defs.h"
#include "client_handler.h"
#include "log.h"
#include "shutdown_watcher.h"

static pthread_mutex_t fd_lock = PTHREAD_ERRORCHECK_MUTEX_INITIALIZER_NP;
static pthread_cond_t fd_freed = PTHREAD_COND_INITIALIZER;
static long fd_closed;

static uint16_t listen_port;
static int listen_backlog_size;

void listener_wake() {
    pthread_mutex_lock(&fd_lock);
    fd_closed++;
    pthread_cond_signal(&fd_freed);
    pthread_mutex_unlock(&fd_lock);
}

// returns file descriptor of a created socket
// if fails -- returns -1
static int create_listen_socket() {
	assert(listen_backlog_size > 0);

	int fd;
	int errno_save;
	int yes = 1;

	fd = socket(AF_INET, SOCK_STREAM, 0);
	if (fd == -1) {
		goto failed_before_socket_creation;
	}


	if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) == -1) {
		goto failed;
	}

	struct sockaddr_in proxy_addr;
	memset(&proxy_addr, 0, sizeof(proxy_addr));
	proxy_addr.sin_family = AF_INET;
	proxy_addr.sin_addr.s_addr = INADDR_ANY;
	proxy_addr.sin_port = htons(listen_port);


	if (bind(fd, (struct sockaddr *)&proxy_addr, sizeof(proxy_addr)) == -1) {
		goto failed;
	}


	if (listen(fd, listen_backlog_size) == -1) {
		goto failed;
	}
	shutdown_watcher_set_listener(fd);

	log_info("Listening on port %d", listen_port);

	goto out;

failed:
	errno_save = errno;
	if (close(fd) != 0) {
		log_warn("Could not close socket (fd=%d): %s",fd, strerror(errno));
		errno = errno_save;
	}
failed_before_socket_creation:
	return -1;
out:
	return fd;
}


static void wait_for_close(long seen) {
    MUTEX_CHECKED_LOCK(&fd_lock);
    while (fd_closed == seen && !shutdown_wathcer_stopping()) {
        pthread_cond_wait(&fd_freed, &fd_lock);
        log_debug("listener was woken up");
    }
    MUTEX_CHECKED_UNLOCK(&fd_lock);
}

static long fd_count() {
    pthread_mutex_lock(&fd_lock);
    long ret = fd_closed;
    pthread_mutex_unlock(&fd_lock);
    return ret;
}

static void listen_loop() {
    int listen_fd = create_listen_socket();
	if (listen_fd == -1) {
		log_fatal("Could not create listening socket: %s", strerror(errno));
	}

	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);

	struct sockaddr_in client_addr;
	socklen_t socklen = sizeof(client_addr);

	// main listenr loop begins here
	while (!shutdown_wathcer_stopping()) {
	    long seen = fd_count();
	    int client_fd = accept(listen_fd, (struct sockaddr *)&client_addr, &socklen);

		if (client_fd == -1) {
		    int errno_save = errno;
		    if (shutdown_wathcer_stopping()) {
				break;
			}

			if (errno_save == EMFILE || errno_save == ENFILE) {
                log_warn("Limit of file descriptors reached. Proxy may not accept connections some time");
			    wait_for_close(seen); // wait untill somebody call listener_wake();
			} else {
			    log_error("Failed to accept new connection: %s", strerror(errno));
			}
			continue;
		}

		pthread_t thread; // TODO: do i need to save this thread?
		int err = pthread_create(&thread, &attr, client_thread_start, (void *)(intptr_t)(client_fd));
		if (err) {
			log_error("Could not create thread for new connection: %s. Limit of threads reached?", strerror(err));
			if (close(client_fd) != 0) {
				log_warn("Failed to close socket for client connection: %s", strerror(errno));
				abort();
			}
		}
    }

	log_info("Listener thread is stopped");

	pthread_attr_destroy(&attr);

	int err = close(listen_fd);
	if (err == -1) {
		log_warn("Failed to close listening socket: %s", strerror(errno));
	}
}

static void *listen_main(void *arg) {
	listen_loop();
	master_thread_done();

	return nullptr;
}

void listen_init(uint16_t port, int backlog_size) {
    listen_port = port;
    listen_backlog_size = backlog_size;

    pthread_t thread;
    int err = pthread_create(&thread, nullptr, listen_main, NULL);
    if (err) {
        log_fatal("Could not start listen thread: %s", strerror(err));
    }
    shutdown_watcher_thread_add();
    pthread_detach(thread);
}
