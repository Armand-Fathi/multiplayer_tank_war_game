#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <time.h>

#define PORT 5000
#define MAX_PLAYERS 10
#define BUF_SIZE 256
#define INBUF_SIZE 1024

/* ================= 游戏常量 ================= */
#define MAP_WIDTH 800
#define MAP_HEIGHT 600
#define TANK_SIZE 40
#define MOVE_STEP 10
#define MAX_HP 100

/* 子弹（服务器权威） */
#define MAX_BULLETS 256
#define BULLET_SPEED 15
#define BULLET_RADIUS 4
#define BULLET_DAMAGE 25

/* 服务器帧率（select timeout） */
#define TICK_USEC 30000  // 30ms

/* 重生：约 3 秒 */
#define RESPAWN_TICKS 100  // 100 * 30ms = 3s

typedef enum { DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT } Direction;

typedef struct {
    int active;
    int id;
    int sockfd;
    int x, y;
    int hp;
    Direction dir;

    /* TCP按行缓冲 */
    char inbuf[INBUF_SIZE];
    int  inbuf_len;

    /* 重生倒计时：>0 表示死亡等待重生 */
    int respawn_ticks;
} Player;

typedef struct {
    int active;
    int bid;
    int ownerId;
    int x, y;
    Direction dir;
} Bullet;

static Player players[MAX_PLAYERS];
static Bullet bullets[MAX_BULLETS];
static int nextBid = 1;

/* ================= 随机出生点（放到前面避免隐式声明） ================= */

static void random_spawn_position(int *out_x, int *out_y)
{
    /* 保证坦克完整在地图内 */
    int min_x = 0;
    int min_y = 0;
    int max_x = MAP_WIDTH  - TANK_SIZE;
    int max_y = MAP_HEIGHT - TANK_SIZE;

    *out_x = min_x + rand() % (max_x - min_x + 1);
    *out_y = min_y + rand() % (max_y - min_y + 1);
}

/* ================= 工具函数 ================= */

static void send_to(int fd, const char *msg) {
    size_t len = strlen(msg);
    size_t off = 0;
    while (off < len) {
        ssize_t n = send(fd, msg + off, len - off, 0);
        if (n <= 0) return;
        off += (size_t)n;
    }
}

static void broadcast(const char *msg) {
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].active) send_to(players[i].sockfd, msg);
    }
}

static int find_free_player() {
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (!players[i].active) return i;
    return -1;
}

static int find_free_bullet() {
    for (int i = 0; i < MAX_BULLETS; i++)
        if (!bullets[i].active) return i;
    return -1;
}

static void clamp_position(Player *p) {
    if (p->x < 0) p->x = 0;
    if (p->y < 0) p->y = 0;
    if (p->x > MAP_WIDTH - TANK_SIZE)  p->x = MAP_WIDTH - TANK_SIZE;
    if (p->y > MAP_HEIGHT - TANK_SIZE) p->y = MAP_HEIGHT - TANK_SIZE;
}

static void broadcast_states() {
    char msg[BUF_SIZE];
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (!players[i].active) continue;
        snprintf(msg, sizeof(msg),
                 "STATE %d %d %d %d %d\n",
                 players[i].id, players[i].x, players[i].y,
                 players[i].dir, players[i].hp);
        broadcast(msg);
    }
}

/* 让新加入的人看到当前场上的子弹（中途加入不“空屏”） */
static void send_existing_bullets(int fd) {
    char msg[BUF_SIZE];
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!bullets[i].active) continue;
        snprintf(msg, sizeof(msg),
                 "BSPAWN %d %d %d %d %d\n",
                 bullets[i].bid, bullets[i].ownerId,
                 bullets[i].x, bullets[i].y, bullets[i].dir);
        send_to(fd, msg);
    }
}

/* ================= 复活逻辑 ================= */

static void respawn_player(Player *p)
{
    random_spawn_position(&p->x, &p->y);
    p->hp = MAX_HP;
    p->dir = DIR_UP;
    p->respawn_ticks = 0;

    char msg[BUF_SIZE];
    snprintf(msg, sizeof(msg),
             "RESPAWN %d %d %d %d %d\n",
             p->id, p->x, p->y, p->dir, p->hp);
    broadcast(msg);

    broadcast_states();
}

