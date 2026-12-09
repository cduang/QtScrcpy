#ifndef LANSCANNER_H
#define LANSCANNER_H

#include <QObject>
#include <QTcpSocket>
#include <QList>
#include <QStringList>
#include <QTimer>

// 局域网设备扫描器：在指定网段的 1..254 上探测端口（默认 5555），
// 通过异步 socket 并发探测，避免阻塞 UI。
class LanScanner : public QObject
{
    Q_OBJECT
public:
    explicit LanScanner(QObject *parent = nullptr);

    // 自动检测本机所有活跃网卡的 IPv4 网段并扫描（推荐）
    void startAuto(quint16 port = 5555, int timeoutMs = 1200);
    // 返回本机所有活跃网卡的网段前缀，形如 "192.168.10."
    static QStringList localNetworkPrefixes();
    // 从系统 ARP/邻居表读取同网段在线主机，作为 TCP 扫描被防火墙拦截时的兜底候选
    static QStringList neighborHosts(const QStringList &prefixes = QStringList());

    // baseIp 形如 "192.168.10.100"，取其前三个字节作为网段
    void start(const QString &baseIp, quint16 port = 5555, int timeoutMs = 500);
    bool isRunning() const { return m_running; }
    void stop();

signals:
    void deviceFound(const QString &address);
    void scanFinished(const QStringList &addresses);

private slots:
    void onSocketConnected();
    void onSocketError();
    void onTimeout();

private:
    void cleanupSockets();
    void scanTargets(const QStringList &prefixes, quint16 port, int timeoutMs);

private:
    QList<QTcpSocket *> m_sockets;
    QStringList m_found;
    QStringList m_targets;
    quint16 m_port = 5555;
    bool m_running = false;
    QTimer m_watchdog;
};

#endif // LANSCANNER_H
