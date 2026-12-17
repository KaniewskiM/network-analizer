#ifndef NETWORKMAPVIEW_H
#define NETWORKMAPVIEW_H

#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QGraphicsSceneHoverEvent>
#include <QWheelEvent>
#include <QMouseEvent>
#include <QList>

class NetworkMapConnection;

class NetworkMapNode : public QGraphicsItem
{
public:
    enum NodeType { Router, LocalPC, StandardDevice };

    NetworkMapNode(NodeType type, const QString &ip, const QString &mac, const QString &name);

    QRectF boundingRect() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

    NodeType nodeType() const { return m_type; }
    QString ip() const { return m_ip; }
    QString mac() const { return m_mac; }
    QString name() const { return m_name; }

    void setHovered(bool hovered);
    void registerConnection(NetworkMapConnection *connection);

protected:
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override;
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;

private:
    NodeType m_type;
    QString m_ip;
    QString m_mac;
    QString m_name;
    bool m_hovered;
    QList<NetworkMapConnection*> m_connections;
};

class NetworkMapConnection : public QGraphicsItem
{
public:
    NetworkMapConnection(NetworkMapNode *source, NetworkMapNode *dest);

    QRectF boundingRect() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

    static void setAnimationPhase(double phase);
    void prepareForNodeMove();

private:
    NetworkMapNode *m_source;
    NetworkMapNode *m_dest;
    static double s_animationPhase; // shared phase for traffic animation
};

class NetworkMapView : public QGraphicsView
{
    Q_OBJECT
public:
    explicit NetworkMapView(QWidget *parent = nullptr);

    void clearMap(const QString &gatewayIp, const QString &localIp);
    void addDevice(const QString &ip, const QString &mac, const QString &name);
    void triggerAnimationUpdate();

protected:
    void wheelEvent(QWheelEvent *event) override;
    void drawBackground(QPainter *painter, const QRectF &rect) override;

private:
    QGraphicsScene *m_scene;
    NetworkMapNode *m_gatewayNode;
    NetworkMapNode *m_localPcNode;
    QList<NetworkMapNode*> m_devices;
    double m_animPhase;
};

#endif // NETWORKMAPVIEW_H
