#pragma once
#include <QMainWindow>
#include <QMap>
#include <QPointF>
#include "networkclient.h"

QT_BEGIN_NAMESPACE
namespace Ui { class GameWindow; }
QT_END_NAMESPACE

struct Tank {
    int id;
    float x, y;
    int dir;
    int hp;
};

class GameWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit GameWindow(QWidget *parent = nullptr);
    ~GameWindow();

protected:
    void paintEvent(QPaintEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    // 先别加 keyRelease，避免误断线

private slots:
    void onState(QString);
    void onBullet(float, float);

private:
    Ui::GameWindow *ui;
    NetworkClient net;

    QMap<int, Tank> tanks;
    QVector<QPointF> bullets;
};
