#include "networkmapview.h"
#include <QPainter>
#include <QRadialGradient>
#include <QPen>
#include <QStyleOptionGraphicsItem>
#include <cmath>
#include <QDebug>

// Static initialization for sharing animation phase
double NetworkMapConnection::s_animationPhase = 0.0;

// --- NetworkMapNode ---

NetworkMapNode::NetworkMapNode(NodeType type, const QString &ip, const QString &mac, const QString &name)
    : m_type(type)
    , m_ip(ip)
    , m_mac(mac)
    , m_name(name)
    , m_hovered(false)
{
    setFlag(QGraphicsItem::ItemIsMovable, true);
    setFlag(QGraphicsItem::ItemSendsGeometryChanges, true);
    setAcceptHoverEvents(true);
}

QRectF NetworkMapNode::boundingRect() const
{
    // Circle is radius 20 at (0,0). Text block below is roughly 140 wide, 60 tall.
    return QRectF(-75, -30, 150, 125);
}

void NetworkMapNode::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);

    painter->setRenderHint(QPainter::Antialiasing);

    // Pick colors based on node type
    QColor mainColor;
    QColor glowColor;
    QString typeLabel;

    switch (m_type) {
    case Router:
        mainColor = QColor(0, 184, 148);  // Emerald
        glowColor = QColor(0, 184, 148, 80);
        typeLabel = "[Brama]";
        break;
    case LocalPC:
        mainColor = QColor(108, 92, 231); // Indigo
        glowColor = QColor(108, 92, 231, 80);
        typeLabel = "[Ten komputer]";
        break;
    case StandardDevice:
    default:
        mainColor = QColor(9, 132, 227);  // Sky Blue
        glowColor = QColor(9, 132, 227, 80);
        typeLabel = "";
        break;
    }

    // Outer glow if hovered
    if (m_hovered) {
        painter->setPen(Qt::NoPen);
        QRadialGradient glowGrad(0, 0, 30);
        glowGrad.setColorAt(0, glowColor);
        glowGrad.setColorAt(0.7, glowColor);
        glowGrad.setColorAt(1.0, QColor(0, 0, 0, 0));
        painter->setBrush(glowGrad);
        painter->drawEllipse(-30, -30, 60, 60);
    } else {
        // Subtle default ambient glow
        painter->setPen(Qt::NoPen);
        QRadialGradient glowGrad(0, 0, 24);
        glowGrad.setColorAt(0, QColor(mainColor.red(), mainColor.green(), mainColor.blue(), 40));
        glowGrad.setColorAt(1.0, QColor(0, 0, 0, 0));
        painter->setBrush(glowGrad);
        painter->drawEllipse(-24, -24, 48, 48);
    }

    // Inner filled circle
    QRadialGradient nodeGrad(0, 0, 20);
    nodeGrad.setColorAt(0, mainColor.lighter(120));
    nodeGrad.setColorAt(0.8, mainColor);
    nodeGrad.setColorAt(1.0, mainColor.darker(120));
    painter->setBrush(nodeGrad);

    if (m_hovered) {
        painter->setPen(QPen(Qt::white, 2));
    } else {
        painter->setPen(QPen(mainColor.darker(150), 1));
    }
    painter->drawEllipse(-20, -20, 40, 40);

    // Draw shorthand label inside the circle
    painter->setPen(Qt::white);
    QFont fontLabel = painter->font();
    fontLabel.setBold(true);
    fontLabel.setPixelSize(12);
    painter->setFont(fontLabel);
    QString centerChar = (m_type == Router) ? "B" : ((m_type == LocalPC) ? "JA" : "U");
    painter->drawText(QRectF(-20, -20, 40, 40), Qt::AlignCenter, centerChar);

    // Draw text labels underneath
    int textY = 28;

    // Type Label ([Gateway], [This PC])
    if (!typeLabel.isEmpty()) {
        fontLabel.setPixelSize(10);
        fontLabel.setBold(true);
        painter->setFont(fontLabel);
        painter->setPen(mainColor.lighter(110));
        painter->drawText(QRectF(-70, textY, 140, 14), Qt::AlignCenter, typeLabel);
        textY += 13;
    }

    // Device Hostname/Name
    fontLabel.setPixelSize(11);
    fontLabel.setBold(true);
    painter->setFont(fontLabel);
    painter->setPen(Qt::white);
    QString displayName = m_name;
    if (displayName.length() > 18) {
        displayName = displayName.left(15) + "...";
    }
    painter->drawText(QRectF(-70, textY, 140, 14), Qt::AlignCenter, displayName);
    textY += 13;

    // IP Address
    fontLabel.setPixelSize(10);
    fontLabel.setBold(false);
    painter->setFont(fontLabel);
    painter->setPen(QColor(160, 160, 171));
    painter->drawText(QRectF(-70, textY, 140, 13), Qt::AlignCenter, m_ip);
    textY += 12;

    // MAC Address (only show when hovered or standard size)
    fontLabel.setPixelSize(9);
    painter->setFont(fontLabel);
    painter->setPen(QColor(110, 110, 120));
    painter->drawText(QRectF(-70, textY, 140, 12), Qt::AlignCenter, m_mac);
}

