// Voltix - symbole d'automate programmable (bibliothèque d'électrotechnique)
// Broches en haut : +24V, 0V, COM (commun des entrées), %I0.0 ... ; en bas : COM Q (commun des sorties
// à relais), %Q0.0 ... Le programme (Grafcet + Ladder) est rangé dans la propriété « Programme ».
// Double-clic : éditeur de programme (plceditor.h).
#pragma once
#include "plc.h"
#include "symbolitem.h"

#include <QFont>
#include <QPainter>

class AutomateItem : public SymbolItem
{
public:
    // Automate type Modicon M221 (TM221CE..R) : alimentation 100-240 V AC (PH N PE), alimentation capteurs
    // 24 V DC fournie par l'automate (24V / 0V), entrees %I0.x avec commun « DC IN », sorties a relais
    // %Q0.x par groupes de 4 avec un commun COM0, COM1... par groupe.
    static constexpr qreal P = 40;          // pas des broches (comme le folio de cablage)

    AutomateItem(const QString &kind, int nIn, int nOut, const QString &model)
        : m_kind(kind), m_in(nIn), m_out(nOut), m_model(model)
    {
        props = {
            {"Valeur", model, "", "Référence de l'automate", false},
            {"Champ 3", "", "", "Champ libre 3", false},
            {"Champ 4", "", "", "Champ libre 4", false},
            {"Programme", defaultProgram(), "", "Programme (Grafcet + Ladder)", false},
        };
        m_groups = (m_out + 3) / 4;
        const int top = 3 + m_in, bot = m_out + m_groups;
        m_w = qMax(top, bot + 2) * P + 120;
    }

    QString prefix() const override { return "API"; }
    QString kind() const override { return m_kind; }
    QString title() const override { return QString("Automate programmable %1 E/S (%2 E / %3 S)").arg(m_in + m_out).arg(m_in).arg(m_out); }
    int pinCount() const override { return 6 + m_in + m_groups + m_out; }
    int inputs() const { return m_in; }
    int outputs() const { return m_out; }

    // index des broches
    int pinPh() const { return 0; }
    int pinN() const { return 1; }
    int pinPe() const { return 2; }
    int pinPlus() const { return 3; }                 // 24 V capteurs (sortie de l'automate)
    int pinZero() const { return 4; }                 // 0 V capteurs
    int pinComI() const { return 5; }                 // commun des entrees (DC IN)
    int pinIn(int i) const { return 6 + i; }
    int pinOut(int j) const { return 6 + m_in + (j / 4) * 5 + 1 + (j % 4); }
    int pinComOf(int j) const { return 6 + m_in + (j / 4) * 5; }

    QPointF pinLocal(int i) const override
    {
        const qreal x0 = -m_w / 2 + 120;
        if (i < 3) return QPointF(-m_w / 2 - 20, -20 + 20 * i);                 // PH N PE a gauche
        if (i < 6 + m_in) return QPointF(x0 + (i - 3) * P, -120);             // 24V 0V DCIN %I... (sur la grille)
        return QPointF(x0 + 2 * P + (i - 6 - m_in) * P, 120);                 // COMg Q Q Q Q ...
    }
    QString pinName(int i) const
    {
        static const char *l[6] = {"PH", "N", "PE", "24V", "0V", "DC IN"};
        if (i < 6) return l[i];
        if (i < 6 + m_in) return QString("%I0.%1").arg(i - 6);
        const int k = i - 6 - m_in, g = k / 5, r = k % 5;
        if (r == 0) return QString("COM%1").arg(g);
        return QString("%Q0.%1").arg(g * 4 + r - 1);
    }

    QString programText() const
    {
        for (const Prop &p : props)
            if (p.name == "Programme")
                return p.value;
        return QString();
    }
    void setProgramText(const QString &s)
    {
        for (Prop &p : props)
            if (p.name == "Programme")
                p.value = s;
        update();
    }
    PlcProgram program() const { return PlcProgram::fromJsonString(programText()); }

    // état affiché pendant la simulation
    QSet<int> liveIn, liveOut;
    bool running = false;

    QStringList labelLines() const override
    {
        QStringList l;
        if (showRef && !ref.isEmpty()) l << ref;
        return l;
    }

protected:
    QRectF bodyRect() const override { return QRectF(-m_w / 2 - 22, -126, m_w + 22, 252); }

