#include "networkclient.h"

#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>

static int sockfd = -1;

int net_connect(const char *ip, int port)
{
    struct sockaddr_in addr;

    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        perror("socket");
        return -1;
    }

    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, ip, &addr.sin_addr);

    if (connect(sockfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect");
        return -1;
    }

    // 设置为非阻塞，避免卡死 Qt UI
    fcntl(sockfd, F_SETFL, O_NONBLOCK);

    printf("[CLIENT] Connected to server\n");
    return 0;
}

int net_send(const char *msg)
{
    if (sockfd < 0)
        return -1;

    printf("[CLIENT] Send: %s", msg);
    return send(sockfd, msg, strlen(msg), 0);
}

int net_recv(char *buffer, int maxlen)
{
    if (sockfd < 0)
        return -1;

    int n = recv(sockfd, buffer, maxlen, 0);

    if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK)
            return 0; // 当前无数据
        return -1;
    }

    return n;
}

void net_close(void)
{
    if (sockfd >= 0) {
        close(sockfd);
        sockfd = -1;
        printf("[CLIENT] Disconnected from server\n");
    }
}
