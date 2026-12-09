#include "lanscanner.h"

#include <QtGlobal>
#include <QHostAddress>
#include <QDebug>

LanScanner::LanScanner(QObject *parent)
    : QObject(parent)
{
    m_watchdog.setSingleShot(true);
    connect(&m_watchdog, &QTimer::timeout, this, &LanScanner::onTimeout);
}

void LanScanner::start(const QString &baseIp, quint16 port, int timeoutMs)
{
    stop();

    QStringList parts = baseIp.split('.');
    if (parts.size() != 4) {
        emit scanFinished(QStringList());
        return;
    }
    const QString prefix = parts.at(0) + "." + parts.at(1) + "." + parts.at(2) + ".";
    m_port = port;
    m_found.clear();
    m_targets.clear();
    for (int i = 1; i <= 254; ++i) {
        m_targets.append(prefix + QString::number(i));
    }

    m_running = true;
    for (const QString &ip : m_targets) {
        QTcpSocket *socket = new QTcpSocket(this);
        m_sockets.append(socket);
        socket->setProperty("target", ip);
        connect(socket, &QTcpSocket::connected, this, &LanScanner::onSocketConnected);
#if (QT_VERSION >= QT_VERSION_CHECK(5, 15, 0))
        connect(socket, &QTcpSocket::errorOccurred, this, &LanScanner::onSocketError);
#else
        connect(socket,
                static_cast<void (QTcpSocket::*)(QAbstractSocket::SocketError)>(&QTcpSocket::error),
                this, &LanScanner::onSocketError);
#endif
        socket->connectToHost(QHostAddress(ip), m_port, QIODevice::ReadOnly);
    }

    m_watchdog.start(timeoutMs);
}

void LanScanner::stop()
{
    m_watchdog.stop();
    cleanupSockets();
    m_running = false;
}

void LanScanner::cleanupSockets()
{
    for (QTcpSocket *socket : m_sockets) {
        if (!socket) {
            continue;
        }
        disconnect(socket, nullptr, this, nullptr);
        socket->abort();
        socket->deleteLater();
    }
    m_sockets.clear();
}

void LanScanner::onSocketConnected()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket) {
        return;
    }
    const QString ip = socket->property("target").toString();
    if (!ip.isEmpty() && !m_found.contains(ip)) {
        m_found.append(ip);
        emit deviceFound(ip + ":" + QString::number(m_port));
    }
    socket->disconnectFromHost();
}

void LanScanner::onSocketError()
{
    // 连接失败是绝大多数 IP 的常态，无需处理；socket 在超时统一清理
    Q_UNUSED(sender());
}

void LanScanner::onTimeout()
{
    if (!m_running) {
        return;
    }
    m_running = false;
    cleanupSockets();
    emit scanFinished(m_found);
}
