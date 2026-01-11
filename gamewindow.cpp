#include "gamewindow.h"
#include "ui_gamewindow.h"
#include <QPainter>
#include <QKeyEvent>
#include <QTimer>
#include <QDebug>

GameWindow::GameWindow(QWidget *parent)
    : QMainWindow(parent),
    ui(new Ui::GameWindow)
{
    ui->setupUi(this);        // 🔥 必须
    resize(800, 600);

    qDebug() << "[UI] GameWindow ctor";

    // 网络信号
    connect(&net, &NetworkClient::stateLine,
            this, &GameWindow::onState);
    connect(&net, &NetworkClient::bullet,
            this, &GameWindow::onBullet);

    // 发起 TCP 连接
    net.connectToServer();

    // 刷新定时器
    QTimer *timer = new QTimer(this);
    connect(timer, &QTimer::timeout,
            this, QOverload<>::of(&GameWindow::update));
    timer->start(16); // ~60 FPS
}

GameWindow::~GameWindow()
{
    delete ui;
}

void GameWindow::onState(QString s)
{
    auto p = s.split(" ");
    int id = p[1].toInt();

    Tank &t = tanks[id];
    t.id = id;
    t.x  = p[2].toFloat();
    t.y  = p[3].toFloat();
    t.dir = p[4].toInt();
    t.hp  = p[5].toInt();
}

void GameWindow::onBullet(float x, float y)
{
    bullets.push_back(QPointF(x, y));
    if (bullets.size() > 200)
        bullets.pop_front();
}

void GameWindow::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), Qt::white);

    // 坦克
    for (auto &t : tanks) {
        if (t.hp <= 0) continue;
        p.setBrush(Qt::green);
        p.drawRect(t.x - 15, t.y - 15, 30, 30);

        QPoint c(t.x, t.y), g = c;
        if (t.dir == 0) g += QPoint(0, -20);
        if (t.dir == 1) g += QPoint(20, 0);
        if (t.dir == 2) g += QPoint(0, 20);
        if (t.dir == 3) g += QPoint(-20, 0);
        p.drawLine(c, g);

        p.drawText(t.x - 10, t.y - 20,
                   QString::number(t.hp));
    }

    // 子弹
    p.setBrush(Qt::black);
    for (auto &b : bullets)
        p.drawEllipse(b, 3, 3);
}

void GameWindow::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_W) net.sendCmd("MOVE UP");
    if (e->key() == Qt::Key_S) net.sendCmd("MOVE DOWN");
    if (e->key() == Qt::Key_A) net.sendCmd("MOVE LEFT");
    if (e->key() == Qt::Key_D) net.sendCmd("MOVE RIGHT");
    if (e->key() == Qt::Key_Space) net.sendCmd("SHOOT");
}
