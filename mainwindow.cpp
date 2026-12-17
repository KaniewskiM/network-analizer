#include "mainwindow.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QHeaderView>
#include <QFile>
#include <QNetworkAddressEntry>
#include <QHostAddress>
#include <QDebug>
#include <QDateTime>
#include <QGroupBox>
#include <QProcess>
#include <QFrame>
#include <algorithm>
#include <cmath>
#include <QSet>

#ifdef Q_OS_WIN
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#endif

// Helper to resolve common MAC vendors
static QString getVendorFromMac(const QString &mac) {
    QString oui = mac.left(8).toUpper();
    if (oui.startsWith("00:0C:29") || oui.startsWith("00:50:56") || oui.startsWith("00:05:69")) return "VMware";
    if (oui.startsWith("08:00:27")) return "VirtualBox (Oracle)";
    if (oui.startsWith("00:15:5D")) return "Microsoft (Hyper-V)";
    if (oui.startsWith("B8:27:EB") || oui.startsWith("DC:A6:32") || oui.startsWith("E4:5F:01")) return "Raspberry Pi Foundation";
    if (oui.startsWith("00:03:93") || oui.startsWith("7C:D1:C3") || oui.startsWith("F0:18:98") || oui.startsWith("AC:BC:32") || oui.startsWith("E0:C9:7A")) return "Apple Inc.";
    if (oui.startsWith("00:14:22") || oui.startsWith("00:26:B9") || oui.startsWith("70:CD:60") || oui.startsWith("D4:BE:D9")) return "Dell Inc.";
    if (oui.startsWith("00:25:90") || oui.startsWith("3C:A8:2A")) return "Supermicro";
    if (oui.startsWith("00:1F:29") || oui.startsWith("3C:15:C2") || oui.startsWith("98:FC:11") || oui.startsWith("00:11:32")) return "Synology Inc.";
    if (oui.startsWith("E8:FC:AF") || oui.startsWith("F8:32:E4") || oui.startsWith("1C:6F:65") || oui.startsWith("18:E8:29") || oui.startsWith("50:C7:BF") || oui.startsWith("EC:17:2F")) return "TP-Link Technologies";
    if (oui.startsWith("00:26:86") || oui.startsWith("E0:46:9A") || oui.startsWith("00:17:0F") || oui.startsWith("00:01:42")) return "Cisco Systems";
    if (oui.startsWith("84:16:F9") || oui.startsWith("E8:94:F6")) return "Linksys";
    if (oui.startsWith("00:1E:06") || oui.startsWith("D4:5D:64") || oui.startsWith("00:25:B3")) return "HP Inc.";
    if (oui.startsWith("00:90:7F")) return "ASRock Inc.";
    if (oui.startsWith("00:24:21")) return "Seagate Technology";
    if (oui.startsWith("00:22:15") || oui.startsWith("04:D9:F5") || oui.startsWith("A8:5E:45")) return "ASUSTek Computer";
    if (oui.startsWith("00:0E:8E") || oui.startsWith("1C:87:2C") || oui.startsWith("54:A0:50") || oui.startsWith("D8:CB:8A")) return "Intel Corporation";
    if (oui.startsWith("10:7B:44") || oui.startsWith("78:A8:AD") || oui.startsWith("A4:70:D6")) return "Realtek Semiconductor";
    return "Generic Network Device";
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_scanner(new NetworkScanner(this))
    , m_devicesCount(0)
    , m_scanCancelled(false)
{
    setupUi();
    loadStyleSheet();

    // Initialize SSDP
    m_ssdpDiscovery = new SsdpDiscovery(this);
    connect(m_ssdpDiscovery, &SsdpDiscovery::deviceDiscovered, this, &MainWindow::onSsdpDeviceDiscovered);
    m_ssdpDiscovery->startDiscovery();

    // Wiring scanner signals
    connect(m_scanner, &NetworkScanner::deviceDiscovered, this, &MainWindow::onDeviceDiscovered);
    connect(m_scanner, &NetworkScanner::progressUpdated, this, &MainWindow::onScanProgress);
    connect(m_scanner, &NetworkScanner::scanFinished, this, &MainWindow::onScanFinished);

    // Connect table item double click for port scanning and details
    connect(m_deviceTable, &QTableWidget::itemDoubleClicked, this, &MainWindow::onTableItemDoubleClicked);

    // Animation timer for network map pulse signals
    m_animTimer = new QTimer(this);
    connect(m_animTimer, &QTimer::timeout, [this]() {
        m_mapView->triggerAnimationUpdate();
    });
    m_animTimer->start(30); // ~33 FPS

    // Detect interfaces and trigger initial subnet config
    detectInterfaces();
    
    // Connect interface selection trigger
    connect(m_interfaceCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onInterfaceChanged);
    if (m_interfaceCombo->count() > 0) {
        onInterfaceChanged(0);
    }
}

MainWindow::~MainWindow()
{
    m_scanner->cancel();
    m_scanner->wait();
}

void MainWindow::setupUi()
{
    setWindowTitle("Analizator Sieci Antigravity");
    resize(1100, 750);

    QWidget *centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);

    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setContentsMargins(15, 15, 15, 15);
    mainLayout->setSpacing(15);

    // --- ROW 1: HEADER & CONFIG ADAPTER ---
    QHBoxLayout *headerLayout = new QHBoxLayout();
    QLabel *titleLabel = new QLabel("ANALIZATOR SIECI ANTIGRAVITY", this);
    titleLabel->setObjectName("titleLabel");
    titleLabel->setStyleSheet("font-size: 20px; font-weight: bold; color: #ffffff; letter-spacing: 1px;");
    
    m_configButton = new QPushButton("Konfiguruj kartę sieciową", this);
    m_configButton->setStyleSheet("background-color: #2c3e50; padding: 6px 12px; font-size: 11px;");
    connect(m_configButton, &QPushButton::clicked, this, &MainWindow::onConfigAdapterClicked);

    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();
    headerLayout->addWidget(m_configButton);
    mainLayout->addLayout(headerLayout);

    // --- ROW 2: CONTROLS (Adapter & Scan Range) ---
    QFrame *controlsFrame = new QFrame(this);
    controlsFrame->setObjectName("controlsFrame");
    controlsFrame->setStyleSheet("background-color: #1a1a1e; border: 1px solid #2d2d34; border-radius: 8px;");
    QHBoxLayout *controlsLayout = new QHBoxLayout(controlsFrame);
    controlsLayout->setContentsMargins(15, 12, 15, 12);
    controlsLayout->setSpacing(15);

    QLabel *adapterLabel = new QLabel("Karta sieciowa:", controlsFrame);
    m_interfaceCombo = new QComboBox(controlsFrame);
    m_interfaceCombo->setMinimumWidth(220);

    QLabel *rangeLabel = new QLabel("Zakres IP:", controlsFrame);
    m_rangeEdit = new QLineEdit(controlsFrame);
    m_rangeEdit->setPlaceholderText("np. 192.168.2.1-254, 192.168.1.*, 10.0.0.5");
    m_rangeEdit->setMinimumWidth(320);
    m_rangeEdit->setStyleSheet("font-family: monospace; font-size: 13px;");

    m_scanButton = new QPushButton("Skanuj sieć", controlsFrame);
    m_scanButton->setObjectName("scanButton");
    m_scanButton->setMinimumWidth(130);
    connect(m_scanButton, &QPushButton::clicked, this, &MainWindow::onScanButtonClicked);

    controlsLayout->addWidget(adapterLabel);
    controlsLayout->addWidget(m_interfaceCombo);
    controlsLayout->addWidget(rangeLabel);
    controlsLayout->addWidget(m_rangeEdit, 1);
    controlsLayout->addWidget(m_scanButton);
    mainLayout->addWidget(controlsFrame);

    // --- ROW 3: PARAMETER CARDS ---
    QHBoxLayout *cardsLayout = new QHBoxLayout();
    cardsLayout->setSpacing(12);

    auto createCard = [this](const QString &title, QLabel* &valueLabel) -> QFrame* {
        QFrame *card = new QFrame(this);
        card->setStyleSheet("background-color: #1a1a1e; border: 1px solid #2d2d34; border-radius: 8px; min-height: 55px;");
        QVBoxLayout *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(12, 8, 12, 8);
        cardLayout->setSpacing(3);

        QLabel *titleLabel = new QLabel(title, card);
        titleLabel->setStyleSheet("font-size: 9px; font-weight: bold; color: #a0a0ab; text-transform: uppercase; border: none;");
        
        valueLabel = new QLabel("N/A", card);
        valueLabel->setStyleSheet("font-size: 13px; font-weight: bold; color: #ffffff; border: none;");

        cardLayout->addWidget(titleLabel);
        cardLayout->addWidget(valueLabel);
        return card;
    };

    cardsLayout->addWidget(createCard("Adres IP karty", m_cardIpValue));
    cardsLayout->addWidget(createCard("Maska podsieci", m_cardMaskValue));
    cardsLayout->addWidget(createCard("Brama domyślna", m_cardGatewayValue));
    cardsLayout->addWidget(createCard("Serwer DHCP", m_cardDhcpValue));
    cardsLayout->addWidget(createCard("Serwery DNS", m_cardDnsValue));
    mainLayout->addLayout(cardsLayout);

    // --- ROW 4: MAIN TABS ---
    m_tabWidget = new QTabWidget(this);

    // TAB 1: Devices List
    QWidget *listTab = new QWidget(m_tabWidget);
    QVBoxLayout *listTabLayout = new QVBoxLayout(listTab);
    listTabLayout->setContentsMargins(10, 10, 10, 10);
    listTabLayout->setSpacing(10);

    QHBoxLayout *searchLayout = new QHBoxLayout();
    QLabel *searchLabel = new QLabel("Filtruj urządzenia:", listTab);
    m_searchEdit = new QLineEdit(listTab);
    m_searchEdit->setPlaceholderText("Szukaj po IP, MAC, nazwie, producencie...");
    connect(m_searchEdit, &QLineEdit::textChanged, this, &MainWindow::onSearchTextChanged);
    searchLayout->addWidget(searchLabel);
    searchLayout->addWidget(m_searchEdit);
    listTabLayout->addLayout(searchLayout);

    m_deviceTable = new QTableWidget(listTab);
    m_deviceTable->setColumnCount(6);
    QStringList headers;
    headers << "Adres IP" << "Adres MAC" << "Nazwa hosta / Urządzenia" << "Producent" << "Typ" << "Ping (RTT)";
    m_deviceTable->setHorizontalHeaderLabels(headers);
    m_deviceTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_deviceTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_deviceTable->setAlternatingRowColors(true);
    m_deviceTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    listTabLayout->addWidget(m_deviceTable);

    m_tabWidget->addTab(listTab, "Wykryte urządzenia");

    // TAB 2: Graphical Network Map
    m_mapView = new NetworkMapView(m_tabWidget);
    m_tabWidget->addTab(m_mapView, "Interaktywna mapa sieci");

    mainLayout->addWidget(m_tabWidget, 1);

    // --- ROW 5: BOTTOM BAR (Progress, Stats & Status) ---
    QHBoxLayout *bottomLayout = new QHBoxLayout();
    bottomLayout->setSpacing(15);

    m_statusLabel = new QLabel("Gotowy do skanowania", this);
    m_statusLabel->setObjectName("statusLabel");
    m_statusLabel->setStyleSheet("font-size: 12px; color: #a0a0ab;");

    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setFixedWidth(250);

    m_statDevicesLabel = new QLabel("Wykryte: 0", this);
    m_statDevicesLabel->setStyleSheet("font-weight: bold; color: #00b894;");

    m_statTimeLabel = new QLabel("Czas: 0.0s", this);
    m_statTimeLabel->setStyleSheet("font-weight: bold;");

    m_statRangeLabel = new QLabel("Zakres: Brak", this);
    m_statRangeLabel->setStyleSheet("color: #a0a0ab;");

    bottomLayout->addWidget(m_statusLabel, 1);
    bottomLayout->addWidget(m_statRangeLabel);
    bottomLayout->addWidget(m_statTimeLabel);
    bottomLayout->addWidget(m_statDevicesLabel);
    bottomLayout->addWidget(m_progressBar);
    mainLayout->addLayout(bottomLayout);
}