    void drawBody(QPainter *p) const override
    {
        const QPen base = p->pen();
        const QRectF box(-m_w / 2, -90, m_w, 180);
        const QColor ink = isSelected() ? base.color() : QColor(25, 25, 25);
        p->save();
        p->setPen(QPen(ink, 1.6));
        p->setBrush(Qt::white);
        p->drawRect(box);
        QFont f = p->font();
        f.setBold(true);
        if (simMode) {
            p->setBrush(running ? QColor(60, 220, 90) : QColor(150, 150, 150));
            p->setPen(Qt::NoPen);
            p->drawEllipse(QPointF(box.left() + 30, -8), 6, 6);
            f.setPixelSize(10);
            p->setFont(f);
            p->setPen(running ? QColor(20, 140, 50) : QColor(120, 120, 120));
            p->drawText(QRectF(box.left() + 40, -16, 60, 16), Qt::AlignVCenter | Qt::AlignLeft, running ? "RUN" : "STOP");
        }
        f.setBold(false);
        f.setPixelSize(9);
        p->setFont(f);
        // alimentation PH N PE
        for (int i = 0; i < 3; ++i) {
            const QPointF q = pinLocal(i);
            p->setPen(QPen(ink, 1.4));
            p->drawLine(q, QPointF(box.left(), q.y()));
            p->setPen(ink);
            p->drawText(QRectF(box.left() + 3, q.y() - 7, 30, 14), Qt::AlignVCenter | Qt::AlignLeft, pinName(i));
        }
        // entrées
        for (int i = 3; i < 6 + m_in; ++i) {
            const QPointF q = pinLocal(i);
            p->setPen(QPen(ink, 1.4));
            p->drawLine(q, QPointF(q.x(), box.top()));
            const bool lit = i >= 6 && liveIn.contains(i - 6);
            if (i >= 6) {
                p->setPen(QPen(QColor(60, 60, 60), 0.8));
                p->setBrush(simMode && lit ? QColor(40, 230, 60) : QColor(225, 230, 225));
                p->drawRect(QRectF(q.x() - 3, box.top() + 26, 6, 6));
            }
            p->setPen(ink);
            p->drawText(QRectF(q.x() - P / 2, box.top() + 4, P, 14), Qt::AlignCenter, pinName(i).replace('.', ','));
        }
        // sorties à relais par groupes
        const qreal yb = box.bottom() - 26;
        for (int g = 0; g < m_groups; ++g) {
            const int cpin = 6 + m_in + g * 5;
            const QPointF c = pinLocal(cpin);
            const int nq = qMin(4, m_out - g * 4);
            const QPointF last = pinLocal(cpin + nq);
            p->setPen(QPen(ink, 1.4));
            p->drawLine(c, QPointF(c.x(), yb - 38));                               // commun
            p->drawLine(QPointF(c.x(), yb - 38), QPointF(last.x() - 12, yb - 38));
            p->setPen(ink);
            p->drawText(QRectF(c.x() - P / 2 + 4, yb + 6, P, 14), Qt::AlignLeft | Qt::AlignVCenter, pinName(cpin));
            for (int k = 1; k <= nq; ++k) {
                const int j = g * 4 + k - 1;
                const QPointF q = pinLocal(cpin + k);
                const bool on = simMode && liveOut.contains(j);
                p->setPen(QPen(on ? QColor(20, 160, 60) : ink, 1.4));
                p->drawLine(QPointF(q.x() - 12, yb - 38), QPointF(q.x() - 12, yb - 30));
                // contact à fermeture : lame inclinée, verticale quand la sortie est active
                if (on) p->drawLine(QPointF(q.x() - 12, yb - 30), QPointF(q.x(), yb - 4));
                else p->drawLine(QPointF(q.x() - 12, yb - 30), QPointF(q.x() + 4, yb - 6));
                p->drawLine(QPointF(q.x(), yb - 4), q);
                p->setPen(ink);
                p->save();
                p->translate(q.x() + 12, yb - 22);
                p->rotate(-90);
                p->drawText(QRectF(-24, -7, 48, 12), Qt::AlignCenter, pinName(cpin + k).replace('.', ','));
                p->restore();
            }
        }
        p->restore();
        p->setPen(base);
    }

private:
    static QString defaultProgram()
    {
        PlcProgram pr;
        GStep s;
        s.num = 1;
        s.initial = true;
        s.comment = "Attente";
        pr.steps << s;
        LdRung r;
        r.name = "Rung0";
        pr.rungs << r;
        return pr.toJsonString();
    }

    QString m_kind;
    int m_in, m_out, m_groups = 1;
    QString m_model;
    qreal m_w = 200;
};

inline SymbolItem *makePlcSymbol(const QString &kind)
{
    if (kind == "e_plc_24") return new AutomateItem(kind, 14, 10, "TM221CE24R");
    if (kind == "e_plc_40") return new AutomateItem(kind, 24, 16, "TM221CE40R");
    if (kind == "e_plc_16") return new AutomateItem(kind, 9, 7, "TM221CE16R");
    return nullptr;
}
