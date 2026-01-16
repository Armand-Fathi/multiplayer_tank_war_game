// server_udp_onetoone_game.c
// 纯一对一 UDP 服务器：1 server + 1 client
// - 绑定固定端口 5000
// - 锁定第一个 client（peer），之后只收/只回这个 peer
// - 只维护一个玩家（id=0），不含任何多对一结构
//
// Build (WSL):
//   gcc -O2 -Wall -Wextra -std=c11 server_udp_onetoone_game.c -o server_udp_onetoone_game
//
#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define PORT 5000
#define BUF_SIZE 256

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
    int id;      // 固定 0
    int x, y;
    int hp;
    Direction dir;
} Player;

typedef struct {
    int active;
    int bid;
    int ownerId;   // ✅ 协议需要
    int x, y;
    Direction dir;
} Bullet;

static Player player;
static Bullet bullets[MAX_BULLETS];
static int nextBid = 1;

static int udp_fd = -1;
static int peer_locked = 0;
static struct sockaddr_in peer_addr;
static socklen_t peer_len = 0;

static void random_spawn_position(int *out_x, int *out_y)
{
    int max_x = MAP_WIDTH  - TANK_SIZE;
    int max_y = MAP_HEIGHT - TANK_SIZE;
    *out_x = rand() % (max_x + 1);
    *out_y = rand() % (max_y + 1);
}

static void clamp_player(Player *p)
{
    if (p->x < 0) p->x = 0;
    if (p->y < 0) p->y = 0;
    if (p->x > MAP_WIDTH - TANK_SIZE)  p->x = MAP_WIDTH - TANK_SIZE;
    if (p->y > MAP_HEIGHT - TANK_SIZE) p->y = MAP_HEIGHT - TANK_SIZE;
}

static int same_peer(const struct sockaddr_in *a, const struct sockaddr_in *b)
{
    return a->sin_family == b->sin_family &&
           a->sin_port == b->sin_port &&
           a->sin_addr.s_addr == b->sin_addr.s_addr;
}

static void send_to_peer(const char *msg)
{
    if (!peer_locked) return;
    (void)sendto(udp_fd, msg, strlen(msg), 0, (struct sockaddr *)&peer_addr, peer_len);
}

static void send_state(void)
{
    char msg[BUF_SIZE];
    snprintf(msg, sizeof(msg),
             "STATE %d %d %d %d %d\n",
             player.id, player.x, player.y, (int)player.dir, player.hp);
    send_to_peer(msg);
}

static int find_free_bullet(void)
{
    for (int i = 0; i < MAX_BULLETS; i++)
        if (!bullets[i].active) return i;
    return -1;
}

static void bullet_delete(int bi)
{
    char msg[BUF_SIZE];
    snprintf(msg, sizeof(msg), "BDEL %d\n", bullets[bi].bid);
    send_to_peer(msg);
    bullets[bi].active = 0;
}

static void bullet_spawn(void)
{
    if (!player.active || player.hp <= 0) return;

    int bi = find_free_bullet();
    if (bi < 0) return;

    Bullet *b = &bullets[bi];
    b->active = 1;
    b->bid = nextBid++;
    b->ownerId = player.id;   // ✅ 这里就是 0
    b->dir = player.dir;

    // 你客户端画子弹用 (x,y) 当左上角，放在坦克中心附近即可
    b->x = player.x + TANK_SIZE / 2;
    b->y = player.y + TANK_SIZE / 2;

    // ✅ 必须对齐客户端解析：BSPAWN bid ownerId x y dir
    char msg[BUF_SIZE];
    snprintf(msg, sizeof(msg),
             "BSPAWN %d %d %d %d %d\n",
             b->bid, b->ownerId, b->x, b->y, (int)b->dir);
    send_to_peer(msg);
}

static void tick_bullets(void)
{
    char msg[BUF_SIZE];

    for (int bi = 0; bi < MAX_BULLETS; bi++) {
        Bullet *b = &bullets[bi];
        if (!b->active) continue;

        switch (b->dir) {
            case DIR_UP:    b->y -= BULLET_SPEED; break;
            case DIR_DOWN:  b->y += BULLET_SPEED; break;
            case DIR_LEFT:  b->x -= BULLET_SPEED; break;
            case DIR_RIGHT: b->x += BULLET_SPEED; break;
        }

        if (b->x < 0 || b->y < 0 || b->x > MAP_WIDTH || b->y > MAP_HEIGHT) {
            bullet_delete(bi);
            continue;
        }

        // ✅ 客户端解析：BPOS bid x y
        snprintf(msg, sizeof(msg), "BPOS %d %d %d\n", b->bid, b->x, b->y);
        send_to_peer(msg);
    }
}

