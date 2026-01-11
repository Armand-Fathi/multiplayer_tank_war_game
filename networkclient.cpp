#include "networkclient.h"
#include <QDebug>

NetworkClient::NetworkClient(QObject *parent)
    : QObject(parent)
{
}

void NetworkClient::connectToServer()
{
    qDebug() << "[NET] Trying to connect...";
    socket.connectToHost("127.0.0.1", 5000);

    connect(&socket, &QTcpSocket::connected, [](){
        qDebug() << "[NET] TCP CONNECTED";
    });

    connect(&socket, &QTcpSocket::disconnected, [](){
        qDebug() << "[NET] TCP DISCONNECTED";
    });

    connect(&socket, &QTcpSocket::readyRead,
            this, &NetworkClient::onData);
}

void NetworkClient::sendCmd(const QString &s)
{
    if (socket.state() == QAbstractSocket::ConnectedState) {
        socket.write((s + "\n").toUtf8());
    }
}

void NetworkClient::onData()
{
    while (socket.canReadLine()) {
        QString line = socket.readLine().trimmed();
        qDebug() << "[NET] FROM SERVER:" << line;

        if (line.startsWith("WELCOME")) {
            playerId = line.split(" ")[1].toInt();
        }
        else if (line.startsWith("STATE")) {
            emit stateLine(line);
        }
        else if (line.startsWith("BULLET")) {
            auto p = line.split(" ");
            emit bullet(p[1].toFloat(), p[2].toFloat());
        }
    }
}
