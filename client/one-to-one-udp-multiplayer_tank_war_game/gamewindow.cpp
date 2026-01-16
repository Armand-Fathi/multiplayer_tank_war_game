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

    // 连接到UDP服务器
    net_connect("127.0.0.1", 5000);

    // 定时器每30ms调用一次游戏循环
    QTimer *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &GameWindow::gameLoop);
    timer->start(30);
}

void GameWindow::handleLine(const QString &line)
{
    if (line.isEmpty()) return;
    QStringList t = line.split(' ', Qt::SkipEmptyParts);
    if (t.isEmpty()) return;

    if (t[0] == "YOU" && t.size() >= 2) {
        myId = t[1].toInt();
        if (!tanks.contains(myId)) tanks[myId] = Tank{};
        printf("[CLIENT] I am player %d\n", myId);
        return;
    }

    if (t[0] == "JOIN" && t.size() >= 2) {
        int id = t[1].toInt();
        if (!tanks.contains(id)) tanks[id] = Tank{};
        return;
    }

    if (t[0] == "LEAVE" && t.size() >= 2) {
        int id = t[1].toInt();
        tanks.remove(id);
        return;
    }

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

    if (t[0] == "HIT" && t.size() >= 4) {
        int victim = t[2].toInt();
        int hp = t[3].toInt();
        Tank &vk = tanks[victim];
        vk.hp = hp;
        vk.alive = (hp > 0);
        return;
    }

    if (t[0] == "KILL" && t.size() >= 3) {
        int victim = t[2].toInt();
        if (tanks.contains(victim)) {
            tanks[victim].hp = 0;
            tanks[victim].alive = false;
        }
        return;
    }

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

    if (t[0] == "BPOS" && t.size() >= 4) {
        int bid = t[1].toInt();
        if (bullets.contains(bid)) {
            bullets[bid].x = t[2].toInt();
            bullets[bid].y = t[3].toInt();
            bullets[bid].active = true;
        }
        return;
    }

    if (t[0] == "BDEL" && t.size() >= 2) {
        int bid = t[1].toInt();
        bullets.remove(bid);
        return;
    }
}

void GameWindow::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Up) net_send("MOVE UP\n");
    else if (e->key() == Qt::Key_Down) net_send("MOVE DOWN\n");
    else if (e->key() == Qt::Key_Left) net_send("MOVE LEFT\n");
    else if (e->key() == Qt::Key_Right) net_send("MOVE RIGHT\n");
    else if (e->key() == Qt::Key_Space) net_send("FIRE\n");
}

void GameWindow::gameLoop()
{
    while (true) {
        char buf[512];
        int n = net_recv(buf, (int)sizeof(buf) - 1);
        if (n <= 0) break;
        buf[n] = 0;
        recvBuffer += QString::fromUtf8(buf);
    }

    int pos;
    while ((pos = recvBuffer.indexOf('\n')) != -1) {
        QString line = recvBuffer.left(pos).trimmed();
        recvBuffer.remove(0, pos + 1);
        handleLine(line);
    }

    update();
}

void GameWindow::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), Qt::white);

    // 绘制坦克和炮筒
    for (auto it = tanks.begin(); it != tanks.end(); ++it) {
        int id = it.key();
        const Tank &t = it.value();
        if (!t.alive) continue;

        p.setBrush(id == myId ? Qt::blue : Qt::darkGreen);
        p.drawRect(t.x, t.y, TANK_SIZE, TANK_SIZE);

        // 炮筒的方向
        p.setBrush(Qt::black);
        if (t.dir == DIR_UP)    p.drawRect(t.x + 18, t.y - 10, 4, 10);
        if (t.dir == DIR_DOWN)  p.drawRect(t.x + 18, t.y + TANK_SIZE, 4, 10);
        if (t.dir == DIR_LEFT)  p.drawRect(t.x - 10, t.y + 18, 10, 4);
        if (t.dir == DIR_RIGHT) p.drawRect(t.x + TANK_SIZE, t.y + 18, 10, 4);

        // 绘制血条
        p.setBrush(Qt::red);
        int hpw = (t.hp * TANK_SIZE) / 100;
        if (hpw < 0) hpw = 0;
        p.drawRect(t.x, t.y - 8, hpw, 5);
    }

    // 绘制子弹
    p.setBrush(Qt::black);
    for (auto it = bullets.begin(); it != bullets.end(); ++it) {
        const Bullet &b = it.value();
        if (!b.active) continue;
        p.drawRect(b.x, b.y, BULLET_SIZE, BULLET_SIZE);
    }
}
