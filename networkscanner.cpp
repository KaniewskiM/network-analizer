#include "networkscanner.h"

#ifdef Q_OS_WIN
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#endif

#include <QDebug>
#include <QtEndian>
#include <QTcpSocket>
#include <QElapsedTimer>

NetworkScanner::NetworkScanner(QObject *parent)
    : QThread(parent)
    , m_srcIp(0)
    , m_cancelRequested(false)
    , m_isScanning(false)
{
}

NetworkScanner::~NetworkScanner()
{
    cancel();
    wait();
}

void NetworkScanner::startScan(const QList<quint32> &ipList, quint32 srcIp)
{
    if (m_isScanning) {
        return;
    }
    m_ipList = ipList;
    m_srcIp = srcIp;
    m_cancelRequested = false;
    m_isScanning = true;
    start();
}

void NetworkScanner::cancel()
{
    m_cancelRequested = true;
}

bool NetworkScanner::isScanning() const
{
    return m_isScanning;
}

bool NetworkScanner::performSendArp(quint32 ipHostOrder, QString &macStr)
{
#ifdef Q_OS_WIN
    ULONG destIp = qToBigEndian(ipHostOrder);
    ULONG srcIp = qToBigEndian(m_srcIp); // Bind to selected interface IP to route correctly
    ULONG macAddr[2] = {0};
    ULONG physAddrLen = 6;

    DWORD retVal = SendARP(destIp, srcIp, macAddr, &physAddrLen);
    if (retVal == NO_ERROR) {
        BYTE *bMac = (BYTE *)macAddr;
        macStr = QString("%1:%2:%3:%4:%5:%6")
                     .arg(bMac[0], 2, 16, QChar('0'))
                     .arg(bMac[1], 2, 16, QChar('0'))
                     .arg(bMac[2], 2, 16, QChar('0'))
                     .arg(bMac[3], 2, 16, QChar('0'))
                     .arg(bMac[4], 2, 16, QChar('0'))
                     .arg(bMac[5], 2, 16, QChar('0'))
                     .toUpper();
        return true;
    }
    return false;
#else
    Q_UNUSED(ipHostOrder);
    Q_UNUSED(macStr);
    return false; // Non-Windows mock
#endif
}

bool NetworkScanner::performIcmpPing(quint32 ipHostOrder, int &rtt)
{
    rtt = -1;
#ifdef Q_OS_WIN
    HANDLE hIcmpFile = IcmpCreateFile();
    if (hIcmpFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    ULONG destIp = qToBigEndian(ipHostOrder);
    char sendData[32] = "PingData";
    
    // Allocate space for reply (header + sendData + 8 bytes extra space)
    DWORD replySize = sizeof(ICMP_ECHO_REPLY) + sizeof(sendData) + 8;
    QByteArray replyBuffer;
    replyBuffer.resize(replySize);

    DWORD retVal = IcmpSendEcho(
        hIcmpFile,
        destIp,
        sendData,
        sizeof(sendData),
        NULL,
        replyBuffer.data(),
        replySize,
        150 // Timeout in ms (fast for local networks, helps prevent long hangs)
    );

    IcmpCloseHandle(hIcmpFile);

    if (retVal != 0) {
        PICMP_ECHO_REPLY pEchoReply = (PICMP_ECHO_REPLY)replyBuffer.data();
        if (pEchoReply->Status == 0) { // IP_SUCCESS
            rtt = pEchoReply->RoundTripTime;
            return true;
        }
    }
    return false;
#else
    Q_UNUSED(ipHostOrder);
    return false;
#endif
}

bool NetworkScanner::performTcpPing(quint32 ipHostOrder)
{
    QString ipStr = QHostAddress(ipHostOrder).toString();
    // Common ports: 80 (HTTP), 443 (HTTPS), 62078 (Apple sync/lockdown), 135 (RPC)
    QList<quint16> ports = {80, 443, 62078, 135};
    
    for (quint16 port : ports) {
        if (m_cancelRequested) break;
        
        QTcpSocket socket;
        socket.connectToHost(ipStr, port);
        
        // Short timeout: 80ms is ideal for local subnets
        if (socket.waitForConnected(80)) {
            socket.disconnectFromHost();
            return true;
        }
        
        // Active rejection from TCP stack also proves the host is online
        if (socket.error() == QAbstractSocket::ConnectionRefusedError) {
            return true;
        }
    }
    return false;
}

void NetworkScanner::run()
{
    int total = m_ipList.size();
    emit progressUpdated(0, total);

    QThreadPool pool;
    pool.setMaxThreadCount(32); // Reduced from 64 to minimize network/switch buffer drops

    std::atomic<int> scannedCount(0);

    for (quint32 ip : m_ipList) {
        if (m_cancelRequested) {
            break;
        }
        pool.start(new ScanTask(ip, this, scannedCount, total));
    }

    pool.waitForDone();

    m_isScanning = false;
    emit scanFinished();
}

// ScanTask Implementation
ScanTask::ScanTask(quint32 ip, NetworkScanner *scanner, std::atomic<int> &scannedCount, int total)
    : m_ip(ip)
    , m_scanner(scanner)
    , m_scannedCount(scannedCount)
    , m_total(total)
{
    setAutoDelete(true);
}

void ScanTask::run()
{
    if (m_scanner->m_cancelRequested) {
        return;
    }

    QString mac;
    bool active = false;
    int rtt = -1;

    QElapsedTimer elapsedTimer;
    elapsedTimer.start();

    // 1. Try SendARP with a retry to handle temporary congestion/drops
    for (int attempt = 0; attempt < 2; ++attempt) {
        active = m_scanner->performSendArp(m_ip, mac);
        if (active) {
            rtt = elapsedTimer.elapsed();
            break;
        }
        if (attempt == 0) {
            QThread::msleep(10); // Wait 10ms before retrying
        }
    }

    // 2. Fallback to ICMP ping (useful for firewalled/sleeping hosts or routed subnets)
    if (!active && !m_scanner->m_cancelRequested) {
        bool pingOk = m_scanner->performIcmpPing(m_ip, rtt);
        if (pingOk) {
            active = true;
        }
    }

    // 3. Fallback to TCP ping (especially useful for locked/sleeping mobile devices like iPhones)
    if (!active && !m_scanner->m_cancelRequested) {
        QElapsedTimer tcpTimer;
        tcpTimer.start();
        bool tcpOk = m_scanner->performTcpPing(m_ip);
        if (tcpOk) {
            active = true;
            rtt = tcpTimer.elapsed();
        }
    }

    // 4. If either ICMP or TCP ping succeeded, try SendARP once more to get the MAC address
    if (active && mac.isEmpty() && !m_scanner->m_cancelRequested) {
        // The ping/TCP query has triggered an ARP exchange and populated the Windows ARP cache
        bool arpResolved = m_scanner->performSendArp(m_ip, mac);
        if (!arpResolved) {
            mac = "N/A"; // MAC address not available over router boundaries
        }
    }

    if (rtt < 0) {
        rtt = 1; // Default fallback RTT for local connections
    }

    if (active && !m_scanner->m_cancelRequested) {
        QString ipStr = QHostAddress(m_ip).toString();

        // Perform reverse DNS lookup synchronously in the thread
        QHostInfo hostInfo = QHostInfo::fromName(ipStr);
        QString hostName = hostInfo.hostName();
        if (hostName.isEmpty() || hostName == ipStr) {
            hostName = "Nieznane urządzenie";
        }

        emit m_scanner->deviceDiscovered(ipStr, mac, hostName, rtt);
    }

    int current = ++m_scannedCount;
    emit m_scanner->progressUpdated(current, m_total);
}
