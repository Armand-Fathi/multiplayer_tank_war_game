#include "gamewindow.h"
#include <QPainter>
#include <QKeyEvent>
#include <QTimer>
#include <QStringList>
#include <cstdio>

#define W 800
#define H 600
#define TANK_SIZE 40
#define BULLET_SIZE 8

GameWindow::GameWindow(QWidget *parent)
    : QWidget(parent), myId(-1)
{
    setFixedSize(W, H);
    setFocusPolicy(Qt::StrongFocus);

    // 调用 TCP 版本的 net_connect
    // 默认连接本地 5000 端口
    if (net_connect("127.0.0.1", 5000) < 0) {
        printf("[CLIENT] Failed to connect to server!\n");
    }

    // 设置 30ms 的定时器，驱动游戏逻辑和网络接收
    QTimer *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &GameWindow::gameLoop);
    timer->start(30);
}

void GameWindow::handleLine(const QString &line)
{
    if (line.isEmpty()) return;
    QStringList t = line.split(' ', Qt::SkipEmptyParts);
    if (t.isEmpty()) return;

    // 分配 ID 指令
    if (t[0] == "YOU" && t.size() >= 2) {
        myId = t[1].toInt();
        if (!tanks.contains(myId)) tanks[myId] = Tank{};
        return;
    }

    // 玩家加入指令
    if (t[0] == "JOIN" && t.size() >= 2) {
        int id = t[1].toInt();
        if (!tanks.contains(id)) tanks[id] = Tank{};
        return;
    }

    // 状态更新：位置、方向、血量
    if (t[0] == "STATE" && t.size() >= 6) {
        int id = t[1].toInt();
        Tank &tk = tanks[id];
        tk.x = t[2].toInt();
        tk.y = t[3].toInt();
        tk.dir = (Direction)t[4].toInt();
        tk.hp  = t[5].toInt();
        tk.alive = (tk.hp > 0);
        return;
    }

    // 子弹生成
    if (t[0] == "BSPAWN" && t.size() >= 6) {
        int bid = t[1].toInt();
        Bullet b;
        b.active = true;
        b.bid = bid;
        b.ownerId = t[2].toInt();
        b.x = t[3].toInt();
        b.y = t[4].toInt();
        b.dir = (Direction)t[5].toInt();
        bullets[bid] = b;
        return;
    }

    // 子弹位置更新
    if (t[0] == "BPOS" && t.size() >= 4) {
        int bid = t[1].toInt();
        if (bullets.contains(bid)) {
            bullets[bid].x = t[2].toInt();
            bullets[bid].y = t[3].toInt();
        }
        return;
    }

    // 子弹销毁
    if (t[0] == "BDEL" && t.size() >= 2) {
        int bid = t[1].toInt();
        bullets.remove(bid);
        return;
    }
}

void GameWindow::keyPressEvent(QKeyEvent *e)
{
    // 向服务端发送原始指令请求
    if (e->key() == Qt::Key_Up) net_send("MOVE UP\n");
    else if (e->key() == Qt::Key_Down) net_send("MOVE DOWN\n");
    else if (e->key() == Qt::Key_Left) net_send("MOVE LEFT\n");
    else if (e->key() == Qt::Key_Right) net_send("MOVE RIGHT\n");
    else if (e->key() == Qt::Key_Space) net_send("FIRE\n");
}

void GameWindow::gameLoop()
{
    // 1. 接收网络数据并存入缓冲区
    while (true) {
        char buf[512];
        int n = net_recv(buf, (int)sizeof(buf) - 1);
        if (n <= 0) break;
        buf[n] = 0;
        recvBuffer += QString::fromUtf8(buf);
    }

    // 2. 处理缓冲区中的完整行（解决 TCP 粘包问题）
    int pos;
    while ((pos = recvBuffer.indexOf('\n')) != -1) {
        QString line = recvBuffer.left(pos).trimmed();
        recvBuffer.remove(0, pos + 1);
        handleLine(line);
    }

    // 3. 触发重绘
    update();
}

void GameWindow::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), Qt::white); // 白色背景

    // 绘制所有坦克
    for (auto it = tanks.begin(); it != tanks.end(); ++it) {
        int id = it.key();
        const Tank &t = it.value();
        if (!t.alive) continue;

        // 自己是蓝色，别人是绿色
        p.setBrush(id == myId ? Qt::blue : Qt::darkGreen);
        p.drawRect(t.x, t.y, TANK_SIZE, TANK_SIZE);

        // 绘制炮筒
        p.setBrush(Qt::black);
        if (t.dir == DIR_UP)    p.drawRect(t.x + 18, t.y - 10, 4, 10);
        if (t.dir == DIR_DOWN)  p.drawRect(t.x + 18, t.y + TANK_SIZE, 4, 10);
        if (t.dir == DIR_LEFT)  p.drawRect(t.x - 10, t.y + 18, 10, 4);
        if (t.dir == DIR_RIGHT) p.drawRect(t.x + TANK_SIZE, t.y + 18, 10, 4);

        // 绘制简易血条
        p.setBrush(Qt::red);
        int hpw = (t.hp * TANK_SIZE) / 100;
        p.drawRect(t.x, t.y - 8, qMax(0, hpw), 5);
    }

    // 绘制所有子弹
    p.setBrush(Qt::black);
    for (auto it = bullets.begin(); it != bullets.end(); ++it) {
        const Bullet &b = it.value();
        p.drawRect(b.x, b.y, BULLET_SIZE, BULLET_SIZE);
    }
}
