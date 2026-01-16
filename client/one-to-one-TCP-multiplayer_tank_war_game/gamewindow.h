#pragma once
#include <QWidget>
#include <QMap>
#include <QString>

// 引入 C 语言编写的网络库接口
extern "C" {
#include "networkclient.h"
}

// 方向枚举，必须与服务端一致
enum Direction { DIR_UP=0, DIR_DOWN, DIR_LEFT, DIR_RIGHT };

// 坦克结构体：存储位置、血量和存活状态
struct Tank {
    int x = 0;
    int y = 0;
    int hp = 100;
    Direction dir = DIR_UP;
    bool alive = true;
};

// 子弹结构体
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
    // 事件处理：键盘输入与图形绘制
    void keyPressEvent(QKeyEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private slots:
    // 游戏主循环定时器回调
    void gameLoop();

private:
    int myId;                    // 自己的玩家 ID
    QMap<int, Tank> tanks;       // 所有坦克的映射
    QMap<int, Bullet> bullets;   // 所有子弹的映射

    QString recvBuffer;          // TCP 按行缓冲字符串
    void handleLine(const QString &line); // 解析单行指令
};
