#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QProgressBar>
#include <QLabel>
#include <QTableWidget>
#include <QTabWidget>
#include <QTimer>
#include <QElapsedTimer>
#include <QNetworkInterface>
#include <QUdpSocket>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrl>
#include <QNetworkRequest>
#include <QDialog>
#include <QTcpSocket>
#include <QThread>
#include <QHash>
#include "networkscanner.h"
#include "networkmapview.h"

// Forward declarations
class SsdpDiscovery;
class PortScanWorker;
class DeviceDetailsDialog;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onInterfaceChanged(int index);
    void onScanButtonClicked();
    void onDeviceDiscovered(const QString &ip, const QString &mac, const QString &hostname, int rtt);
    void onScanProgress(int current, int total);
    void onScanFinished();
    void onSearchTextChanged(const QString &text);
    void onConfigAdapterClicked();
    void onTableItemDoubleClicked(QTableWidgetItem *item);
    void onSsdpDeviceDiscovered(const QString &ip, const QString &friendlyName);

private:
    void setupUi();
    void loadStyleSheet();
    void detectInterfaces();
    void updateSubnetRange(const QNetworkInterface &netInterface);
    quint32 ipFromString(const QString &ipStr);
    QString stringFromIp(quint32 ip);
    QList<quint32> parseIpRanges(const QString &rangeStr);
    void getAdapterNetworkParams(const QString &adapterGuid, QString &gatewayIp, QString &dhcpServer, QStringList &dnsServers);

    // Scanner
    NetworkScanner *m_scanner;
    QElapsedTimer m_scanTimer;

    // UI elements
    QComboBox *m_interfaceCombo;
    QLineEdit *m_rangeEdit;
    QPushButton *m_scanButton;
    QPushButton *m_configButton;
    QProgressBar *m_progressBar;
    QLabel *m_statusLabel;
    
    // Adapter card value labels
    QLabel *m_cardIpValue;
    QLabel *m_cardMaskValue;
    QLabel *m_cardGatewayValue;
    QLabel *m_cardDhcpValue;
    QLabel *m_cardDnsValue;
    
    // Stats labels
    QLabel *m_statDevicesLabel;
    QLabel *m_statTimeLabel;
    QLabel *m_statRangeLabel;

    // Main views
    QTabWidget *m_tabWidget;
    QTableWidget *m_deviceTable;
    QLineEdit *m_searchEdit;
    NetworkMapView *m_mapView;

    // Animation Timer
    QTimer *m_animTimer;
    int m_devicesCount;
    bool m_scanCancelled;
    
    // Cached values of Gateway and This PC
    QString m_gatewayIp;
    QString m_localIp;

    // SSDP / UPnP Discovery caching
    SsdpDiscovery *m_ssdpDiscovery;
    QHash<QString, QString> m_ssdpNames;
};

// --- HELPER CLASS: SSDP DISCOVERY ---
class SsdpDiscovery : public QObject {
    Q_OBJECT
public:
    explicit SsdpDiscovery(QObject *parent = nullptr);
    void startDiscovery();
signals:
    void deviceDiscovered(const QString &ip, const QString &friendlyName);
private slots:
    void readPendingDatagrams();
    void onHttpFinished(QNetworkReply *reply);
private:
    QUdpSocket *m_udpSocket;
    QNetworkAccessManager *m_networkManager;
};

// --- HELPER CLASS: PORT SCAN WORKER ---
class PortScanWorker : public QThread {
    Q_OBJECT
public:
    PortScanWorker(const QString &ip, QObject *parent = nullptr);
signals:
    void portScanned(int port, const QString &status, const QString &service);
    void progress(int current, int total);
protected:
    void run() override;
private:
    QString m_ip;
};

// --- HELPER CLASS: DEVICE DETAILS DIALOG ---
class DeviceDetailsDialog : public QDialog {
    Q_OBJECT
public:
    DeviceDetailsDialog(const QString &ip, const QString &mac, const QString &name, const QString &vendor, int rtt, QWidget *parent = nullptr);
    ~DeviceDetailsDialog();
private slots:
    void onPortScanned(int port, const QString &status, const QString &service);
    void onScanProgress(int current, int total);
private:
    QString m_ip;
    QTableWidget *m_portTable;
    QProgressBar *m_progressBar;
    QLabel *m_statusLabel;
    PortScanWorker *m_worker;
};

#endif // MAINWINDOW_H
