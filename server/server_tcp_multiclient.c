#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/select.h>

#define PORT 5000
#define MAX_CLIENTS 10
#define BUF_SIZE 1024

int main() {
    int server_fd, client_fd, max_fd;
    int client_sockets[MAX_CLIENTS];
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    char buffer[BUF_SIZE];

    fd_set readfds;

    // 初始化客户端 socket 列表
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_sockets[i] = -1;
    }

    // 1. 创建 socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    // 允许端口复用（非常重要）
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // 2. 配置服务器地址
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    // 3. bind
    if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    // 4. listen
    if (listen(server_fd, 5) < 0) {
        perror("listen");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    printf("TCP select server listening on port %d...\n", PORT);

    // 5. 主循环（服务器常驻）
    while (1) {
        FD_ZERO(&readfds);
        FD_SET(server_fd, &readfds);
        max_fd = server_fd;

        // 把客户端 socket 加入监听集合
        for (int i = 0; i < MAX_CLIENTS; i++) {
            int sd = client_sockets[i];
            if (sd > 0) {
                FD_SET(sd, &readfds);
                if (sd > max_fd) {
                    max_fd = sd;
                }
            }
        }

        // select 阻塞等待
        int activity = select(max_fd + 1, &readfds, NULL, NULL, NULL);
        if (activity < 0) {
            perror("select");
            continue;
        }

        // 新客户端连接
        if (FD_ISSET(server_fd, &readfds)) {
            client_fd = accept(server_fd,
                               (struct sockaddr*)&client_addr,
                               &client_len);
            if (client_fd < 0) {
                perror("accept");
            } else {
                printf("New client connected (fd=%d)\n", client_fd);

                for (int i = 0; i < MAX_CLIENTS; i++) {
                    if (client_sockets[i] < 0) {
                        client_sockets[i] = client_fd;
                        break;
                    }
                }
            }
        }

        // 处理已有客户端的数据
        for (int i = 0; i < MAX_CLIENTS; i++) {
            int sd = client_sockets[i];

            if (sd > 0 && FD_ISSET(sd, &readfds)) {
                memset(buffer, 0, BUF_SIZE);
                int bytes = recv(sd, buffer, BUF_SIZE, 0);

                if (bytes <= 0) {
                    printf("Client disconnected (fd=%d)\n", sd);
                    close(sd);
                    client_sockets[i] = -1;
                } else {
                    printf("Received from client %d: %s\n", sd, buffer);

                    // 简单回包
                    const char *reply = "ACK FROM SERVER";
                    send(sd, reply, strlen(reply), 0);
                }
            }
        }
    }

    close(server_fd);
    return 0;
}