void NetworkMapNode::setHovered(bool hovered)
{
    m_hovered = hovered;
    update();
}

void NetworkMapNode::hoverEnterEvent(QGraphicsSceneHoverEvent *event)
{
    setHovered(true);
    QGraphicsItem::hoverEnterEvent(event);
}

void NetworkMapNode::hoverLeaveEvent(QGraphicsSceneHoverEvent *event)
{
    setHovered(false);
    QGraphicsItem::hoverLeaveEvent(event);
}

void NetworkMapNode::registerConnection(NetworkMapConnection *connection)
{
    if (connection && !m_connections.contains(connection)) {
        m_connections.append(connection);
    }
}

QVariant NetworkMapNode::itemChange(GraphicsItemChange change, const QVariant &value)
{
    if (change == ItemPositionChange) {
        for (NetworkMapConnection *connection : m_connections) {
            if (connection) connection->prepareForNodeMove();
        }
    } else if (change == ItemPositionHasChanged && scene()) {
        scene()->update();
    }
    return QGraphicsItem::itemChange(change, value);
}

// --- NetworkMapConnection ---

NetworkMapConnection::NetworkMapConnection(NetworkMapNode *source, NetworkMapNode *dest)
    : m_source(source)
    , m_dest(dest)
{
    setZValue(-1); // Connections should be rendered behind nodes
    if (m_source) m_source->registerConnection(this);
    if (m_dest) m_dest->registerConnection(this);
}

void NetworkMapConnection::prepareForNodeMove()
{
    prepareGeometryChange();
}

QRectF NetworkMapConnection::boundingRect() const
{
    if (!m_source || !m_dest)
        return QRectF();

    QPointF p1 = m_source->pos();
    QPointF p2 = m_dest->pos();
    return QRectF(p1, p2).normalized().adjusted(-10, -10, 10, 10);
}

void NetworkMapConnection::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);

    if (!m_source || !m_dest)
        return;

    painter->setRenderHint(QPainter::Antialiasing);

    QPointF p1 = m_source->pos();
    QPointF p2 = m_dest->pos();

    // Standard dashed link line
    QPen linePen(QColor(45, 52, 54, 180), 1, Qt::DashLine);
    painter->setPen(linePen);
    painter->drawLine(p1, p2);

    // Glowing connection line overlay (drawn with alpha)
    QColor connectionColor = QColor(9, 132, 227, 80); // Default blue
    if (m_dest->nodeType() == NetworkMapNode::LocalPC) {
        connectionColor = QColor(108, 92, 231, 80); // Indigo for local PC
    }
    QPen glowPen(connectionColor, 1.5, Qt::SolidLine);
    painter->setPen(glowPen);
    painter->drawLine(p1, p2);

    // Animated signal/traffic pulse dot moving from source to dest
    QPointF direction = p2 - p1;
    double length = std::sqrt(direction.x() * direction.x() + direction.y() * direction.y());
    if (length > 0) {
        QPointF dotPos = p1 + direction * s_animationPhase;
        
        painter->setPen(Qt::NoPen);
        QColor dotColor = (m_dest->nodeType() == NetworkMapNode::LocalPC) ? QColor(162, 155, 254) : QColor(129, 236, 236);
        
        // Draw glow
        QRadialGradient dotGlow(dotPos, 6);
        dotGlow.setColorAt(0, dotColor);
        dotGlow.setColorAt(1, QColor(0, 0, 0, 0));
        painter->setBrush(dotGlow);
        painter->drawEllipse(dotPos, 6, 6);

        // Draw core
        painter->setBrush(Qt::white);
        painter->drawEllipse(dotPos, 2.5, 2.5);
    }
}

void NetworkMapConnection::setAnimationPhase(double phase)
{
    s_animationPhase = phase;
}

// --- NetworkMapView ---

NetworkMapView::NetworkMapView(QWidget *parent)
    : QGraphicsView(parent)
    , m_scene(new QGraphicsScene(this))
    , m_gatewayNode(nullptr)
    , m_localPcNode(nullptr)
    , m_animPhase(0.0)
{
    setScene(m_scene);
    
    // Config properties for modern look and interactivity
    setDragMode(QGraphicsView::ScrollHandDrag);
    setRenderHint(QPainter::Antialiasing);
    setRenderHint(QPainter::TextAntialiasing);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    
    // Scene bounds - dynamically grows
    m_scene->setSceneRect(-2000, -2000, 4000, 4000);
}

