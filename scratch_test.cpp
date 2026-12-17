#include <QCoreApplication>
#include <QHostAddress>
#include <QDebug>
#include <QStringList>
#include <algorithm>

QList<quint32> parseIpRanges(const QString &rangeStr)
{
    QList<quint32> ipList;
    QStringList parts = rangeStr.split(',', Qt::SkipEmptyParts);

    qDebug() << "Split parts size:" << parts.size();
    for (const QString &part : parts) {
        QString cleanPart = part.trimmed();
        qDebug() << "Processing part:" << cleanPart;
        if (cleanPart.isEmpty()) continue;

        if (cleanPart.contains('*')) {
            QString base = cleanPart;
            base.replace("*", "1");
            QHostAddress baseAddr(base);
            qDebug() << "Wildcard baseAddr protocol:" << baseAddr.protocol() << "isNull:" << baseAddr.isNull();
            if (baseAddr.protocol() == QAbstractSocket::IPv4Protocol) {
                quint32 ipVal = baseAddr.toIPv4Address();
                quint32 networkVal = ipVal & 0xFFFFFF00;
                for (quint32 i = 1; i <= 254; ++i) {
                    ipList.append(networkVal + i);
                }
            }
            continue;
        }

        if (cleanPart.contains('-')) {
            QStringList rangeParts = cleanPart.split('-');
            qDebug() << "Range parts:" << rangeParts;
            if (rangeParts.size() == 2) {
                QString startStr = rangeParts[0].trimmed();
                QString endStr = rangeParts[1].trimmed();

                QHostAddress startAddr(startStr);
                qDebug() << "startAddr:" << startStr << "protocol:" << startAddr.protocol() << "isNull:" << startAddr.isNull();
                if (startAddr.protocol() == QAbstractSocket::IPv4Protocol) {
                    quint32 startIp = startAddr.toIPv4Address();
                    quint32 endIp = 0;

                    QHostAddress endAddr(endStr);
                    qDebug() << "endAddr:" << endStr << "protocol:" << endAddr.protocol() << "isNull:" << endAddr.isNull();
                    if (endAddr.protocol() == QAbstractSocket::IPv4Protocol) {
                        endIp = endAddr.toIPv4Address();
                    } else {
                        bool ok;
                        uint suffix = endStr.toUInt(&ok);
                        qDebug() << "Suffix conversion ok:" << ok << "value:" << suffix;
                        if (ok && suffix <= 255) {
                            quint32 baseIp = startIp & 0xFFFFFF00;
                            endIp = baseIp | (suffix & 0xFF);
                        }
                    }

                    qDebug() << "startIp:" << startIp << "endIp:" << endIp;
                    if (endIp >= startIp) {
                        for (quint32 ip = startIp; ip <= endIp; ++ip) {
                            ipList.append(ip);
                        }
                    }
                }
            }
            continue;
        }

        QHostAddress ipAddr(cleanPart);
        qDebug() << "Single IP protocol:" << ipAddr.protocol();
        if (ipAddr.protocol() == QAbstractSocket::IPv4Protocol) {
            ipList.append(ipAddr.toIPv4Address());
        }
    }

    QList<quint32> uniqueIps;
    for (quint32 ip : ipList) {
        if (!uniqueIps.contains(ip)) {
            uniqueIps.append(ip);
        }
    }
    ipList = uniqueIps;
    std::sort(ipList.begin(), ipList.end());
    return ipList;
}

int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);
    QString range = "192.168.1.1-254, 192.168.2.1-254";
    QList<quint32> list = parseIpRanges(range);
    qDebug() << "Result list size:" << list.size();
    if (list.size() > 0) {
        qDebug() << "First IP:" << QHostAddress(list.first()).toString();
        qDebug() << "Last IP:" << QHostAddress(list.last()).toString();
    }
    return 0;
}
