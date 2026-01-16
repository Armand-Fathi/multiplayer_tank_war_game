#include "gamewindow.h"
#include <QPainter>
#include <QKeyEvent>
#include <QTimer>
#include <QStringList>

#include <cstdio>

#define WINDOW_W 800
#define WINDOW_H 600
#define TANK_SIZE 40
#define BULLET_SIZE 8

GameWindow::GameWindow(QWidget *parent)
    : QWidget(parent), myId(-1)
{
    setFixedSize(WINDOW_W, WINDOW_H);
    setFocusPolicy(Qt::StrongFocus);

    net_connect("127.0.0.1", 5000);

    QTimer *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &GameWindow::gameLoop);
    timer->start(30);
}

void GameWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Up) {
        net_send("MOVE UP\n");
    } else if (event->key() == Qt::Key_Down) {
        net_send("MOVE DOWN\n");
    } else if (event->key() == Qt::Key_Left) {
        net_send("MOVE LEFT\n");
    } else if (event->key() == Qt::Key_Right) {
        net_send("MOVE RIGHT\n");
    } else if (event->key() == Qt::Key_Space) {
        net_send("FIRE\n");
    }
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

    /* ✅ 重生 */
    if (t[0] == "RESPAWN" && t.size() >= 6) {
        int id = t[1].toInt();
        Tank &tk = tanks[id];
        tk.x = t[2].toInt();
        tk.y = t[3].toInt();
        tk.dir = (Direction)t[4].toInt();
        tk.hp  = t[5].toInt();
        tk.alive = true;
        return;
    }

    /* ✅ 子弹由服务器同步：生成/移动/删除 */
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

void GameWindow::gameLoop()
{
    /* 非阻塞读取：把所有可读数据拼到 recvBuffer，再按 \n 拆行 */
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

    /* 坦克 + 炮筒 + 血条 */
    for (auto it = tanks.begin(); it != tanks.end(); ++it) {
        const int id = it.key();
        const Tank &t = it.value();
        if (!t.alive) continue;

        p.setBrush(id == myId ? Qt::blue : Qt::darkGreen);
        p.drawRect(t.x, t.y, TANK_SIZE, TANK_SIZE);

        /* 炮筒 */
        p.setBrush(Qt::black);
        if (t.dir == DIR_UP)    p.drawRect(t.x + 18, t.y - 10, 4, 10);
        if (t.dir == DIR_DOWN)  p.drawRect(t.x + 18, t.y + TANK_SIZE, 4, 10);
        if (t.dir == DIR_LEFT)  p.drawRect(t.x - 10, t.y + 18, 10, 4);
        if (t.dir == DIR_RIGHT) p.drawRect(t.x + TANK_SIZE, t.y + 18, 10, 4);

        /* 血条 */
        p.setBrush(Qt::red);
        int hpw = (t.hp * TANK_SIZE) / 100;
        if (hpw < 0) hpw = 0;
        p.drawRect(t.x, t.y - 8, hpw, 5);
    }

    /* 子弹（服务器同步） */
    p.setBrush(Qt::black);
    for (auto it = bullets.begin(); it != bullets.end(); ++it) {
        const Bullet &b = it.value();
        if (!b.active) continue;
        p.drawRect(b.x, b.y, BULLET_SIZE, BULLET_SIZE);
    }
}