void MainWindow::loadStyleSheet()
{
    // Apply styling from embedded Qt resource style.qss
    QFile styleFile(":/style.qss");
    if (styleFile.open(QFile::ReadOnly)) {
        QString styleSheet = QLatin1String(styleFile.readAll());
        setStyleSheet(styleSheet);
        styleFile.close();
    } else {
        qWarning() << "Could not open style.qss, applying default system styles.";
    }
}

void MainWindow::detectInterfaces()
{
    m_interfaceCombo->clear();
    QList<QNetworkInterface> list = QNetworkInterface::allInterfaces();
    
    for (const QNetworkInterface &netInterface : list) {
        // Only include active and running interfaces
        if (netInterface.flags().testFlag(QNetworkInterface::IsUp) &&
            netInterface.flags().testFlag(QNetworkInterface::IsRunning)) {
            
            QList<QNetworkAddressEntry> entries = netInterface.addressEntries();
            for (const QNetworkAddressEntry &entry : entries) {
                // Ensure it is IPv4 and not a loopback address (e.g. 127.0.0.1)
                if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !entry.ip().isLoopback()) {
                    QString label = QString("%1 (%2)")
                                        .arg(netInterface.humanReadableName())
                                        .arg(entry.ip().toString());
                    m_interfaceCombo->addItem(label, QVariant(netInterface.name()));
                    break;
                }
            }
        }
    }
}

