#pragma once
#include <QWidget>
#include <QMap>
#include <QString>
#include "networkclient.h"

enum Direction { DIR_UP=0, DIR_DOWN, DIR_LEFT, DIR_RIGHT };

struct Tank {
    int x = 0;
    int y = 0;
    int hp = 100;
    Direction dir = DIR_UP;
    bool alive = true;
};

struct Bullet {
    int bid = 0;
    int ownerId = -1;
    int x = 0;
    int y = 0;
    Direction dir = DIR_UP;
    bool active = false;
};

class GameWindow : public QWidget
{
    Q_OBJECT
public:
    explicit GameWindow(QWidget *parent = nullptr);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private slots:
    void gameLoop();

private:
    int myId;
    QMap<int, Tank> tanks;

    /* 用 bid 管理子弹，保证删除的是“正确那颗” */
    QMap<int, Bullet> bullets;

    /* TCP按行缓冲（防粘包/拆包） */
    QString recvBuffer;

    void handleLine(const QString &line);
};