static void tick_respawn() {
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (!players[i].active) continue;

        if (players[i].respawn_ticks > 0) {
            players[i].respawn_ticks--;
            if (players[i].respawn_ticks == 0) {
                respawn_player(&players[i]);
            }
        }
    }
}

/* ================= 子弹逻辑（服务器权威） ================= */

/* 点 vs 矩形（扩张半径），贴脸也能命中 */
static int bullet_hits_player(const Bullet *b, const Player *t) {
    int left   = t->x - BULLET_RADIUS;
    int right  = t->x + TANK_SIZE + BULLET_RADIUS;
    int top    = t->y - BULLET_RADIUS;
    int bottom = t->y + TANK_SIZE + BULLET_RADIUS;

    return (b->x >= left && b->x <= right && b->y >= top && b->y <= bottom);
}

static void delete_bullet(int bi) {
    char msg[BUF_SIZE];
    snprintf(msg, sizeof(msg), "BDEL %d\n", bullets[bi].bid);
    broadcast(msg);
    bullets[bi].active = 0;
}

/* FIRE：只生成子弹，不瞬时命中 */
static void handle_fire(Player *attacker) {
    /* 死亡等待重生：禁止开火 */
    if (attacker->hp <= 0 || attacker->respawn_ticks > 0) return;

    int bi = find_free_bullet();
    if (bi < 0) return;

    Bullet *b = &bullets[bi];
    b->active = 1;
    b->bid = nextBid++;
    b->ownerId = attacker->id;
    b->dir = attacker->dir;

    b->x = attacker->x + TANK_SIZE / 2;
    b->y = attacker->y + TANK_SIZE / 2;

    char msg[BUF_SIZE];
    snprintf(msg, sizeof(msg),
             "BSPAWN %d %d %d %d %d\n",
             b->bid, b->ownerId, b->x, b->y, b->dir);
    broadcast(msg);
}

static void tick_bullets() {
    char msg[BUF_SIZE];

    for (int bi = 0; bi < MAX_BULLETS; bi++) {
        Bullet *b = &bullets[bi];
        if (!b->active) continue;

        /* 移动 */
        if (b->dir == DIR_UP)    b->y -= BULLET_SPEED;
        if (b->dir == DIR_DOWN)  b->y += BULLET_SPEED;
        if (b->dir == DIR_LEFT)  b->x -= BULLET_SPEED;
        if (b->dir == DIR_RIGHT) b->x += BULLET_SPEED;

        /* 出界：子弹消失 */
        if (b->x < 0 || b->y < 0 || b->x > MAP_WIDTH || b->y > MAP_HEIGHT) {
            delete_bullet(bi);
            continue;
        }

        /* 命中检测（服务器判定） */
        for (int pi = 0; pi < MAX_PLAYERS; pi++) {
            Player *victim = &players[pi];
            if (!victim->active) continue;
            if (victim->id == b->ownerId) continue;
            if (victim->hp <= 0 || victim->respawn_ticks > 0) continue;

            if (bullet_hits_player(b, victim)) {
                victim->hp -= BULLET_DAMAGE;
                if (victim->hp < 0) victim->hp = 0;

                snprintf(msg, sizeof(msg),
                         "HIT %d %d %d\n",
                         b->ownerId, victim->id, victim->hp);
                broadcast(msg);

                /* 命中子弹立刻消失（全客户端一致） */
                delete_bullet(bi);

                if (victim->hp <= 0) {
                    snprintf(msg, sizeof(msg),
                             "KILL %d %d\n",
                             b->ownerId, victim->id);
                    broadcast(msg);

                    /* 不断线、不LEAVE：进入等待重生 */
                    victim->respawn_ticks = RESPAWN_TICKS;
                }

                broadcast_states();
                goto next_bullet;
            }
        }

        /* 没命中：广播子弹位置（所有客户端看一致） */
        snprintf(msg, sizeof(msg), "BPOS %d %d %d\n", b->bid, b->x, b->y);
        broadcast(msg);

    next_bullet:
        ;
    }
}

/* ================= 玩家逻辑 ================= */

static void handle_move(Player *p, const char *dir) {
    /* 死亡等待重生：禁止移动 */
    if (p->hp <= 0 || p->respawn_ticks > 0) return;

    if (strcmp(dir, "UP") == 0)    { p->y -= MOVE_STEP; p->dir = DIR_UP; }
    if (strcmp(dir, "DOWN") == 0)  { p->y += MOVE_STEP; p->dir = DIR_DOWN; }
    if (strcmp(dir, "LEFT") == 0)  { p->x -= MOVE_STEP; p->dir = DIR_LEFT; }
    if (strcmp(dir, "RIGHT") == 0) { p->x += MOVE_STEP; p->dir = DIR_RIGHT; }

    clamp_position(p);
    broadcast_states();
}