void MainWindow::onInterfaceChanged(int index)
{
    if (index < 0) return;
    
    QString name = m_interfaceCombo->itemData(index).toString();
    QNetworkInterface netInterface = QNetworkInterface::interfaceFromName(name);
    updateSubnetRange(netInterface);
}

void MainWindow::updateSubnetRange(const QNetworkInterface &netInterface)
{
    const QList<QNetworkAddressEntry> entries = netInterface.addressEntries();
    for (const QNetworkAddressEntry &entry : entries) {
        if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol) continue;
        const quint32 ipValue = entry.ip().toIPv4Address();
        const quint32 maskValue = entry.netmask().toIPv4Address();
        const int prefixLength = entry.prefixLength();
        if (prefixLength < 0 || prefixLength > 32) continue;

        const quint32 networkValue = ipValue & maskValue;
        const quint32 broadcastValue = networkValue | ~maskValue;
        quint32 firstHost = ipValue;
        quint32 lastHost = ipValue;
        quint64 hostCount = 1;
        if (prefixLength <= 30) {
            firstHost = networkValue + 1;
            lastHost = broadcastValue - 1;
            hostCount = static_cast<quint64>(lastHost) - firstHost + 1;
        } else if (prefixLength == 31) {
            firstHost = networkValue;
            lastHost = broadcastValue;
            hostCount = 2;
        }

        m_localIp = entry.ip().toString();
        QString gatewayIp;
        QString dhcpServer;
        QStringList dnsServers;
        getAdapterNetworkParams(netInterface.name(), gatewayIp, dhcpServer, dnsServers);
        m_gatewayIp = (gatewayIp.isEmpty() || gatewayIp == "N/A")
            ? (prefixLength <= 30 ? stringFromIp(networkValue + 1) : "N/A")
            : gatewayIp;

        const QString rangeString = prefixLength == 32
            ? m_localIp
            : QString("%1-%2").arg(stringFromIp(firstHost), stringFromIp(lastHost));
        m_rangeEdit->setText(rangeString);
        m_statRangeLabel->setText(QString("Zakres: /%1 (%2 hostów)")
                                  .arg(prefixLength)
                                  .arg(static_cast<qulonglong>(hostCount)));
        m_cardIpValue->setText(m_localIp);
        m_cardMaskValue->setText(entry.netmask().toString());
        m_cardGatewayValue->setText(m_gatewayIp);
        m_cardDhcpValue->setText(dhcpServer);
        m_cardDnsValue->setText(dnsServers.isEmpty() ? "Brak" : dnsServers.join(", "));
        return;
    }

    m_localIp.clear();
    m_gatewayIp.clear();
    m_rangeEdit->clear();
    m_statRangeLabel->setText("Zakres: brak adresu IPv4");
    m_cardIpValue->setText("N/A");
    m_cardMaskValue->setText("N/A");
    m_cardGatewayValue->setText("N/A");
    m_cardDhcpValue->setText("N/A");
    m_cardDnsValue->setText("N/A");
}

