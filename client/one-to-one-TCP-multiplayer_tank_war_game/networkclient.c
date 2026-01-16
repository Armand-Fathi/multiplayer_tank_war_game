#include "networkclient.h"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>

static int sockfd = -1;

int net_connect(const char *ip, int port) {
    struct sockaddr_in addr;
    sockfd = socket(AF_INET, SOCK_STREAM, 0); // 修改为 TCP
    if (sockfd < 0) return -1;

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, ip, &addr.sin_addr);

    if (connect(sockfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect");
        close(sockfd); sockfd = -1;
        return -1;
    }

    // 设置非阻塞，防止 Qt 界面卡死
    int flags = fcntl(sockfd, F_GETFL, 0);
    fcntl(sockfd, F_SETFL, flags | O_NONBLOCK);

    printf("[CLIENT][TCP] Connected to %s:%d\n", ip, port);
    return 0;
}

int net_send(const char *msg) {
    if (sockfd < 0) return -1;
    return (int)send(sockfd, msg, strlen(msg), 0);
}

int net_recv(char *buffer, int maxlen) {
    if (sockfd < 0) return -1;
    int n = (int)recv(sockfd, buffer, maxlen, 0);
    if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) return 0;
        return -1;
    }
    return n;
}

void net_close(void) {
    if (sockfd >= 0) { close(sockfd); sockfd = -1; }
}
