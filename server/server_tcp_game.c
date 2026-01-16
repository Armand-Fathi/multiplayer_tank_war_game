#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <time.h>
#include <errno.h>

#define PORT 5000
#define BUF_SIZE 1024
#define MAP_WIDTH 800
#define MAP_HEIGHT 600
#define TANK_SIZE 40
#define MOVE_STEP 10
#define MAX_HP 100
#define MAX_BULLETS 256
#define BULLET_SPEED 15
#define TICK_USEC 30000

typedef enum { DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT } Direction;

typedef struct {
    int active;
    int id; // 固定为 0
    int x, y;
    int hp;
    Direction dir;
    char inbuf[BUF_SIZE];
    int inbuf_len;
} Player;

typedef struct {
    int active;
    int bid;
    int ownerId;
    int x, y;
    Direction dir;
} Bullet;

static Player player;
static Bullet bullets[MAX_BULLETS];
static int nextBid = 1;
static int client_fd = -1;

/* ================= 工具函数 ================= */

static void send_to_client(const char *msg) {
    if (client_fd < 0) return;
    send(client_fd, msg, strlen(msg), 0);
}

static void random_spawn_position(int *out_x, int *out_y) {
    *out_x = rand() % (MAP_WIDTH - TANK_SIZE + 1);
    *out_y = rand() % (MAP_HEIGHT - TANK_SIZE + 1);
}

static void broadcast_state() {
    char msg[BUF_SIZE];
    snprintf(msg, sizeof(msg), "STATE %d %d %d %d %d\n",
             player.id, player.x, player.y, (int)player.dir, player.hp);
    send_to_client(msg);
}

/* ================= 游戏逻辑 ================= */

static void handle_move(const char *dir_str) {
    if (player.hp <= 0) return;
    if (strcmp(dir_str, "UP") == 0)    { player.y -= MOVE_STEP; player.dir = DIR_UP; }
    else if (strcmp(dir_str, "DOWN") == 0)  { player.y += MOVE_STEP; player.dir = DIR_DOWN; }
    else if (strcmp(dir_str, "LEFT") == 0)  { player.x -= MOVE_STEP; player.dir = DIR_LEFT; }
    else if (strcmp(dir_str, "RIGHT") == 0) { player.x += MOVE_STEP; player.dir = DIR_RIGHT; }

    if (player.x < 0) player.x = 0;
    if (player.y < 0) player.y = 0;
    if (player.x > MAP_WIDTH - TANK_SIZE)  player.x = MAP_WIDTH - TANK_SIZE;
    if (player.y > MAP_HEIGHT - TANK_SIZE) player.y = MAP_HEIGHT - TANK_SIZE;
    broadcast_state();
}

static void handle_fire() {
    if (player.hp <= 0) return;
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!bullets[i].active) {
            Bullet *b = &bullets[i];
            b->active = 1;
            b->bid = nextBid++;
            b->ownerId = player.id;
            b->dir = player.dir;
            b->x = player.x + TANK_SIZE / 2;
            b->y = player.y + TANK_SIZE / 2;
            char msg[BUF_SIZE];
            snprintf(msg, sizeof(msg), "BSPAWN %d %d %d %d %d\n", b->bid, b->ownerId, b->x, b->y, (int)b->dir);
            send_to_client(msg);
            return;
        }
    }
}

static void tick_bullets() {
    char msg[BUF_SIZE];
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!bullets[i].active) continue;
        if (bullets[i].dir == DIR_UP)    bullets[i].y -= BULLET_SPEED;
        if (bullets[i].dir == DIR_DOWN)  bullets[i].y += BULLET_SPEED;
        if (bullets[i].dir == DIR_LEFT)  bullets[i].x -= BULLET_SPEED;
        if (bullets[i].dir == DIR_RIGHT) bullets[i].x += BULLET_SPEED;

        if (bullets[i].x < 0 || bullets[i].y < 0 || bullets[i].x > MAP_WIDTH || bullets[i].y > MAP_HEIGHT) {
            snprintf(msg, sizeof(msg), "BDEL %d\n", bullets[i].bid);
            send_to_client(msg);
            bullets[i].active = 0;
            continue;
        }
        snprintf(msg, sizeof(msg), "BPOS %d %d %d\n", bullets[i].bid, bullets[i].x, bullets[i].y);
        send_to_client(msg);
    }
}

static void handle_line(char *line) {
    if (strncmp(line, "MOVE", 4) == 0) {
        char dir[16];
        if (sscanf(line, "MOVE %15s", dir) == 1) handle_move(dir);
    } else if (strncmp(line, "FIRE", 4) == 0) {
        handle_fire();
    }
}

/* ================= 主程序 ================= */

int main() {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    bind(server_fd, (struct sockaddr*)&addr, sizeof(addr));
    listen(server_fd, 1);
    srand(time(NULL));

    printf("[SERVER][TCP] Waiting for one client...\n");
    client_fd = accept(server_fd, NULL, NULL);
    printf("[SERVER][TCP] Client connected\n");

    // 初始化玩家
    player.active = 1; player.id = 0; player.hp = MAX_HP; player.dir = DIR_UP;
    random_spawn_position(&player.x, &player.y);
    player.inbuf_len = 0;

    send_to_client("YOU 0\nJOIN 0\n");
    broadcast_state();

    while (1) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(client_fd, &readfds);

        struct timeval tv = {0, TICK_USEC};
        int sel = select(client_fd + 1, &readfds, NULL, NULL, &tv);

        tick_bullets();

        if (sel > 0 && FD_ISSET(client_fd, &readfds)) {
            char buffer[BUF_SIZE];
            int n = recv(client_fd, buffer, sizeof(buffer), 0);
            if (n <= 0) break;

            // TCP 按行处理逻辑
            memcpy(player.inbuf + player.inbuf_len, buffer, n);
            player.inbuf_len += n;
            int start = 0;
            for (int i = 0; i < player.inbuf_len; i++) {
                if (player.inbuf[i] == '\n') {
                    player.inbuf[i] = '\0';
                    handle_line(player.inbuf + start);
                    start = i + 1;
                }
            }
            if (start > 0) {
                memmove(player.inbuf, player.inbuf + start, player.inbuf_len - start);
                player.inbuf_len -= start;
            }
        }
    }
    close(client_fd); close(server_fd);
    return 0;
}