quint32 MainWindow::ipFromString(const QString &ipStr)
{
    // Clean string from input mask placeholders
    QString cleanIp = ipStr;
    cleanIp.remove(' ');
    return QHostAddress(cleanIp).toIPv4Address();
}

QString MainWindow::stringFromIp(quint32 ip)
{
    return QHostAddress(ip).toString();
}

void MainWindow::onScanButtonClicked()
{
    if (m_scanner->isScanning()) {
        m_scanCancelled = true;
        m_statusLabel->setText("Zatrzymywanie skanowania. Proszę czekać...");
        m_scanButton->setText("Zatrzymywanie...");
        m_scanButton->setEnabled(false);
        m_scanner->cancel();
        return;
    }

    QString rangeStr = m_rangeEdit->text().trimmed();
    QList<quint32> ipList = parseIpRanges(rangeStr);

    if (ipList.isEmpty()) {
        m_statusLabel->setText("Nieprawidłowy zakres lub przekroczono limit 65 536 adresów IP.");
        return;
    }

    int rangeSize = ipList.size();
    if (rangeSize > 1024) {
        m_statusLabel->setText("Ostrzeżenie: Zakres IP jest bardzo duży. Skanowanie może potrwać dłużej.");
    }

    // Reset Table
    m_deviceTable->setRowCount(0);
    
    // Reset Map View
    m_mapView->clearMap(m_gatewayIp, m_localIp);

    // Reset Statistics
    m_devicesCount = 0;
    m_statDevicesLabel->setText("Wykryte: 0");
    m_statTimeLabel->setText("Czas: 0.0s");
    m_progressBar->setValue(0);
    
    m_scanCancelled = false;
    m_statusLabel->setText("Skanowanie sieci...");
    m_scanButton->setText("Anuluj skanowanie");
    m_interfaceCombo->setEnabled(false);
    m_rangeEdit->setEnabled(false);
    m_configButton->setEnabled(false);

    // Launch background execution
    m_ssdpDiscovery->startDiscovery();
    m_scanTimer.start();
    m_scanner->startScan(ipList, ipFromString(m_localIp));
}

void MainWindow::onDeviceDiscovered(const QString &ip, const QString &mac, const QString &hostname, int rtt)
{
    // Insert into Table UI
    int row = m_deviceTable->rowCount();
    m_deviceTable->insertRow(row);

    // Determine type
    QString typeStr = "Urządzenie sieciowe";
    if (ip == m_gatewayIp) {
        typeStr = "Brama sieciowa (Router)";
    } else if (ip == m_localIp) {
        typeStr = "Ten komputer";
    }

    // Resolve name (prioritize SSDP friendly name if cached)
    QString finalName = hostname;
    if (m_ssdpNames.contains(ip)) {
        finalName = m_ssdpNames[ip];
    }

    QString vendor = getVendorFromMac(mac);
    QString rttStr = (rtt > 0) ? QString("%1 ms").arg(rtt) : "N/A";

    m_deviceTable->setItem(row, 0, new QTableWidgetItem(ip));
    m_deviceTable->setItem(row, 1, new QTableWidgetItem(mac));
    m_deviceTable->setItem(row, 2, new QTableWidgetItem(finalName));
    m_deviceTable->setItem(row, 3, new QTableWidgetItem(vendor));
    m_deviceTable->setItem(row, 4, new QTableWidgetItem(typeStr));
    m_deviceTable->setItem(row, 5, new QTableWidgetItem(rttStr));

    // Styling special devices rows in table
    if (ip == m_gatewayIp) {
        for (int i = 0; i < 6; ++i) {
            m_deviceTable->item(row, i)->setForeground(QColor(0, 184, 148));
        }
    } else if (ip == m_localIp) {
        for (int i = 0; i < 6; ++i) {
            m_deviceTable->item(row, i)->setForeground(QColor(162, 155, 254));
        }
    }

    // Add node to interactive Graphics View map
    QString mapName = finalName;
    if (mapName == "Nieznane urządzenie") {
        if (ip == m_gatewayIp) mapName = "Brama sieciowa (Router)";
        else if (ip == m_localIp) mapName = "Ten komputer";
    }
    m_mapView->addDevice(ip, mac, mapName);

    m_devicesCount++;
    m_statDevicesLabel->setText(QString("Wykryte: %1").arg(m_devicesCount));
}