/* ================= TCP按行协议解析 ================= */

static void handle_client_line(Player *p, const char *line) {
    if (strncmp(line, "MOVE", 4) == 0) {
        char dir[16] = {0};
        if (sscanf(line, "MOVE %15s", dir) == 1) handle_move(p, dir);
    } else if (strncmp(line, "FIRE", 4) == 0) {
        handle_fire(p);
    }
}

/* ================= 主程序 ================= */

int main() {
    int server_fd;
    struct sockaddr_in addr;

    memset(players, 0, sizeof(players));
    memset(bullets, 0, sizeof(bullets));

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) { perror("socket"); exit(1); }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind"); exit(1);
    }
    if (listen(server_fd, 5) < 0) {
        perror("listen"); exit(1);
    }

    srand((unsigned int)time(NULL));

    printf("[SERVER] Running on port %d\n", PORT);

    fd_set readfds;
    char buffer[BUF_SIZE];

    while (1) {
        FD_ZERO(&readfds);
        FD_SET(server_fd, &readfds);
        int maxfd = server_fd;

        for (int i = 0; i < MAX_PLAYERS; i++) {
            if (players[i].active) {
                FD_SET(players[i].sockfd, &readfds);
                if (players[i].sockfd > maxfd) maxfd = players[i].sockfd;
            }
        }

        /* tick */
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = TICK_USEC;
        select(maxfd + 1, &readfds, NULL, NULL, &tv);

        tick_bullets();
        tick_respawn();

        /* 新连接 */
        if (FD_ISSET(server_fd, &readfds)) {
            int client_fd = accept(server_fd, NULL, NULL);
            int idx = find_free_player();
            if (idx == -1) {
                close(client_fd);
            } else {
                Player *p = &players[idx];
                p->active = 1;
                p->id = idx;
                p->sockfd = client_fd;

                random_spawn_position(&p->x, &p->y);
                p->hp = MAX_HP;
                p->dir = DIR_UP;

                p->inbuf_len = 0;
                p->respawn_ticks = 0;

                char msg[BUF_SIZE];
                snprintf(msg, sizeof(msg), "YOU %d\n", p->id);
                send_to(client_fd, msg);

                snprintf(msg, sizeof(msg), "JOIN %d\n", p->id);
                broadcast(msg);

                broadcast_states();
                send_existing_bullets(client_fd);
            }
        }

        /* 客户端消息（按行处理） */
        for (int i = 0; i < MAX_PLAYERS; i++) {
            if (!players[i].active) continue;
            int fd = players[i].sockfd;
            if (!FD_ISSET(fd, &readfds)) continue;

            int n = recv(fd, buffer, BUF_SIZE, 0);
            if (n <= 0) {
                int leftId = players[i].id;
                close(players[i].sockfd);
                players[i].active = 0;
                players[i].inbuf_len = 0;

                char msg[BUF_SIZE];
                snprintf(msg, sizeof(msg), "LEAVE %d\n", leftId);
                broadcast(msg);
                broadcast_states();
                continue;
            }

            Player *p = &players[i];

            if (p->inbuf_len + n >= INBUF_SIZE) p->inbuf_len = 0;
            memcpy(p->inbuf + p->inbuf_len, buffer, (size_t)n);
            p->inbuf_len += n;

            int start = 0;
            for (int k = 0; k < p->inbuf_len; k++) {
                if (p->inbuf[k] == '\n') {
                    int linelen = k - start;
                    if (linelen > 0) {
                        char line[256];
                        int copylen = linelen < 255 ? linelen : 255;
                        memcpy(line, p->inbuf + start, (size_t)copylen);
                        line[copylen] = '\0';
                        if (copylen > 0 && line[copylen - 1] == '\r') line[copylen - 1] = '\0';
                        handle_client_line(p, line);
                    }
                    start = k + 1;
                }
            }

            if (start > 0) {
                int remain = p->inbuf_len - start;
                if (remain > 0) memmove(p->inbuf, p->inbuf + start, (size_t)remain);
                p->inbuf_len = remain;
            }
        }
    }

    return 0;
}
