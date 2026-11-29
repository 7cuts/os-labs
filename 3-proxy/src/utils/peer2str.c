#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>

#include "log.h"


void peer2str(int sock_fd, char *buf, size_t buf_len) {
    struct sockaddr s;
    socklen_t s_len = sizeof(s);

    if (getpeername(sock_fd, &s, &s_len) == -1) {
        log_error("Cannot get peer name from socket (%d): %s", sock_fd, strerror(errno));
        snprintf(buf, buf_len, "?unknown?");
        return;
    }

    char ip[INET6_ADDRSTRLEN];
    uint16_t port;

    if (s.sa_family == AF_INET) {
        struct sockaddr_in *sin = (struct sockaddr_in *)&s;
        inet_ntop(AF_INET, &sin->sin_addr, ip, sizeof(ip));
        port = ntohs(sin->sin_port);
    } else if (s.sa_family == AF_INET6) {
        struct sockaddr_in6 *sin6 = (struct sockaddr_in6 *)&s;
        inet_ntop(AF_INET6, &sin6, ip, sizeof(ip));
        port = ntohs(sin6->sin6_port);
    } else {
        log_error("unknown socket family: %d", s.sa_family);
        snprintf(buf, buf_len, "?unknown_family?");
        return;
    }
    snprintf(buf, buf_len, "%s:%u", ip, port);
}