static void handle_move(const char *dir)
{
    if (!player.active || player.hp <= 0) return;

    if (strcmp(dir, "UP") == 0)         { player.y -= MOVE_STEP; player.dir = DIR_UP; }
    else if (strcmp(dir, "DOWN") == 0)  { player.y += MOVE_STEP; player.dir = DIR_DOWN; }
    else if (strcmp(dir, "LEFT") == 0)  { player.x -= MOVE_STEP; player.dir = DIR_LEFT; }
    else if (strcmp(dir, "RIGHT") == 0) { player.x += MOVE_STEP; player.dir = DIR_RIGHT; }

    clamp_player(&player);
    send_state();
}

static void handle_line(char *line)
{
    if (!line || !*line) return;

    if (strncmp(line, "MOVE", 4) == 0) {
        char dir[16] = {0};
        if (sscanf(line, "MOVE %15s", dir) == 1) handle_move(dir);
    } else if (strncmp(line, "FIRE", 4) == 0) {
        bullet_spawn();
    } else {
        // HELLO 等握手包：忽略
    }
}

static void handle_datagram(char *buf)
{
    char *save = NULL;
    for (char *line = strtok_r(buf, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        size_t L = strlen(line);
        if (L > 0 && line[L - 1] == '\r') line[L - 1] = '\0';
        handle_line(line);
    }
}

static void lock_peer_and_init(const struct sockaddr_in *from, socklen_t from_len)
{
    peer_addr = *from;
    peer_len = from_len;
    peer_locked = 1;

    char ip[INET_ADDRSTRLEN] = {0};
    inet_ntop(AF_INET, &peer_addr.sin_addr, ip, sizeof(ip));
    printf("[SERVER][UDP] locked peer = %s:%d\n", ip, ntohs(peer_addr.sin_port));

    memset(&player, 0, sizeof(player));
    player.active = 1;
    player.id = 0;
    random_spawn_position(&player.x, &player.y);
    player.hp = MAX_HP;
    player.dir = DIR_UP;

    memset(bullets, 0, sizeof(bullets));
    nextBid = 1;

    // 对齐你的客户端协议
    send_to_peer("YOU 0\n");
    send_to_peer("JOIN 0\n");
    send_state();
}

int main(void)
{
    udp_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (udp_fd < 0) {
        perror("socket");
        return 1;
    }

    int yes = 1;
    (void)setsockopt(udp_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(PORT);

    if (bind(udp_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(udp_fd);
        return 1;
    }

    srand((unsigned)time(NULL));

    printf("[SERVER][UDP] one-to-one server on 0.0.0.0:%d\n", PORT);
    printf("[SERVER][UDP] waiting for first client datagram...\n");

    while (1) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(udp_fd, &rfds);

        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = TICK_USEC;

        int r = select(udp_fd + 1, &rfds, NULL, NULL, &tv);
        if (r < 0) {
            if (errno == EINTR) continue;
            perror("select");
            break;
        }

        // tick：推进子弹（即使没有输入）
        if (peer_locked) tick_bullets();

        if (r == 0) continue;
        if (!FD_ISSET(udp_fd, &rfds)) continue;

        char buffer[BUF_SIZE];
        struct sockaddr_in from;
        socklen_t from_len = sizeof(from);

        ssize_t n = recvfrom(udp_fd, buffer, sizeof(buffer) - 1, 0,
                             (struct sockaddr *)&from, &from_len);
        if (n < 0) {
            perror("recvfrom");
            continue;
        }
        buffer[n] = '\0';

        if (!peer_locked) {
            lock_peer_and_init(&from, from_len);
        } else {
            if (!same_peer(&from, &peer_addr)) {
                continue; // 丢弃其他地址
            }
        }

        handle_datagram(buffer);
    }

    close(udp_fd);
    return 0;
}
