#pragma once
#include <QColor>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QLineF>
#include <QList>
#include <QPainter>
#include <QPainterPathStroker>
#include <QPolygonF>
#include <QString>
#include "symbolitem.h"

// Nature d'un fil et couleur proposée (modifiable fil par fil)
struct WireNature { const char *id; const char *label; QRgb rgb; };

inline const QList<WireNature> &wireNatures()
{
    static const QList<WireNature> n = {
                                         {"OTHER",  "Autre / signal",        qRgb(0, 110, 0)},
                                         {"L1",     "Phase L1 (marron)",     qRgb(120, 70, 30)},
                                         {"L2",     "Phase L2 (noir)",       qRgb(20, 20, 20)},
                                         {"L3",     "Phase L3 (gris)",       qRgb(130, 130, 130)},
                                         {"N",      "Neutre (bleu clair)",   qRgb(70, 150, 255)},
                                         {"PE",     "Terre PE (vert/jaune)", qRgb(0, 150, 60)},
                                         {"CMD_AC", "Commande AC (rouge)",   qRgb(210, 0, 0)},
                                         {"DC_P",   "DC + (bleu)",           qRgb(0, 60, 200)},
                                         {"DC_N",   "DC 0 V (bleu foncé)",   qRgb(0, 30, 120)},
                                         };
    return n;
}

inline QColor wireNatureColor(const QString &id)
{
    for (const WireNature &n : wireNatures())
        if (id == QLatin1String(n.id))
            return QColor(n.rgb);
    return QColor(wireNatures().first().rgb);
}

inline QString wireNatureLabel(const QString &id)
{
    for (const WireNature &n : wireNatures())
        if (id == QLatin1String(n.id))
            return QString::fromUtf8(n.label);
    return id;
}

class WireItem : public QGraphicsItem
{
public:
    WireItem()
    {
        // déplaçable avec la sélection ; le décalage est reporté dans les points au relâchement (bake())
        setFlags(ItemIsSelectable | ItemIsMovable | ItemSendsGeometryChanges);
        setZValue(-1);
        m_color = wireNatureColor(m_nature);
    }

    ~WireItem() override
    {
        if (m_a.sym) m_a.sym->detach(this);
        if (m_b.sym) m_b.sym->detach(this);
    }

    SymbolItem *symA() const { return m_a.sym; }
    int pinA() const { return m_a.pin; }
    SymbolItem *symB() const { return m_b.sym; }
    int pinB() const { return m_b.pin; }

    // propriétés électriques
    QString nature() const { return m_nature; }
    QColor color() const { return m_color; }
    QString section() const { return m_section; }
    QString mark() const { return m_mark; }
    void setNature(const QString &id, bool resetColor = true)
    {
        m_nature = id;
        if (resetColor) m_color = wireNatureColor(id);
        refresh();
    }
    void setColor(const QColor &c) { m_color = c; refresh(); }
    void setSection(const QString &s) { m_section = s; refresh(); }
    void setMark(const QString &m) { prepareGeometryChange(); m_mark = m; refresh(); }

    void setPoints(const QPolygonF &p)
    {
        prepareGeometryChange();
        m_pts = p;
    }
    const QPolygonF &points() const { return m_pts; }

    bool touches(const QPointF &p, qreal tol = 0.6) const
    {
        for (int i = 0; i + 1 < m_pts.size(); ++i) {
            const QPointF a = m_pts[i], b = m_pts[i + 1];
            const QPointF d = b - a;
            const qreal l2 = d.x() * d.x() + d.y() * d.y();
            qreal t = 0;
            if (l2 > 1e-9)
                t = qBound(0.0, ((p.x() - a.x()) * d.x() + (p.y() - a.y()) * d.y()) / l2, 1.0);
            const QPointF q = a + t * d;
            if (QLineF(p, q).length() <= tol)
                return true;
        }
        return false;
    }

    void setEnds(SymbolItem *a, int pa, SymbolItem *b, int pb)
    {
        m_a = {a, pa};
        m_b = {b, pb};
        if (a) a->attach(this);
        if (b) b->attach(this);
    }

    void detachSymbol(SymbolItem *s)
    {
        if (m_a.sym == s) m_a = {};
        if (m_b.sym == s) m_b = {};
    }

    void syncEnds()
    {
        if (m_pts.size() < 2) return;
        prepareGeometryChange();
        if (m_a.sym) moveEnd(true,  mapFromScene(m_a.sym->pinScene(m_a.pin)));
        if (m_b.sym) moveEnd(false, mapFromScene(m_b.sym->pinScene(m_b.pin)));
    }