void MainWindow::onScanProgress(int current, int total)
{
    if (total > 0) {
        int percent = (current * 100) / total;
        m_progressBar->setValue(percent);
    }
    const QString progressText = total > 1024
        ? "Skanowanie dużego zakresu: IP %1 z %2..."
        : "Skanowanie IP %1 z %2...";
    m_statusLabel->setText(progressText.arg(current).arg(total));

    // Update real-time elapsed duration
    double elapsed = m_scanTimer.elapsed() / 1000.0;
    m_statTimeLabel->setText(QString("Czas: %1s").arg(elapsed, 0, 'f', 1));
}

void MainWindow::onScanFinished()
{
    if (!m_scanCancelled) m_progressBar->setValue(100);
    const double elapsed = m_scanTimer.elapsed() / 1000.0;
    m_statTimeLabel->setText(QString("Czas: %1s").arg(elapsed, 0, 'f', 1));
    if (m_scanCancelled) {
        m_statusLabel->setText(QString("Skanowanie przerwane po %1 s. Wykryto %2 aktywnych urządzeń.")
                                   .arg(elapsed, 0, 'f', 1).arg(m_devicesCount));
    } else {
        m_statusLabel->setText(QString("Skanowanie zakończone w %1 s. Wykryto %2 aktywnych urządzeń.")
                                   .arg(elapsed, 0, 'f', 1).arg(m_devicesCount));
    }

    // Re-enable settings inputs
    m_scanButton->setText("Skanuj sieć");
    m_scanButton->setEnabled(true);
    m_interfaceCombo->setEnabled(true);
    m_rangeEdit->setEnabled(true);
    m_configButton->setEnabled(true);
}

void MainWindow::onSearchTextChanged(const QString &text)
{
    QString query = text.trimmed().toLower();
    
    // Hide table rows that do not match the query
    for (int r = 0; r < m_deviceTable->rowCount(); ++r) {
        bool match = false;
        for (int c = 0; c < m_deviceTable->columnCount(); ++c) {
            QTableWidgetItem *item = m_deviceTable->item(r, c);
            if (item && item->text().toLower().contains(query)) {
                match = true;
                break;
            }
        }
        m_deviceTable->setRowHidden(r, !match);
    }
}

void MainWindow::onConfigAdapterClicked()
{
    QProcess::startDetached("control.exe", QStringList() << "ncpa.cpl");
}

void MainWindow::getAdapterNetworkParams(const QString &adapterGuid, QString &gatewayIp, QString &dhcpServer, QStringList &dnsServers)
{
    gatewayIp = "N/A";
    dhcpServer = "N/A";
    dnsServers.clear();

#ifdef Q_OS_WIN
    ULONG bufLen = 15000;
    PIP_ADAPTER_ADDRESSES pAddresses = (PIP_ADAPTER_ADDRESSES)malloc(bufLen);
    if (!pAddresses) return;

    ULONG flags = GAA_FLAG_INCLUDE_PREFIX | GAA_FLAG_INCLUDE_GATEWAYS;
    ULONG family = AF_INET; // IPv4 only

    DWORD dwRetVal = GetAdaptersAddresses(family, flags, NULL, pAddresses, &bufLen);
    if (dwRetVal == ERROR_BUFFER_OVERFLOW) {
        free(pAddresses);
        pAddresses = (PIP_ADAPTER_ADDRESSES)malloc(bufLen);
        if (!pAddresses) return;
        dwRetVal = GetAdaptersAddresses(family, flags, NULL, pAddresses, &bufLen);
    }

    if (dwRetVal == NO_ERROR) {
        PIP_ADAPTER_ADDRESSES pCurrAddresses = pAddresses;
        while (pCurrAddresses) {
            QString name = QString::fromLatin1(pCurrAddresses->AdapterName);
            if (name == adapterGuid) {
                PIP_ADAPTER_GATEWAY_ADDRESS gateway = pCurrAddresses->FirstGatewayAddress;
                while (gateway) {
                    if (gateway->Address.lpSockaddr && gateway->Address.lpSockaddr->sa_family == AF_INET) {
                        const sockaddr_in *address = reinterpret_cast<const sockaddr_in *>(gateway->Address.lpSockaddr);
                        gatewayIp = QString::fromLatin1(inet_ntoa(address->sin_addr));
                        break;
                    }
                    gateway = gateway->Next;
                }
                // DHCP Server
                if (pCurrAddresses->Dhcpv4Server.lpSockaddr) {
                    sockaddr_in *sa = (sockaddr_in*)pCurrAddresses->Dhcpv4Server.lpSockaddr;
                    dhcpServer = QString::fromLatin1(inet_ntoa(sa->sin_addr));
                }

                // DNS Servers
                PIP_ADAPTER_DNS_SERVER_ADDRESS pDns = pCurrAddresses->FirstDnsServerAddress;
                while (pDns) {
                    if (pDns->Address.lpSockaddr) {
                        sockaddr_in *sa = (sockaddr_in*)pDns->Address.lpSockaddr;
                        dnsServers.append(QString::fromLatin1(inet_ntoa(sa->sin_addr)));
                    }
                    pDns = pDns->Next;
                }
                break;
            }
            pCurrAddresses = pCurrAddresses->Next;
        }
    }
    free(pAddresses);
#else
    Q_UNUSED(adapterGuid);
    gatewayIp = "N/A";
#endif
}

