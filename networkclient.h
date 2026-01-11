#pragma once
#include <QTcpSocket>
#include <QObject>

class NetworkClient : public QObject {
    Q_OBJECT
public:
    explicit NetworkClient(QObject *parent = nullptr);

    void connectToServer();
    void sendCmd(const QString&);

    QTcpSocket socket;
    int playerId = -1;

signals:
    void stateLine(QString);
    void bullet(float x, float y);

private slots:
    void onData();
};
