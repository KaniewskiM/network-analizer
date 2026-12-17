#ifndef NETWORKSCANNER_H
#define NETWORKSCANNER_H

#include <QThread>
#include <QHostAddress>
#include <QThreadPool>
#include <QRunnable>
#include <QHostInfo>
#include <atomic>

class NetworkScanner : public QThread
{
    Q_OBJECT
public:
    explicit NetworkScanner(QObject *parent = nullptr);
    ~NetworkScanner();

    void startScan(const QList<quint32> &ipList, quint32 srcIp);
    void cancel();
    bool isScanning() const;

signals:
    void deviceDiscovered(const QString &ip, const QString &mac, const QString &hostname, int rtt);
    void progressUpdated(int current, int total);
    void scanFinished();

protected:
    void run() override;

private:
    bool performSendArp(quint32 ipHostOrder, QString &macStr);
    bool performIcmpPing(quint32 ipHostOrder, int &rtt);
    bool performTcpPing(quint32 ipHostOrder);

    QList<quint32> m_ipList;
    quint32 m_srcIp;
    std::atomic<bool> m_cancelRequested;
    std::atomic<bool> m_isScanning;

    friend class ScanTask;
};

class ScanTask : public QRunnable
{
public:
    ScanTask(quint32 ip, NetworkScanner *scanner, std::atomic<int> &scannedCount, int total);
    void run() override;

private:
    quint32 m_ip;
    NetworkScanner *m_scanner;
    std::atomic<int> &m_scannedCount;
    int m_total;
};

#endif // NETWORKSCANNER_H
