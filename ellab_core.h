#pragma once
// Laboratoire d'électronique : symboles des composants, partagés par les expériences.
#include "emlab_core.h"

namespace em {

const QColor cOn(39, 134, 84), cHot(214, 48, 49), cVolt(45, 98, 200), cOff(178, 184, 194), cPale(255, 246, 214);

// Liste de points explicite : QPolygonF({a, b}) est ambigu pour Clang (macOS), qui peut aussi y lire un QRectF.
inline QPolygonF poly(std::initializer_list<QPointF> pts) { return QPolygonF(QList<QPointF>(pts)); }

inline void dot(QPainter &p, const QPointF &c, const QColor &col = cInk) { p.setPen(Qt::NoPen); p.setBrush(col); p.drawEllipse(c, 4.5, 4.5); }
inline void seg(QPainter &p, const QPointF &a, const QPointF &b, const QColor &c = cInk, double w = 3) { wire(p, poly({a, b}), c, w); }
inline void label(QPainter &p, const QPointF &c, const QString &t, int px = 15, const QColor &col = cInk, bool bold = false)
{
    text(p, QRectF(c.x() - 90, c.y() - 11, 180, 22), t, px, col, bold);
}
inline void panel(QPainter &p, const QRectF &r, const QColor &fill = Qt::white, const QColor &edge = QColor(208, 213, 221))
{
    p.setPen(QPen(edge, 1.5)); p.setBrush(fill); p.drawRoundedRect(r, 8, 8);
}
inline void note(QPainter &p, const QRectF &r, const QString &t, int px = 15, const QColor &c = cInk, bool bold = false)
{
    text(p, r, t, px, c, bold, Qt::AlignCenter | Qt::TextWordWrap);
}
inline void ground(QPainter &p, const QPointF &c)
{
    seg(p, c, c + QPointF(0, 10), cInk, 2.5);
    for (int i = 0; i < 3; ++i) seg(p, c + QPointF(-14 + 5 * i, 10 + 6 * i), c + QPointF(14 - 5 * i, 10 + 6 * i), cInk, 2.5);
}
inline void battery(QPainter &p, const QPointF &c, const QString &name)           // bornes : c ± (0, 14), + en haut
{
    seg(p, c + QPointF(-20, -8), c + QPointF(20, -8), cInk, 3); seg(p, c + QPointF(-11, 8), c + QPointF(11, 8), cInk, 6);
    seg(p, c + QPointF(0, -14), c + QPointF(0, -8)); seg(p, c + QPointF(0, 8), c + QPointF(0, 14));
    label(p, c + QPointF(-28, -20), "+", 18, cHot, true);
    text(p, QRectF(c.x() + 26, c.y() - 12, 90, 24), name, 15, cInk, true, Qt::AlignLeft | Qt::AlignVCenter);
}
inline void acSource(QPainter &p, const QPointF &c, double r = 26)
{
    p.setPen(QPen(cInk, 2.5)); p.setBrush(Qt::white); p.drawEllipse(c, r, r);
    QPainterPath s(c + QPointF(-r * 0.6, 0)); s.cubicTo(c + QPointF(-r * 0.25, -r * 0.9), c + QPointF(r * 0.25, r * 0.9), c + QPointF(r * 0.6, 0));
    p.setBrush(Qt::NoBrush); p.setPen(QPen(cVolt, 2.5)); p.drawPath(s);
}
// condensateur centré en c ; vertical : les fils arrivent par le haut et par le bas (bornes à ± 8)
inline void capacitor(QPainter &p, const QPointF &c, bool vertical, const QColor &col = cInk)
{
    for (int s : {-1, 1})
        vertical ? seg(p, c + QPointF(-22, 8 * s), c + QPointF(22, 8 * s), col, 4) : seg(p, c + QPointF(8 * s, -22), c + QPointF(8 * s, 22), col, 4);
}
// bobine entre a et b (horizontale ou verticale), n arcs
inline void inductor(QPainter &p, const QPointF &a, const QPointF &b, int n = 4, const QColor &col = cCu)
{
    const bool h = std::abs(b.x() - a.x()) > std::abs(b.y() - a.y()); const double d = (h ? b.x() - a.x() : b.y() - a.y()) / n;
    p.setPen(QPen(col, 4, Qt::SolidLine, Qt::RoundCap)); p.setBrush(Qt::NoBrush);
    for (int i = 0; i < n; ++i)
        h ? p.drawArc(QRectF(a.x() + i * d, a.y() - d / 2, d, d), 0, 180 * 16) : p.drawArc(QRectF(a.x() - d / 2, a.y() + i * d, d, d), -90 * 16, 180 * 16);
}
inline void field(QPainter &p, const QPointF &c, double rx, double ry, double k)      // champ de la bobine, k de 0 à 1
{
    p.setBrush(Qt::NoBrush);
    for (int i = 1; i <= 3; ++i) { QColor q = cF; q.setAlphaF(qBound(0.0, k * (0.75 - 0.17 * i), 1.0)); p.setPen(QPen(q, 2)); p.drawEllipse(c, rx * (0.7 + 0.22 * i), ry * (0.3 + 0.35 * i)); }
}
inline void diode(QPainter &p, const QPointF &c, double angle, bool on, double s = 1)  // angle en degrés, 0 = passant vers la droite
{
    p.save(); p.translate(c); p.rotate(angle); p.scale(s, s);
    const QColor col = on ? cOn : cInk;
    p.setPen(QPen(col, 2.8)); p.setBrush(on ? QColor(150, 220, 175) : QColor(Qt::white));
    p.drawPolygon(poly({QPointF(-12, -13), QPointF(-12, 13), QPointF(12, 0)})); p.drawLine(QPointF(12, -13), QPointF(12, 13));
    p.restore();
}
inline void switchV(QPainter &p, const QPointF &a, const QPointF &b, bool closed)     // interrupteur vertical, de a (haut) à b (bas)
{
    const QColor c = closed ? cOn : cInk; const double h = b.y() - a.y();
    seg(p, b, closed ? a : a + QPointF(-h * 0.45, h * 0.12), c, closed ? 5 : 3.5);
    for (const QPointF &q : {a, b}) { p.setPen(QPen(c, 2)); p.setBrush(Qt::white); p.drawEllipse(q, 4.5, 4.5); }
}
// transistor bipolaire : base en c + (∓45, 0), autres bornes en c + (±14, ±45) ; NPN : collecteur en haut, PNP : émetteur en haut
inline void bjt(QPainter &p, const QPointF &c, bool npn, double on, bool mirror = false)
{
    p.save(); p.translate(c); if (mirror) p.scale(-1, 1);
    p.setPen(QPen(cInk, 2)); p.setBrush(on > 0.02 ? QColor(int(255 - 85 * qMin(on, 1.0)), 246, int(255 - 65 * qMin(on, 1.0))) : QColor(Qt::white)); p.drawEllipse(QPointF(0, 0), 34, 34);
    const QColor col = on > 0.02 ? cOn : cInk;
    seg(p, {-45, 0}, {-10, 0}, col, 3); seg(p, {-10, -18}, {-10, 18}, cInk, 5);
    wire(p, poly({QPointF(-10, -8), QPointF(14, -25), QPointF(14, -45)}), col, 3); wire(p, poly({QPointF(-10, 8), QPointF(14, 25), QPointF(14, 45)}), col, 3);
    npn ? arrow(p, {-7, 10}, {11, 23}, col, 2.6) : arrow(p, {14, -25}, {-5, -11.5}, col, 2.6);
    p.restore();
}
// ampli op : entrées en c + (-60, ∓30), sortie en c + (70, 0) ; entrée − en haut
inline void opamp(QPainter &p, const QPointF &c, const QColor &fill = QColor(255, 248, 230))
{
    p.setPen(QPen(cInk, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)); p.setBrush(fill);
    p.drawPolygon(poly({c + QPointF(-60, -62), c + QPointF(-60, 62), c + QPointF(70, 0)}));
    label(p, c + QPointF(-44, -30), "−", 22, cInk, true); label(p, c + QPointF(-44, 30), "+", 22, cInk, true);
}
inline void gauge(QPainter &p, const QRectF &r, const QString &name, double k, const QString &val)   // k : part de la limite, rouge au-delà de 1
{
    const bool over = k > 1.0001;
    text(p, QRectF(r.left(), r.top() - 24, r.width(), 20), name, 14, cInk, true, Qt::AlignLeft | Qt::AlignVCenter);
    p.setPen(Qt::NoPen); p.setBrush(QColor(228, 231, 236)); p.drawRoundedRect(r, 5, 5);
    p.setBrush(over ? cHot : cOn); p.drawRoundedRect(QRectF(r.left(), r.top(), r.width() * qBound(0.015, k / 1.5, 1.0), r.height()), 5, 5);
    seg(p, {r.left() + r.width() / 1.5, r.top() - 4}, {r.left() + r.width() / 1.5, r.bottom() + 4}, cInk, 2);
    text(p, QRectF(r.left(), r.bottom() + 3, r.width(), 20), val, 13, over ? cHot : cGrey, over, Qt::AlignLeft | Qt::AlignVCenter);
}
// petite courbe dans la scène : y(x) pour x de 0 à 1, bornée par lo et hi
inline void spark(QPainter &p, const QRectF &r, const QVector<double> &y, double lo, double hi, const QColor &c, double w = 2.2)
{
    QPolygonF q; const int n = int(y.size());
    for (int i = 0; i < n; ++i) q << QPointF(r.left() + r.width() * i / qMax(1, n - 1), r.bottom() - (qBound(lo, y[i], hi) - lo) / (hi - lo) * r.height());
    wire(p, q, c, w);
}

} // namespace em
