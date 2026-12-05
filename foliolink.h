// Voltix - renvoi de folio (électrotechnique), à la manière de WinRelais
// Un conducteur qui quitte un folio se termine par un renvoi « départ » portant un nom (L1, N, 24V...) ;
// il réapparaît dans le folio de destination par un renvoi « arrivée » du même nom. Tous les renvois de
// même nom sont électriquement reliés, et chacun affiche l'emplacement « folio - colonne » des autres.
// Ce texte de référence peut être déplacé à la souris ou masqué.
#pragma once
#include "symbolitem.h"
#include <QFontMetricsF>

class FolioLinkItem : public SymbolItem
{
public:
    FolioLinkItem()
    {
        showRef = false;
        props = {
            {"Nom", "", "", "Nom du signal (les renvois de même nom sont reliés)", false},
            {"Sens", "Départ", "", "Départ (le conducteur quitte le folio) ou Arrivée", false},
            {"Texte", "Oui", "", "Afficher la référence du renvoi (folio - colonne)", false},
            {"Position", "", "", "Position du texte de référence (réglée à la souris)", false},
        };
    }
    QString prefix() const override { return "RV"; }
    QString kind() const override { return "e_renvoi"; }
    QString title() const override { return "Renvoi de folio"; }
    int pinCount() const override { return 1; }
    QPointF pinLocal(int) const override { return QPointF(0, 0); }

    QString prop(const QString &n) const
    {
        for (const Prop &p : props) if (p.name == n) return p.value.trimmed();
        return QString();
    }
    void setProp(const QString &n, const QString &v)
    {
        for (Prop &p : props) if (p.name == n) { p.value = v; return; }
        props.append({n, v, "", "", false});
    }
    QString name() const { return prop("Nom"); }
    bool arrival() const { return prop("Sens").toLower().startsWith("arr"); }
    bool textVisible() const { return !prop("Texte").toLower().startsWith("n"); }

    // texte de référence : position (repère de la scène, relative au symbole) ; vide = position par défaut
    QString refText() const { return xref.isEmpty() ? QString("?") : xref; }
    QRectF labelRect() const                       // coordonnées alignées sur la scène, origine = pos()
    {
        QFont f;
        f.setPixelSize(11);
        const qreal w = QFontMetricsF(f).horizontalAdvance(refText()) + 6, h = 15;
        const QStringList xy = prop("Position").split(';');
        if (xy.size() == 2)
            return QRectF(xy[0].toDouble(), xy[1].toDouble(), w, h);
        // par défaut : sous la flèche, quelle que soit l'orientation du symbole
        QTransform t;
        t.rotate(rotation());
        const QPointF c = t.map(QPointF(arrival() ? 45 : 35, 0));
        const bool vertical = qAbs(std::sin(qDegreesToRadians(rotation()))) > 0.5;
        if (vertical)
            return QRectF(c.x() + 14, c.y() - h / 2, w, h);
        return QRectF(c.x() - w / 2, c.y() + 12, w, h);
    }
    QRectF labelSceneRect() const { return labelRect().translated(pos()); }
    void setLabelPos(const QPointF &topLeft)       // coordonnées relatives au symbole
    {
        prepareGeometryChange();
        setProp("Position", QString("%1;%2").arg(qRound(topLeft.x())).arg(qRound(topLeft.y())));
        update();
    }
    void resetLabelPos()
    {
        prepareGeometryChange();
        setProp("Position", QString());
        update();
    }

    QRectF boundingRect() const override
    {
        QRectF r = SymbolItem::boundingRect();
        if (textVisible()) {
            QTransform t;
            t.rotate(-rotation());
            r |= t.mapRect(labelRect()).adjusted(-4, -4, 4, 4);
        }
        return r;
    }
    QStringList labelLines() const override { return {}; }

protected:
    QRectF bodyRect() const override { return QRectF(-2, -11, 72, 22); }
    void drawBody(QPainter *p) const override
    {
        const QPen pen = p->pen();
        p->drawLine(QPointF(0, 0), QPointF(14, 0));
        QPolygonF poly;
        if (arrival())          // flèche qui entre dans le folio (pointe vers le conducteur)
            poly << QPointF(14, 0) << QPointF(24, -9) << QPointF(66, -9) << QPointF(66, 9) << QPointF(24, 9);
        else                    // flèche qui sort du folio
            poly << QPointF(14, -9) << QPointF(56, -9) << QPointF(66, 0) << QPointF(56, 9) << QPointF(14, 9);
        p->setBrush(QColor(255, 250, 225));
        p->drawPolygon(poly);
        p->setBrush(Qt::NoBrush);
        QFont f = p->font();
        // nom dans la flèche, toujours lisible (on annule la rotation)
        p->save();
        p->translate(arrival() ? QPointF(45, 0) : QPointF(35, 0));
        p->rotate(-rotation());
        f.setPixelSize(11);
        f.setBold(true);
        p->setFont(f);
        p->setPen(pen.color());
        p->drawText(QRectF(-24, -8, 48, 16), Qt::AlignCenter, name().isEmpty() ? QString("?") : name());
        p->restore();
        // référence « folio - colonne » des autres renvois du même nom
        if (textVisible()) {
            p->save();
            p->rotate(-rotation());
            f.setBold(false);
            p->setFont(f);
            p->setPen(isSelected() ? pen.color() : QColor(0, 70, 200));
            p->drawText(labelRect(), Qt::AlignCenter, refText());
            p->restore();
        }
    }
};