QList<quint32> MainWindow::parseIpRanges(const QString &rangeStr)
{
    constexpr int MaxScanTargets = 65536;
    QList<quint32> ipList;
    QSet<quint32> uniqueIps;
    const auto appendRange = [&ipList, &uniqueIps](quint32 first, quint32 last) {
        if (last < first) return true;
        const quint64 count = static_cast<quint64>(last) - first + 1;
        if (count > static_cast<quint64>(MaxScanTargets - ipList.size())) return false;
        for (quint64 value = first; value <= last; ++value) {
            const quint32 address = static_cast<quint32>(value);
            if (!uniqueIps.contains(address)) {
                uniqueIps.insert(address);
                ipList.append(address);
            }
        }
        return true;
    };

    for (const QString &part : rangeStr.split(',', Qt::SkipEmptyParts)) {
        const QString value = part.trimmed();
        if (value.isEmpty()) continue;
        if (value.contains('*')) {
            if (!value.endsWith(".*") || value.count('*') != 1) continue;
            QString base = value;
            base.replace("*", "1");
            bool ok = false;
            const quint32 first = QHostAddress(base).toIPv4Address(&ok);
            if (ok && !appendRange((first & 0xFFFFFF00u) + 1, (first & 0xFFFFFF00u) + 254)) return {};
            continue;
        }
        if (value.contains('-')) {
            const QStringList ends = value.split('-');
            if (ends.size() != 2) continue;
            bool startOk = false;
            const quint32 first = QHostAddress(ends[0].trimmed()).toIPv4Address(&startOk);
            if (!startOk) continue;
            const QString endText = ends[1].trimmed();
            bool endOk = false;
            quint32 last = QHostAddress(endText).toIPv4Address(&endOk);
            if (!endOk) {
                bool suffixOk = false;
                const uint suffix = endText.toUInt(&suffixOk);
                if (!suffixOk || suffix > 255) continue;
                last = (first & 0xFFFFFF00u) | suffix;
            }
            if (last >= first && !appendRange(first, last)) return {};
            continue;
        }
        bool ok = false;
        const quint32 address = QHostAddress(value).toIPv4Address(&ok);
        if (ok && !appendRange(address, address)) return {};
    }
    std::sort(ipList.begin(), ipList.end());
    return ipList;
}

void MainWindow::onTableItemDoubleClicked(QTableWidgetItem *item)
{
    if (!item) return;
    int row = item->row();
    
    QTableWidgetItem *ipItem = m_deviceTable->item(row, 0);
    QTableWidgetItem *macItem = m_deviceTable->item(row, 1);
    QTableWidgetItem *nameItem = m_deviceTable->item(row, 2);
    QTableWidgetItem *vendorItem = m_deviceTable->item(row, 3);
    QTableWidgetItem *rttItem = m_deviceTable->item(row, 5);

    if (!ipItem) return;

    QString ip = ipItem->text();
    QString mac = macItem ? macItem->text() : "N/A";
    QString name = nameItem ? nameItem->text() : "Nieznane urządzenie";
    QString vendor = vendorItem ? vendorItem->text() : "Nieznany";
    int rtt = 1;
    if (rttItem) {
        QString rttText = rttItem->text();
        rttText.replace(" ms", "");
        bool ok;
        int val = rttText.toInt(&ok);
        if (ok) rtt = val;
    }

    DeviceDetailsDialog dialog(ip, mac, name, vendor, rtt, this);
    dialog.exec();
}

void MainWindow::onSsdpDeviceDiscovered(const QString &ip, const QString &friendlyName)
{
    m_ssdpNames[ip] = friendlyName;

    // Update existing row in table if it exists
    for (int r = 0; r < m_deviceTable->rowCount(); ++r) {
        QTableWidgetItem *itemIp = m_deviceTable->item(r, 0);
        if (itemIp && itemIp->text() == ip) {
            QTableWidgetItem *itemName = m_deviceTable->item(r, 2);
            if (itemName) {
                itemName->setText(friendlyName);
            }
            break;
        }
    }
}

// ==========================================
// SSDP DISCOVERY CLASS IMPLEMENTATION
// ==========================================
SsdpDiscovery::SsdpDiscovery(QObject *parent)
    : QObject(parent)
    , m_udpSocket(nullptr)
    , m_networkManager(new QNetworkAccessManager(this))
{
    connect(m_networkManager, &QNetworkAccessManager::finished, this, &SsdpDiscovery::onHttpFinished);
}

