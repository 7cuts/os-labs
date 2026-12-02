#ifndef PROXY_DEFS_H
#define PROXY_DEFS_H

// for logging
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>


// for log.c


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



// from client_handler.c
void *client_thread_start(void *arg);


// from listen.c
void *listen_thread_start(void *arg);

#endif // PROXY_DEFS_H