void NetworkMapView::clearMap(const QString &gatewayIp, const QString &localIp)
{
    m_scene->clear();
    m_devices.clear();

    // Re-create gateway/router at center (0,0)
    m_gatewayNode = new NetworkMapNode(NetworkMapNode::Router, gatewayIp, "NIEZNANY MAC", "Brama sieciowa (Router)");
    m_gatewayNode->setPos(0, 0);
    m_scene->addItem(m_gatewayNode);

    // Re-create this local PC node, positioned slightly off-center to the left
    if (localIp != gatewayIp) {
        m_localPcNode = new NetworkMapNode(NetworkMapNode::LocalPC, localIp, "KARTA LOKALNA", "Ten komputer");
        m_localPcNode->setPos(-150, 0);
        m_scene->addItem(m_localPcNode);

        // Connect Local PC to Gateway
        NetworkMapConnection *conn = new NetworkMapConnection(m_gatewayNode, m_localPcNode);
        m_scene->addItem(conn);
    } else {
        m_localPcNode = m_gatewayNode; // Current PC is the gateway/router or no separate IP
    }

    centerOn(0, 0);
}

void NetworkMapView::addDevice(const QString &ip, const QString &mac, const QString &name)
{
    // Check if this device is already in the map (by IP)
    for (NetworkMapNode *node : m_devices) {
        if (node->ip() == ip) {
            return; // Already exists
        }
    }
    
    // Also skip if it's the gateway or local PC
    if (ip == m_gatewayNode->ip() || (m_localPcNode && ip == m_localPcNode->ip())) {
        return;
    }

    // Determine position based on spiral pattern
    int index = m_devices.size();
    double radius = 180.0;
    
    // Spiral math: 8 devices per loop, expanding outward
    int itemsPerRing = 8;
    int ring = index / itemsPerRing;
    int indexInRing = index % itemsPerRing;
    
    radius += ring * 90.0;
    double angleOffset = (ring % 2 == 0) ? 0.0 : (M_PI / itemsPerRing); // Alternate offsets to look organic
    double angle = angleOffset + (2.0 * M_PI * indexInRing) / itemsPerRing;

    double x = radius * std::cos(angle);
    double y = radius * std::sin(angle);

    NetworkMapNode *node = new NetworkMapNode(NetworkMapNode::StandardDevice, ip, mac, name);
    node->setPos(x, y);
    m_scene->addItem(node);
    m_devices.append(node);

    // Create a connection line to the Gateway Router
    NetworkMapConnection *conn = new NetworkMapConnection(m_gatewayNode, node);
    m_scene->addItem(conn);
}

void NetworkMapView::triggerAnimationUpdate()
{
    m_animPhase += 0.02;
    if (m_animPhase > 1.0) {
        m_animPhase = 0.0;
    }
    NetworkMapConnection::setAnimationPhase(m_animPhase);
    m_scene->update();
}

void NetworkMapView::wheelEvent(QWheelEvent *event)
{
    // Zoom factor: 1.15 for zoom in, 1/1.15 for zoom out
    double scaleFactor = 1.15;
    if (event->angleDelta().y() < 0) {
        scaleFactor = 1.0 / scaleFactor;
    }
    
    // Limit zoom levels to prevent user getting lost
    double currentScale = transform().m11();
    if ((scaleFactor > 1.0 && currentScale < 3.0) || (scaleFactor < 1.0 && currentScale > 0.3)) {
        scale(scaleFactor, scaleFactor);
    }
}

void NetworkMapView::drawBackground(QPainter *painter, const QRectF &rect)
{
    // Custom dark sci-fi background with grid lines
    painter->fillRect(rect, QColor(18, 18, 20));

    QPen pen(QColor(45, 52, 54, 50), 1);
    painter->setPen(pen);

    // Draw grid
    const int gridSize = 60;
    qreal left = std::floor(rect.left() / gridSize) * gridSize;
    qreal top = std::floor(rect.top() / gridSize) * gridSize;

    QList<QLineF> lines;
    for (qreal x = left; x < rect.right(); x += gridSize) {
        lines.append(QLineF(x, rect.top(), x, rect.bottom()));
    }
    for (qreal y = top; y < rect.bottom(); y += gridSize) {
        lines.append(QLineF(rect.left(), y, rect.right(), y));
    }
    painter->drawLines(lines.toVector());

    // Draw a subtle center radar glow
    QRadialGradient centerGlow(0, 0, 500);
    centerGlow.setColorAt(0, QColor(0, 184, 148, 10));
    centerGlow.setColorAt(1, QColor(0, 0, 0, 0));
    painter->setBrush(centerGlow);
    painter->setPen(Qt::NoPen);
    painter->drawEllipse(-500, -500, 1000, 1000);
}