void SsdpDiscovery::startDiscovery()
{
    if (m_udpSocket) {
        m_udpSocket->close();
        m_udpSocket->deleteLater();
    }
    
    m_udpSocket = new QUdpSocket(this);
    m_udpSocket->bind(QHostAddress::AnyIPv4, 0);

    QByteArray message = 
        "M-SEARCH * HTTP/1.1\r\n"
        "HOST: 239.255.255.250:1900\r\n"
        "MAN: \"ssdp:discover\"\r\n"
        "MX: 2\r\n"
        "ST: ssdp:all\r\n\r\n";

    connect(m_udpSocket, &QUdpSocket::readyRead, this, &SsdpDiscovery::readPendingDatagrams);
    m_udpSocket->writeDatagram(message, QHostAddress("239.255.255.250"), 1900);
}

void SsdpDiscovery::readPendingDatagrams()
{
    while (m_udpSocket && m_udpSocket->hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(m_udpSocket->pendingDatagramSize());
        QHostAddress senderIp;
        m_udpSocket->readDatagram(datagram.data(), datagram.size(), &senderIp);

        QString response = QString::fromUtf8(datagram);
        int locIdx = response.indexOf("LOCATION:", 0, Qt::CaseInsensitive);
        if (locIdx != -1) {
            int start = locIdx + 9;
            int end = response.indexOf("\r\n", start);
            if (end != -1) {
                QString urlStr = response.mid(start, end - start).trimmed();
                QUrl url(urlStr);
                if (url.isValid()) {
                    QNetworkRequest request(url);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
                    request.setTransferTimeout(1000);
#endif
                    QNetworkReply *reply = m_networkManager->get(request);
                    reply->setProperty("senderIp", senderIp.toString());
                }
            }
        }
    }
}

void SsdpDiscovery::onHttpFinished(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply->error() == QNetworkReply::NoError) {
        QByteArray data = reply->readAll();
        QString xml = QString::fromUtf8(data);

        int start = xml.indexOf("<friendlyName>");
        if (start != -1) {
            start += 14;
            int end = xml.indexOf("</friendlyName>", start);
            if (end != -1) {
                QString friendlyName = xml.mid(start, end - start).trimmed();
                QString ip = reply->property("senderIp").toString();
                emit deviceDiscovered(ip, friendlyName);
            }
        }
    }
}

// ==========================================
// PORT SCAN WORKER CLASS IMPLEMENTATION
// ==========================================
PortScanWorker::PortScanWorker(const QString &ip, QObject *parent)
    : QThread(parent)
    , m_ip(ip)
{
}

void PortScanWorker::run()
{
    QList<int> ports = {21, 22, 23, 80, 135, 139, 443, 445, 3389, 8080};
    int total = ports.size();

    for (int i = 0; i < total; ++i) {
        if (isInterruptionRequested()) return;
        int port = ports[i];
        emit progress(i, total);

        QTcpSocket socket;
        socket.connectToHost(m_ip, port);

        QString status = "Zamknięty";
        QString service = "Nieznana";

        if (socket.waitForConnected(220)) {
            status = "Otwarty";
            socket.disconnectFromHost();
        } else if (socket.error() == QAbstractSocket::ConnectionRefusedError) {
            status = "Zamknięty";
        } else {
            status = "Filtrowany (Brak odpowiedzi)";
        }

        switch (port) {
            case 21: service = "FTP (Transfer plików)"; break;
            case 22: service = "SSH (Konsola szyfrowana)"; break;
            case 23: service = "Telnet (Konsola tekstowa)"; break;
            case 80: service = "HTTP (Panel Web / Strona WWW)"; break;
            case 135: service = "MS-RPC (Harmonogram/Usługi Win)"; break;
            case 139: service = "NetBIOS Session Service"; break;
            case 443: service = "HTTPS (Bezpieczna strona WWW)"; break;
            case 445: service = "SMB (Dysk sieciowy / Pliki)"; break;
            case 3389: service = "RDP (Pulpit zdalny Windows)"; break;
            case 8080: service = "HTTP-Alt (Panel zarządzania)"; break;
        }

        emit portScanned(port, status, service);
    }
    emit progress(total, total);
}