    // fil déplacé à la souris : on reporte le déplacement dans ses points (repère de la scène)
    bool bake()
    {
        if (pos().isNull()) return false;
        prepareGeometryChange();
        m_pts.translate(pos());
        setPos(0, 0);
        syncEnds();                                 // les bouts reliés restent sur leurs broches
        orthogonalize();
        return true;
    }

    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override
    {
        if (change == ItemPositionChange && scene()) {       // déplacement par pas de grille
            const QPointF p = value.toPointF();
            return QPointF(qRound(p.x() / 20.0) * 20.0, qRound(p.y() / 20.0) * 20.0);
        }
        return QGraphicsItem::itemChange(change, value);
    }

    QRectF boundingRect() const override
    {
        return m_pts.boundingRect().adjusted(-40, -30, 70, 30);
    }

    QPainterPath shape() const override
    {
        QPainterPath path;
        path.addPolygon(m_pts);
        QPainterPathStroker s;
        s.setWidth(10);
        return s.createStroke(path);
    }

    QColor simColor;                        // simulation : couleur du potentiel (invalide = hors tension)

    void paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        const bool sel = isSelected();
        p->setBrush(Qt::NoBrush);
        if (SymbolItem::simMode) {
            // le conducteur garde sa couleur ; sous tension il s'épaissit sur un halo lumineux
            // (orange en cas de court-circuit), hors tension il reste fin
            const bool on = simColor.isValid();
            if (on) {
                const bool fault = simColor == QColor(255, 130, 0);
                QPen halo(fault ? QColor(255, 130, 0, 170) : QColor(255, 215, 60, 150), 8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
                p->setPen(halo);
                p->drawPolyline(m_pts);
            }
            p->setPen(QPen(m_color, on ? 3.0 : 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p->drawPolyline(m_pts);
            if (m_nature == "PE") {
                QPen y(QColor(240, 200, 0), on ? 3.0 : 1.6);
                y.setDashPattern({3.0, 3.0});
                p->setPen(y);
                p->drawPolyline(m_pts);
            }
            return;
        }
        p->setPen(QPen(sel ? QColor(0, 120, 215) : m_color, 2));
        p->drawPolyline(m_pts);
        if (m_nature == "PE" && !sel) {                      // vert/jaune
            QPen y(QColor(240, 200, 0), 2);
            y.setDashPattern({3.0, 3.0});
            p->setPen(y);
            p->drawPolyline(m_pts);
        }
        if (!m_mark.isEmpty() && m_pts.size() >= 2)
            drawMark(p);
    }

private:
    struct End { SymbolItem *sym = nullptr; int pin = -1; };

    void refresh()
    {
        setToolTip(QString("%1 — section %2 mm²")
                       .arg(wireNatureLabel(m_nature), m_section.isEmpty() ? "?" : m_section));
        update();
    }

    void drawMark(QPainter *p) const
    {
        int best = 0;
        qreal len = -1;
        for (int i = 0; i + 1 < m_pts.size(); ++i) {
            const qreal l = QLineF(m_pts[i], m_pts[i + 1]).length();
            if (l > len) { len = l; best = i; }
        }
        const QPointF a = m_pts[best], b = m_pts[best + 1], c = (a + b) / 2;
        QFont f = p->font();
        f.setPixelSize(10);
        f.setBold(false);
        p->setFont(f);
        p->setPen(QColor(0, 70, 200));
        if (qAbs(a.y() - b.y()) < 0.01)
            p->drawText(QRectF(c.x() - 30, c.y() - 16, 60, 14), Qt::AlignCenter, m_mark);
        else
            p->drawText(QRectF(c.x() + 4, c.y() - 7, 60, 14), Qt::AlignLeft | Qt::AlignVCenter, m_mark);
    }

    // le point « p » (repère de la scène) est-il sur un autre fil, sur un segment horizontal (ou vertical)
    // qui contient aussi « np » ? (jonction en T qu'on peut faire glisser le long de ce fil)
    bool onOtherWire(const QPointF &p, const QPointF &np, bool horizontal) const
    {
        if (!scene()) return false;
        const QRectF r(QPointF(qMin(p.x(), np.x()) - 1, qMin(p.y(), np.y()) - 1), QPointF(qMax(p.x(), np.x()) + 1, qMax(p.y(), np.y()) + 1));
        for (QGraphicsItem *it : scene()->items(r)) {
            auto *w = dynamic_cast<WireItem *>(it);
            if (!w || w == this) continue;
            const QPolygonF pts = w->points().translated(w->pos());
            for (int i = 0; i + 1 < pts.size(); ++i) {
                const QPointF a = pts[i], b = pts[i + 1];
                if (horizontal) {
                    if (qAbs(a.y() - b.y()) > 0.01 || qAbs(a.y() - p.y()) > 0.01) continue;
                    const qreal lo = qMin(a.x(), b.x()) - 0.01, hi = qMax(a.x(), b.x()) + 0.01;
                    if (p.x() >= lo && p.x() <= hi && np.x() >= lo && np.x() <= hi) return true;
                } else {
                    if (qAbs(a.x() - b.x()) > 0.01 || qAbs(a.x() - p.x()) > 0.01) continue;
                    const qreal lo = qMin(a.y(), b.y()) - 0.01, hi = qMax(a.y(), b.y()) + 0.01;
                    if (p.y() >= lo && p.y() <= hi && np.y() >= lo && np.y() <= hi) return true;
                }
            }
        }
        return false;
    }

    void moveEnd(bool first, const QPointF &q)
    {
        const int n = m_pts.size();
        if (n == 2) {
            const QPointF other = first ? m_pts[1] : m_pts[0];
            const QPointF old = first ? m_pts[0] : m_pts[1];
            // fil droit dont l'autre bout est un noeud (piqué sur un autre fil) : le noeud glisse le long
            // de ce fil pour que la dérivation reste droite quand on déplace l'appareil
            const End &far = first ? m_b : m_a;
            if (!far.sym) {
                const bool vert = qAbs(old.x() - other.x()) < 0.01, hor = qAbs(old.y() - other.y()) < 0.01;
                const QPointF so = mapToScene(other);
                if (vert && qAbs(q.x() - old.x()) > 0.01) {
                    const QPointF no(q.x(), other.y());
                    if (onOtherWire(so, mapToScene(no), true)) {
                        prepareGeometryChange();
                        m_pts[first ? 0 : 1] = q;
                        m_pts[first ? 1 : 0] = no;
                        update();
                        return;
                    }
                } else if (hor && qAbs(q.y() - old.y()) > 0.01) {
                    const QPointF no(other.x(), q.y());
                    if (onOtherWire(so, mapToScene(no), false)) {
                        prepareGeometryChange();
                        m_pts[first ? 0 : 1] = q;
                        m_pts[first ? 1 : 0] = no;
                        update();
                        return;
                    }
                }
            }
            if (!qFuzzyCompare(q.x() + 1, other.x() + 1) && !qFuzzyCompare(q.y() + 1, other.y() + 1)) {
                const QPointF corner(q.x(), other.y());
                QPolygonF np;
                if (first) np << q << corner << other;
                else       np << other << corner << q;
                m_pts = np;
            } else {
                m_pts[first ? 0 : 1] = q;
            }
            return;
        }
        tidy();                                        // pas de segment nul : il fausserait le sens du dernier segment
        const int n2 = m_pts.size();
        if (n2 == 2) { moveEnd(first, q); return; }
        const int i = first ? 0 : n2 - 1;
        const int j = first ? 1 : n2 - 2;
        const bool horizontal = qAbs(m_pts[i].y() - m_pts[j].y()) < 0.01;
        if (horizontal) m_pts[j].setY(q.y());
        else            m_pts[j].setX(q.x());
        m_pts[i] = q;
        orthogonalize();
    }

public:
    // supprime les points en double et les points alignés inutiles (le fil garde au moins 2 points)
    void tidy()
    {
        QPolygonF r;
        for (const QPointF &p : std::as_const(m_pts))
            if (r.isEmpty() || QLineF(r.last(), p).length() > 0.01) r << p;
        for (int k = 1; k + 1 < r.size();) {
            const QPointF a = r[k - 1], b = r[k], c = r[k + 1];
            const bool col = (qAbs(a.x() - b.x()) < 0.01 && qAbs(b.x() - c.x()) < 0.01) || (qAbs(a.y() - b.y()) < 0.01 && qAbs(b.y() - c.y()) < 0.01);
            if (col) r.remove(k); else ++k;
        }
        if (r.size() < 2) { if (m_pts.size() >= 2) r = QPolygonF() << m_pts.first() << m_pts.last(); else return; }
        if (r != m_pts) { prepareGeometryChange(); m_pts = r; }
    }
    // tout segment en biais reçoit un coude : un fil reste toujours horizontal / vertical
    void orthogonalize()
    {
        QPolygonF r;
        for (int k = 0; k < m_pts.size(); ++k) {
            if (k > 0) {
                const QPointF a = r.last(), b = m_pts[k];
                if (qAbs(a.x() - b.x()) > 0.01 && qAbs(a.y() - b.y()) > 0.01)
                    r << QPointF(b.x(), a.y());
            }
            r << m_pts[k];
        }
        if (r != m_pts) { prepareGeometryChange(); m_pts = r; }
        tidy();
    }
    bool hasFreeEnd(bool first) const { return !(first ? m_a.sym : m_b.sym); }
    // déplace un bout libre (noeud) en gardant le fil orthogonal
    void moveFreeEnd(bool first, const QPointF &sceneP)
    {
        prepareGeometryChange();
        moveEnd(first, mapFromScene(sceneP));
        update();
    }

private:

    QPolygonF m_pts;
    End m_a, m_b;
    QString m_nature = "OTHER", m_section, m_mark;
    QColor m_color;
};