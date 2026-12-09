#include "lanscanner.h"

#include <QtGlobal>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QProcess>
#include <QRegExp>
#include <QDebug>

LanScanner::LanScanner(QObject *parent)
    : QObject(parent)
{
    m_watchdog.setSingleShot(true);
    connect(&m_watchdog, &QTimer::timeout, this, &LanScanner::onTimeout);
}

QStringList LanScanner::localNetworkPrefixes()
{
    QStringList prefixes;
    const QList<QNetworkInterface> ifaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : ifaces) {
        if (!(iface.flags() & QNetworkInterface::IsUp)) {
            continue;
        }
        if (iface.flags() & QNetworkInterface::IsLoopBack) {
            continue;
        }
        const QList<QNetworkAddressEntry> entries = iface.addressEntries();
        for (const QNetworkAddressEntry &entry : entries) {
            const QHostAddress addr = entry.ip();
            if (addr.protocol() != QAbstractSocket::IPv4Protocol || addr.isLoopback()) {
                continue;
            }
            const QString ip = addr.toString();
            // 跳过链路本地地址(APIPA)和明显无效的网段
            if (ip.startsWith("169.254.") || ip == "0.0.0.0") {
                continue;
            }
            const QStringList parts = ip.split('.');
            if (parts.size() != 4) {
                continue;
            }
            const QString prefix = parts.at(0) + "." + parts.at(1) + "." + parts.at(2) + ".";
            if (!prefixes.contains(prefix)) {
                prefixes.append(prefix);
            }
        }
    }
    return prefixes;
}

QStringList LanScanner::neighborHosts(const QStringList &prefixes)
{
    QStringList hosts;
    QProcess proc;
    proc.start("arp", QStringList() << "-a");
    if (!proc.waitForStarted(1000)) {
        return hosts;
    }
    proc.waitForFinished(3000);

    const QString output = QString::fromLocal8Bit(proc.readAllStandardOutput());
    const QStringList localIps = []() {
        QStringList result;
        for (const QHostAddress &addr : QNetworkInterface::allAddresses()) {
            result.append(addr.toString());
        }
        return result;
    }();

    for (const QString &line : output.split('\n', QString::SkipEmptyParts)) {
        const QStringList cols = line.trimmed().split(QRegExp("\\s+"), QString::SkipEmptyParts);
        if (cols.size() < 2) {
            continue;
        }
        const QString ip = cols.at(0);
        const QString mac = cols.at(1);
        // 合法 ARP 行第二列是 MAC 地址
        if (!mac.contains('-') && !mac.contains(':')) {
            continue;
        }
        const QStringList parts = ip.split('.');
        if (parts.size() != 4) {
            continue;
        }
        bool ok = true;
        for (const QString &part : parts) {
            const int value = part.toInt(&ok);
            if (!ok || value < 0 || value > 255) {
                ok = false;
                break;
            }
        }
        if (!ok || ip.endsWith(".255") || parts.at(0).toInt() >= 224) {
            continue;
        }
        if (localIps.contains(ip)) {
            continue;
        }
        bool inSubnet = prefixes.isEmpty();
        for (const QString &prefix : prefixes) {
            if (ip.startsWith(prefix)) {
                inSubnet = true;
                break;
            }
        }
        if (inSubnet && !hosts.contains(ip)) {
            hosts.append(ip);
        }
    }
    return hosts;
}

void LanScanner::startAuto(quint16 port, int timeoutMs)
{
    scanTargets(localNetworkPrefixes(), port, timeoutMs);
}

void LanScanner::start(const QString &baseIp, quint16 port, int timeoutMs)
{
    const QStringList parts = baseIp.split('.');
    if (parts.size() != 4) {
        stop();
        emit scanFinished(QStringList());
        return;
    }
    scanTargets(QStringList() << (parts.at(0) + "." + parts.at(1) + "." + parts.at(2) + "."),
                port, timeoutMs);
}

void LanScanner::scanTargets(const QStringList &prefixes, quint16 port, int timeoutMs)
{
    stop();

    m_port = port;
    m_found.clear();
    m_targets.clear();
    for (const QString &prefix : prefixes) {
        for (int i = 1; i <= 254; ++i) {
            const QString ip = prefix + QString::number(i);
            if (!m_targets.contains(ip)) {
                m_targets.append(ip);
            }
        }
    }

    if (m_targets.isEmpty()) {
        emit scanFinished(QStringList());
        return;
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