// ==========================================
// DEVICE DETAILS DIALOG CLASS IMPLEMENTATION
// ==========================================
DeviceDetailsDialog::DeviceDetailsDialog(const QString &ip, const QString &mac, const QString &name, const QString &vendor, int rtt, QWidget *parent)
    : QDialog(parent)
    , m_ip(ip)
{
    setWindowTitle(QString("Szczegóły urządzenia - %1").arg(ip));
    resize(480, 520);
    setStyleSheet(
        "QDialog { background-color: #121214; color: #ffffff; }"
        "QLabel { color: #e0e0e6; font-size: 12px; }"
        "QTableWidget { background-color: #1a1a1e; gridline-color: #2d2d34; border: 1px solid #2d2d34; color: #ffffff; border-radius: 4px; }"
        "QHeaderView::section { background-color: #2c2c35; color: #ffffff; padding: 5px; border: 1px solid #2d2d34; }"
        "QProgressBar { background-color: #1a1a1e; border: 1px solid #2d2d34; border-radius: 4px; text-align: center; color: #ffffff; height: 16px; }"
        "QProgressBar::chunk { background-color: #00b894; border-radius: 3px; }"
        "QPushButton { background-color: #2c3e50; color: #ffffff; border: none; padding: 8px 16px; border-radius: 4px; font-weight: bold; }"
        "QPushButton:hover { background-color: #34495e; }"
    );

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(15);

    // Title / Header
    QLabel *titleLabel = new QLabel("PARAMETRY URZĄDZENIA", this);
    titleLabel->setStyleSheet("font-size: 15px; font-weight: bold; color: #00b894; letter-spacing: 0.5px;");
    mainLayout->addWidget(titleLabel);

    // Grid Form Details
    QFrame *detailsFrame = new QFrame(this);
    detailsFrame->setStyleSheet("background-color: #1a1a1e; border: 1px solid #2d2d34; border-radius: 6px;");
    QFormLayout *formLayout = new QFormLayout(detailsFrame);
    formLayout->setContentsMargins(15, 12, 15, 12);
    formLayout->setSpacing(8);

    auto addRowDetail = [formLayout](const QString &label, const QString &val) {
        QLabel *lbl = new QLabel(label);
        lbl->setStyleSheet("color: #a0a0ab; font-weight: bold;");
        QLabel *v = new QLabel(val);
        v->setStyleSheet("color: #ffffff; font-family: monospace; font-size: 13px;");
        formLayout->addRow(lbl, v);
    };

    addRowDetail("Adres IP:", ip);
    addRowDetail("Adres MAC:", mac);
    addRowDetail("Nazwa hosta:", name);
    addRowDetail("Producent:", vendor);
    addRowDetail("Opóźnienie (RTT):", QString("%1 ms").arg(rtt));
    mainLayout->addWidget(detailsFrame);

    // Ports scanning block
    QLabel *portsTitle = new QLabel("STAN USŁUG SIECIOWYCH (PORT SCAN)", this);
    portsTitle->setStyleSheet("font-size: 11px; font-weight: bold; color: #a0a0ab; margin-top: 10px;");
    mainLayout->addWidget(portsTitle);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    mainLayout->addWidget(m_progressBar);

    m_portTable = new QTableWidget(this);
    m_portTable->setColumnCount(3);
    m_portTable->setHorizontalHeaderLabels({"Port", "Stan", "Domyślna usługa"});
    m_portTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_portTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_portTable->setAlternatingRowColors(true);
    mainLayout->addWidget(m_portTable, 1);

    m_statusLabel = new QLabel("Rozpoczynanie skanowania portów...", this);
    m_statusLabel->setStyleSheet("color: #a0a0ab; font-size: 11px; font-style: italic;");
    mainLayout->addWidget(m_statusLabel);

    QPushButton *closeBtn = new QPushButton("Zamknij", this);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    mainLayout->addWidget(closeBtn, 0, Qt::AlignRight);

    // Launch worker thread
    m_worker = new PortScanWorker(m_ip, this);
    connect(m_worker, &PortScanWorker::portScanned, this, &DeviceDetailsDialog::onPortScanned);
    connect(m_worker, &PortScanWorker::progress, this, &DeviceDetailsDialog::onScanProgress);
    connect(m_worker, &PortScanWorker::finished, m_worker, &QObject::deleteLater);
    m_worker->start();
}

DeviceDetailsDialog::~DeviceDetailsDialog()
{
    if (m_worker && m_worker->isRunning()) {
        m_worker->requestInterruption();
        m_worker->wait();
    }
}

void DeviceDetailsDialog::onPortScanned(int port, const QString &status, const QString &service)
{
    int row = m_portTable->rowCount();
    m_portTable->insertRow(row);

    QTableWidgetItem *portItem = new QTableWidgetItem(QString::number(port));
    QTableWidgetItem *statusItem = new QTableWidgetItem(status);
    QTableWidgetItem *serviceItem = new QTableWidgetItem(service);

    if (status == "Otwarty") {
        statusItem->setForeground(QColor(0, 184, 148));
        statusItem->setFont(QFont("", -1, QFont::Bold));
    } else if (status.contains("Filtrowany")) {
        statusItem->setForeground(QColor(253, 203, 110));
    } else {
        statusItem->setForeground(QColor(225, 112, 85));
    }

    m_portTable->setItem(row, 0, portItem);
    m_portTable->setItem(row, 1, statusItem);
    m_portTable->setItem(row, 2, serviceItem);
}

void DeviceDetailsDialog::onScanProgress(int current, int total)
{
    if (total > 0) {
        int percent = (current * 100) / total;
        m_progressBar->setValue(percent);
    }
    
    if (current == total) {
        m_statusLabel->setText("Skanowanie portów zakończone.");
    } else {
        m_statusLabel->setText(QString("Skanowanie portu %1 z %2...").arg(current + 1).arg(total));
    }
}
