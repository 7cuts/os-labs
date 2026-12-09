#define _GNU_SOURCE
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdbool.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "log.h"

FILE *logfile;
pthread_mutex_t mutex;

static bool use_color(FILE *out) {
    return isatty(fileno(out));
}

static void log_v(LogLevel level, const char *format, va_list args) {
    if (!logfile) {
        fprintf(stderr, "ERROR: logfile was not inited!");
        abort();
    }
    int err = pthread_mutex_lock(&mutex);
    if (err) {
        fprintf(logfile, "ERROR: Cannot lock mutex for logging file: %s\n", strerror(err));
    }

    // префикс уровня (по желанию)
    const char *name = nullptr;
    if (use_color(logfile)) {
        switch (level) {
            case LEVEL_DEBUG: name = "DEBUG"; break;
            case LEVEL_INFO:  name = "INFO"; break;
            case LEVEL_WARN:  name = "\x1b[33mWARN\x1b[0m"; break;                  // yellow 
            case LEVEL_ERROR: name = "\x1b[31mERROR\x1b[0m"; break;                 // read
            case LEVEL_FATAL: name = "\x1b[1;4;97;41mFATAL\x1b[0m"; break;          // you'll notice if it happen
        }
    } else {
        switch (level) {
            case LEVEL_DEBUG: name = "DEBUG"; break;
            case LEVEL_WARN: name = "WARN"; break;
            case LEVEL_INFO: name = "INFO"; break;
            case LEVEL_ERROR: name = "ERROR"; break;
            case LEVEL_FATAL: name = "FATAL"; break; 
    } 

    }
    assert(name != nullptr);

    fprintf(logfile, "[%s] ", name);

    vfprintf(logfile, format, args);
    fputc('\n', logfile);
    fflush(logfile); 

    if (err == 0) {
        pthread_mutex_unlock(&mutex);
    }
}

void log_general(LogLevel level, const char *format, ...) {
    va_list args;
    va_start(args, format);
    log_v(level, format, args);
    va_end(args);
}


bool log_init(const char *filename) {
    if (logfile) {
        fprintf(stderr, "%s was called twice!\n", __func__);
        abort();
    }
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
    int err = pthread_mutex_init(&mutex, &attr);
    pthread_mutexattr_destroy(&attr);

    logfile = filename ? fopen(filename, "w") : stderr;

    if (err) {
        return false;
    }

    return true;
}