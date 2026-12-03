#ifndef PROXY_DEFS_H
#define PROXY_DEFS_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>


#define CLIENT_REQUSET_BUF_SIZE 4096
#define CLIENT_RESPONSE_BUF_SIZE 8192
#define CLIENT_REQUEST_MAX_HEADERS 100
#define CLIENT_RESPONSE_MAX_HEADERS 100

// for printf: print example.com or [::1]
#define HOST_FMT          "%s%s%s"
#define HOST_ARG(host)    (host_is_ipv6(host) ? "[" : ""), (host), (host_is_ipv6(host) ? "]" : "")
// host:port
#define ADDR_FMT              HOST_FMT ":%s"
#define ADDR_ARG(host, port)  HOST_ARG(host), (port)

// log.c
typedef enum LogLevel {
    LEVEL_DEBUG,
    LEVEL_INFO,
    LEVEL_WARN,
    LEVEL_ERROR,
    LEVEL_FATAL
} LogLevel;

#ifndef LOG_LEVEL
#define LOG_LEVEL LEVEL_INFO   
#endif

bool log_init(const char *filename);
void log_general(LogLevel level, const char *format, ...);

#define plog_general(peer, level, fmt, ...) \
    log_general((level),"[%s] " fmt, (peer), ##__VA_ARGS__);

#if LOG_LEVEL <= LEVEL_DEBUG
#define log_debug(format, ...) log_general(LEVEL_DEBUG, format, ##__VA_ARGS__)
#else
#define log_debug(format, ...) ((void)0)
#endif 

#if LOG_LEVEL <= LEVEL_INFO
#define log_info(format, ...)  log_general(LEVEL_INFO, format, ##__VA_ARGS__)
#else 
#define log_info(format, ...) ((void)0)
#endif 

#if LOG_LEVEL <= LEVEL_WARN
#define log_warn(format, ...)  log_general(LEVEL_WARN, format, ##__VA_ARGS__)
#else 
#define log_warn(format, ...) ((void)0)
#endif 


#define log_error(format, ...) log_general(LEVEL_ERROR, format, ##__VA_ARGS__)
#define log_fatal(format, ...) do {log_general(LEVEL_FATAL, format, ##__VA_ARGS__); abort();} while(0)

// plog -- peer log
#define plog_info(peer, fmt, ...)  log_info( "[%s] " fmt, peer, ##__VA_ARGS__)
#define plog_warn(peer, fmt, ...)  log_warn( "[%s] " fmt, peer, ##__VA_ARGS__)
#define plog_error(peer, fmt, ...) log_error("[%s] " fmt, peer, ##__VA_ARGS__)
#define plog_fatal(peer, fmt, ...) log_error("[%s] " fmt, peer, ##__VA_ARGS__)


// from client_handler.c
void *client_thread_start(void *arg);


// from listen.c
void *listen_thread_start(void *arg);

#endif // PROXY_DEFS_H