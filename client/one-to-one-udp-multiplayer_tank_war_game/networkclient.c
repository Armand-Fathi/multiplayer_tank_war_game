#include "networkclient.h"

#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>

#define SERVER_IP   "127.0.0.1"
#define SERVER_PORT 5000

static int sockfd = -1;

int net_connect(const char *ip, int port)
{
    (void)ip;
    (void)port;

    struct sockaddr_in addr;
    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        perror("socket");
        return -1;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(SERVER_PORT);
    if (inet_pton(AF_INET, SERVER_IP, &addr.sin_addr) != 1) {
        perror("inet_pton");
        close(sockfd);
        sockfd = -1;
        return -1;
    }

    // UDP connect：绑定默认对端（之后 send/recv 就行）
    if (connect(sockfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect(udp)");
        close(sockfd);
        sockfd = -1;
        return -1;
    }

    // 非阻塞，防 Qt 卡 UI
    int flags = fcntl(sockfd, F_GETFL, 0);
    if (flags >= 0) fcntl(sockfd, F_SETFL, flags | O_NONBLOCK);

    // 首包：让 server 锁定 peer 并下发 YOU/JOIN/STATE
    const char *hello = "HELLO\n";
    (void)send(sockfd, hello, (int)strlen(hello), 0);

    printf("[CLIENT][UDP] connected to %s:%d (logical)\n", SERVER_IP, SERVER_PORT);
    return 0;
}

int net_send(const char *msg)
{
    if (sockfd < 0 || !msg) return -1;

    int n = (int)send(sockfd, msg, (int)strlen(msg), 0);
    if (n < 0) {
        perror("send(udp)");
        return -1;
    }
    return n;
}

int net_recv(char *buffer, int maxlen)
{
    if (sockfd < 0 || !buffer || maxlen <= 0) return -1;

    int n = (int)recv(sockfd, buffer, maxlen, 0);
    if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) return 0;
        perror("recv(udp)");
        return -1;
    }
    return n;
}

void net_close(void)
{
    if (sockfd >= 0) {
        close(sockfd);
        sockfd = -1;
        printf("[CLIENT][UDP] closed\n");
    }
}
