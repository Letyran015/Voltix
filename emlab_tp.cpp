// Laboratoire d'électromagnétisme : expériences des TP de physique appliquée (BUT1 GEII).
#include "emlab_core.h"

#include <algorithm>

namespace em {

// =================================================================== TP1 : Pt100 et pont de Wheatstone
class Pt100Exp : public Experiment
{
    int mode = 1, medium = 0; double U = 15, Tair = 20, Tset = 25, T = 20, t = 0; Trace tr{40};
    double target() const { return medium == 0 ? Tair : medium == 1 ? 0 : medium == 2 ? 35 : Tset; }
    double tau() const { return medium == 0 ? 6.0 : 2.5; }     // plus lent dans l'air que dans l'eau
    double uab() const { return wheatstone(U, 1000, 100, pt100(T)); }
    double out() const { return mode == 0 ? pt100(T) : mode == 1 ? uab() : qBound(-14.0, 20 * uab(), 14.0); }
public:
    void build(Controls &c) override
    {
        c.combo(L("Montage"), &mode, {L("Ohmmètre sur la sonde"), L("Pont de Wheatstone"), L("Pont + amplificateur ×20")}, [this] { tr.clear(); });
        c.combo(L("Sonde placée"), &medium, {L("À l'air libre"), L("Dans l'eau glacée (0 °C)"), L("Au creux de la main (35 °C)"), L("Température réglable")});
        c.slider(L("Température de la pièce"), &Tair, 10, 30, 0.5, "°C", 1);
        c.slider(L("Température réglable"), &Tset, 0, 100, 1, "°C", 0, [this] { medium = 3; });
        c.slider(L("Alimentation U"), &U, 5, 15, 0.5, "V", 1);
    }
    void step(double dt) override { t += dt; T += (target() - T) * (1 - std::exp(-dt / tau())); tr.push(t, out()); }
    void draw(QPainter &p) override
    {
        // récipient et sonde
        const QRectF pot(70, 250, 170, 200);
        if (medium == 1 || medium == 3) {
            p.setPen(Qt::NoPen); p.setBrush(medium == 1 ? QColor(150, 205, 240) : QColor(225, 190, 160)); p.drawRect(pot.adjusted(4, 45, -4, -4));
            if (medium == 1) { p.setBrush(QColor(240, 250, 255)); for (int i = 0; i < 4; ++i) p.drawRoundedRect(QRectF(82 + 38 * i, 288 + (i % 2) * 14, 28, 26), 5, 5); }
            wire(p, QPolygonF({pot.topLeft(), pot.bottomLeft(), pot.bottomRight(), pot.topRight()}), QColor(110, 140, 170), 4);
        } else if (medium == 2) {
            p.setPen(QPen(QColor(170, 110, 80), 2)); p.setBrush(QColor(240, 195, 165)); p.drawRoundedRect(QRectF(85, 330, 140, 90), 40, 40);
            text(p, QRectF(85, 422, 140, 22), L("main"), 14, cGrey);
        }
        p.setPen(QPen(cInk, 2)); p.setBrush(QColor(190, 196, 205)); p.drawRoundedRect(QRectF(145, 210, 20, 180), 9, 9);
        text(p, QRectF(60, 170, 190, 26), QString("%1 °C").arg(num(T, 1)), 24, cN, true);
        text(p, QRectF(60, 460, 190, 22), L("Sonde Pt100"), 15, cInk, true);
        if (mode == 0) {
            wire(p, {QPointF(155, 210), QPointF(155, 140), QPointF(480, 140), QPointF(480, 200)}, cN);
            wire(p, {QPointF(165, 225), QPointF(620, 225), QPointF(620, 200)}, cS);
            meter(p, QRectF(430, 60, 240, 140), "Ω", num(pt100(T), 2) + " Ω");
            return;
        }
        const double x0 = 330, x1 = 480, x2 = 660, yt = 60, yb = 480, ya = 270;
        wire(p, {QPointF(x0, 230), QPointF(x0, yt), QPointF(x2, yt), QPointF(x2, yb), QPointF(x0, yb), QPointF(x0, 310)});
        wire(p, {QPointF(x1, yt), QPointF(x1, yb)});
        p.setPen(QPen(cInk, 2.5)); p.setBrush(Qt::white); p.drawEllipse(QPointF(x0, ya), 40, 40);
        text(p, QRectF(x0 - 40, ya - 32, 80, 26), "+", 20); text(p, QRectF(x0 - 40, ya + 6, 80, 26), "−", 20);
        text(p, QRectF(x0 - 100, ya + 44, 90, 22), "U = " + num(U, 1) + " V", 15);
        resistor(p, QRectF(x1 - 13, 110, 26, 100), "R1 = 1000 Ω", false);
        resistor(p, QRectF(x2 - 13, 110, 26, 100), "R1 = 1000 Ω");
        resistor(p, QRectF(x1 - 13, 340, 26, 100), "R2 = 100 Ω", false);
        resistor(p, QRectF(x2 - 13, 340, 26, 100), "Rc = " + num(pt100(T), 1) + " Ω");
        wire(p, {QPointF(x2 - 28, 435), QPointF(x2 - 28, 418), QPointF(x2 + 26, 358), QPointF(x2 + 26, 342)}, cN, 2);
        p.setBrush(cInk); p.drawEllipse(QPointF(x1, ya), 5, 5); p.drawEllipse(QPointF(x2, ya), 5, 5);
        text(p, QRectF(x1 - 40, ya - 13, 32, 26), "B", 17, cInk, true); text(p, QRectF(x2 + 6, ya - 30, 24, 26), "A", 17, cInk, true);
        arrow(p, QPointF(x1 + 12, ya), QPointF(x2 - 12, ya), cF, 2.5);
        text(p, QRectF(x1, ya - 34, x2 - x1, 24), "UAB = " + si(uab(), "V", 1), 16, cF, true);
        if (mode == 2) {
            wire(p, {QPointF(x2, ya), QPointF(770, ya)}, cInk, 2);
            p.setPen(QPen(cInk, 2.5)); p.setBrush(QColor(232, 240, 252)); p.drawPolygon(QPolygonF({QPointF(770, 225), QPointF(770, 315), QPointF(850, 270)}));
            text(p, QRectF(770, 255, 62, 30), "×20", 17, cInk, true);
            wire(p, {QPointF(850, ya), QPointF(890, ya), QPointF(890, 200)}, cInk, 2);
        }
        meter(p, QRectF(800, 70, 180, 120), mode == 1 ? "UAB" : L("Ucond"), si(out(), "V", mode == 1 ? 1 : 2));
    }
    void plot(Plot &q) const override
    {
        q.begin(L("Temps (s)"), mode == 0 ? "R (Ω)" : mode == 1 ? "UAB (mV)" : L("Ucond") + " (V)");
        const double k = mode == 1 ? 1000 : 1; QVector<QPointF> v; for (auto &a : tr.pts) v << QPointF(a.x(), a.y() * k);
        q.add(L("Oscilloscope"), cF, v); q.yMin(mode == 0 ? 2 : mode == 1 ? 20 : 0.5); q.xRange(qMax(0.0, t - tr.span), qMax(tr.span, t));
    }
    QVector<Readout> read() const override
    {
        QVector<Readout> r{{"T", num(T, 1) + " °C"}, {"Rc", num(pt100(T), 2) + " Ω"}};
        if (mode) r << Readout{"VA", num(U * pt100(T) / (1000 + pt100(T)), 4) + " V"} << Readout{"VB", num(U / 11, 4) + " V"} << Readout{"UAB", si(uab(), "V", 1)};
        else r << Readout{"VA", "-"} << Readout{"VB", "-"} << Readout{"UAB", "-"};
        return r << Readout{L("Ucond"), mode == 2 ? num(out(), 3) + " V" : QString("-")};
    }
    QString help() const override
    {
        return L("<b>TP1.</b> Relevez R à 0 °C, à l'ambiante et à 35 °C, puis calculez la sensibilité en Ω/°C.<br><br>"
                 "Passez au pont : plongez la sonde dans l'eau glacée puis remettez-la à l'air, et mesurez sur la courbe le temps pour atteindre 95 % de la variation.<br><br>"
                 "<b>Formules</b><br>R(T) ≈ 100·(1 + 0,0039·T)<br>VB = U·R2/(R1+R2)<br>VA = U·Rc/(R1+Rc)<br>UAB = VA − VB");
    }
};

// =================================================================== TP2 : capteur à effet Hall
class HallExp : public Experiment
{
    struct Sensor { const char *name; double vq, s, lo, hi; };   // s en V/T
    static const Sensor &sensor(int i)
    {
        static const Sensor k[] = {{"DRV5053 CA", 1.0, 23, 0.2, 1.8}, {"SS494B", 2.5, 50, 0.2, 4.8}, {"SS495A", 2.5, 31.25, 0.2, 4.8}, {"SS496A", 2.5, 25, 0.2, 4.8}};
        return k[i];
    }
    int kind = 0; bool south = true, vib = false; double d = 1.5, f = 5, t = 0, grab = 0; Trace tr{4};
    static double field(double cm) { return axialMagnet(cm / 100, 1.2, 0.0025, 0.005); }
    double vout(double B) const { const Sensor &s = sensor(kind); return qBound(s.lo, s.vq + s.s * B, s.hi); }
    double dist() const { return vib ? qMax(0.0, d + 0.3 * std::sin(2 * PI * t)) : d; }
    double B() const { return (south ? 1 : -1) * field(dist()); }
public:
    void build(Controls &c) override
    {
        QStringList n; for (int i = 0; i < 4; ++i) n << sensor(i).name;
        c.combo(L("Capteur"), &kind, n);
        c.slider(L("Distance aimant - capteur"), &d, 0, 4, 0.05, "cm", 2);
        c.check(L("Pôle sud vers le capteur"), &south);
        c.check(L("Faire vibrer l'aimant"), &vib);
        c.slider(L("Fréquence du champ (pour le filtre)"), &f, 5, 6000, 5, "Hz", 0);
    }
    void step(double dt) override { t += dt; tr.push(t, vout(B())); }
    void draw(QPainter &p) override
    {
        const double cm = 130, xs = 640, x = xs - dist() * cm, y = 225;
        magnet(p, QRectF(x - 65 * 1.6, y - 32, 104, 64), !south);
        p.setPen(QPen(cInk, 2)); p.setBrush(QColor(50, 54, 62)); p.drawRect(QRectF(xs, y - 40, 26, 80));
        const char *pin[3] = {"+5 V", "0 V", "OUT"}; const QColor pc[3] = {cN, cInk, cF};
        for (int i = 0; i < 3; ++i) {
            const double yy = y - 26 + 26 * i;
            wire(p, {QPointF(xs + 26, yy), QPointF(xs + 90, yy)}, pc[i], 3);
            text(p, QRectF(xs + 96, yy - 11, 60, 22), QString("%1: %2").arg(i + 1).arg(pin[i]), 13, pc[i], true, Qt::AlignLeft | Qt::AlignVCenter);
        }
        text(p, QRectF(xs - 60, y - 112, 150, 24), sensor(kind).name, 17, cInk, true);
        // réglet
        p.setPen(QPen(cInk, 1.5)); p.setBrush(QColor(250, 240, 200)); p.drawRect(QRectF(xs - 4.2 * cm, 300, 4.2 * cm, 40));
        for (int i = 0; i <= 42; ++i) {
            const double xx = xs - i * cm / 10; p.setPen(QPen(cInk, 1)); p.drawLine(QPointF(xx, 300), QPointF(xx, 300 + (i % 10 == 0 ? 16 : i % 5 == 0 ? 11 : 6)));
            if (i % 10 == 0) text(p, QRectF(xx - 15, 317, 30, 18), QString::number(i / 10), 12);
        }
        text(p, QRectF(xs - 4.2 * cm, 344, 4.2 * cm, 20), L("Glissez l'aimant à la souris (cm)"), 14, cGrey);
        if (std::abs(B()) > 2e-4) arrow(p, QPointF(xs - 6, y - 60), QPointF(xs - 6 + (south ? -1 : 1) * qMin(90.0, 25 + std::abs(B()) * 900), y - 60), cB, 4, "B");
        meter(p, QRectF(820, 60, 165, 115), "Vout", num(vout(B()), 3) + " V");
        const double g = 4 / std::hypot(1, f / 1200);
        p.setPen(QPen(cInk, 2)); p.setBrush(QColor(232, 240, 252)); p.drawRoundedRect(QRectF(250, 420, 500, 86), 8, 8);
        text(p, QRectF(250, 424, 500, 26), L("Conditionnement : passe-bas inverseur, gain −4, fc = 1200 Hz"), 15, cInk, true);
        text(p, QRectF(250, 452, 500, 46), L("À %1 Hz : gain = −%2 (une variation de 100 mV donne %3 mV)").arg(num(f, 0), num(g, 2), num(100 * g, 0)), 15);
    }
    bool press(const QPointF &q) override { const double x = 640 - d * 130; if (QRectF(x - 120, 180, 135, 90).contains(q)) { grab = q.x() - x; return true; } return false; }
    void move(const QPointF &q) override { d = qBound(0.0, std::round((640 - q.x() + grab) / 130 * 20) / 20, 4.0); }
    void plot(Plot &q) const override
    {
        if (vib) {
            q.begin(L("Temps (s)"), "Vout (V)"); q.add(L("Oscilloscope"), cF, tr.pts); q.yMin(0.2); q.xRange(qMax(0.0, t - 4), qMax(4.0, t)); return;
        }
        q.begin(L("Distance (cm)"), "Vout (V)");
        QVector<QPointF> a, b; for (int i = 0; i <= 160; ++i) { const double x = i / 40.0; a << QPointF(x, vout(field(x))); b << QPointF(x, vout(-field(x))); }
        q.add(L("Pôle sud"), cS, a); q.add(L("Pôle nord"), cN, b); q.mark({d, vout(B())}, cInk);
    }
    QVector<Readout> read() const override
    {
        const Sensor &s = sensor(kind); const double v = vout(B()); const bool sat = v <= s.lo || v >= s.hi;
        return {{"d", num(dist(), 2) + " cm"}, {L("Pôle"), south ? "S" : "N"}, {"Vout", num(v, 3) + " V"}, {L("B déduite"), (sat ? QString("≥ ") : QString()) + num(std::abs(v - s.vq) / s.s * 1000, 1) + " mT"},
                {L("État"), sat ? L("saturé") : L("linéaire")}};
    }
    QString help() const override
    {
        return L("<b>TP2.</b> Relevez Vout pour 0 ; 0,5 ; 1 ; 1,5 ; 2 et 2,5 cm, dans les deux sens de l'aimant. Que vaut Vout sans champ (aimant loin) ?<br><br>"
                 "Aimant collé : la sortie est <b>saturée</b>, on ne peut plus mesurer B.<br><br>"
                 "<b>Formules</b><br>B = (Vout − VQ)/S<br>DRV5053 CA : S = 23 mV/mT, VQ ≈ 1 V<br>SS490 (fiche Honeywell) : VQ = 2,5 V, S = 50, 31,25 ou 25 mV/mT<br><br>"
                 "<b>Filtre</b> : R2/R1 = 4 et fc = 1/(2π·R2·C).<br><i>Aimant simulé : cylindre de 5 mm × 5 mm, 1,2 T.</i>");
    }
};

// =================================================================== TP3 : loi de Lenz-Faraday
class LenzExp : public Experiment
{
    int load = 0, turns = 1000, nIdx = 2; bool northRight = true, autoMove = true, moveCoil = false; double R = 100, f = 0.6;
    double xm = -0.18, xc = 0, tm = -0.18, tc = 0, v = 0, t = 0, ph = 0, e = 0, i = 0, flux = 0, grab = 0, emax = 0, glowR = 0, glowG = 0, fl = 0; int drag = 0; Trace te{6}, ti{6};
    static constexpr double S = 2000, X0 = 480, Y = 330;
    double phi(double dx) const { return (northRight ? 1 : -1) * coilFlux(dx, 1.2 * 3.2e-5 / MU0, 0.03, 0.10, 0.08, turns); }
    double rb() const { return 0.04 * turns; }
public:
    void build(Controls &c) override
    {
        c.combo(L("Aux bornes de la bobine"), &load, {L("Oscilloscope seul (f.é.m.)"), L("Résistance (courant induit)"), L("2 DEL tête-bêche")}, [this] { clear(); });
        c.combo(L("Nombre de spires"), &nIdx, {"200", "500", "1000", "2000"}, [this] { const int k[] = {200, 500, 1000, 2000}; turns = k[nIdx]; clear(); flux = phi(xm - xc); });
        c.slider(L("Résistance"), &R, 10, 1000, 10, "Ω", 0);
        c.check(L("Pôle nord vers la droite"), &northRight, [this] { flux = phi(xm - xc); clear(); });
        c.check(L("Mouvement automatique"), &autoMove, [this] { tm = xm; tc = xc; });
        c.check(L("Bouger la bobine au lieu de l'aimant"), &moveCoil, [this] { tm = xm; tc = xc; });
        c.slider(L("Rythme des allers-retours"), &f, 0.1, 2, 0.05, "Hz", 2);
        c.button(L("Remettre l'amplitude maximale à zéro"), [this] { emax = 0; });
        flux = phi(xm - xc);
    }
    void clear() { te.clear(); ti.clear(); emax = 0; }
    void step(double dt) override
    {
        const int n = 8; const double h = dt / n;
        for (int k = 0; k < n; ++k) {
            t += h;
            if (autoMove && !drag) {
                ph += 2 * PI * f * h; const double g = -0.18 * std::cos(ph);
                if (moveCoil) { tc = -g * 0.8; tm = 0; } else { tm = g; tc = 0; }
            }
            xm += (tm - xm) * (1 - std::exp(-h / 0.04)); xc += (tc - xc) * (1 - std::exp(-h / 0.04));
            const double np = phi(xm - xc); e = -(np - flux) / h; flux = np;
            if (load == 1) i = e / (R + rb());
            else if (load == 2) { const double vf = e > 0 ? 1.8 : 2.1; i = std::abs(e) > vf ? (std::abs(e) - vf) / (rb() + 20) * (e > 0 ? 1 : -1) : 0; }
            else i = 0;
            emax = qMax(emax, std::abs(e));
            glowR = qMax(i / 0.02, glowR * std::exp(-h / 0.05)); glowG = qMax(-i / 0.02, glowG * std::exp(-h / 0.05));
            te.push(t, e); ti.push(t, i * 1000); fl += i * 25000 * h;
        }
    }
    void draw(QPainter &p) override
    {
        const double cx = X0 + xc * S, mx = X0 + xm * S; const QRectF coil(cx - 100, Y - 85, 200, 170);
        const QPointF a(coil.left() + 17, coil.top()), b(coil.right() - 17, coil.top());
        const QPolygonF w1({a, QPointF(a.x(), 200), QPointF(397, 200), QPointF(397, 130)}), w2({QPointF(563, 130), QPointF(563, 200), QPointF(b.x(), 200), b});
        wire(p, w1); wire(p, w2);
        if (load) { flow(p, w1, fl); flow(p, w2, fl); }
        coilBack(p, coil, 12);
        magnet(p, QRectF(mx - 80, Y - 26, 160, 52), northRight);
        coilFront(p, coil, 12);
        text(p, QRectF(cx - 100, Y + 90, 200, 24), L("Bobine : %1 spires").arg(turns), 15, cInk, true);
        const double rel = std::abs(tm - xm) > std::abs(tc - xc) ? tm - xm : tc - xc, px = std::abs(tm - xm) > std::abs(tc - xc) ? mx : cx;
        if (std::abs(rel) > 0.001) arrow(p, QPointF(px, Y + 140), QPointF(px + qBound(-140.0, rel * 7000, 140.0), Y + 140), cGrey, 5, "v");
        if (load == 0) meter(p, QRectF(390, 20, 180, 110), L("Oscilloscope"), num(e, 2) + " V");
        else if (load == 1) { resistor(p, QRectF(430, 113, 100, 34), num(R, 0) + " Ω"); wire(p, {QPointF(400, 130), QPointF(430, 130)}); wire(p, {QPointF(530, 130), QPointF(560, 130)});
            meter(p, QRectF(620, 20, 170, 105), L("Courant"), num(i * 1000, 1) + " mA"); }
        else {
            wire(p, {QPointF(397, 130), QPointF(397, 30), QPointF(563, 30), QPointF(563, 130)}, cInk, 2.5);
            p.save(); p.translate(480, 30); p.rotate(-90); led(p, {}, QColor(255, 40, 40), glowR, false); p.restore();
            p.save(); p.translate(480, 120); p.rotate(-90); led(p, {}, QColor(40, 220, 80), glowG, true); p.restore();
            p.setPen(QPen(cInk, 2.5)); p.drawLine(397, 120, 466, 120); p.drawLine(494, 120, 563, 120);
        }
        text(p, QRectF(0, 505, W, 24), L("Glissez l'aimant ou la bobine à la souris : plus vite, plus de tension."), 15, cGrey);
    }
    bool press(const QPointF &q) override
    {
        if (QRectF(X0 + xm * S - 85, Y - 32, 170, 64).contains(q)) { drag = 1; grab = q.x() - (X0 + xm * S); tm = xm; tc = xc; }
        else if (QRectF(X0 + xc * S - 100, Y - 90, 200, 180).contains(q)) { drag = 2; grab = q.x() - (X0 + xc * S); tm = xm; tc = xc; }
        if (drag) autoMove = false;
        return drag;
    }
    void move(const QPointF &q) override { (drag == 1 ? tm : tc) = qBound(-0.19, (q.x() - grab - X0) / S, 0.21); }
    void release() override { drag = 0; }
    void plot(Plot &q) const override
    {
        q.begin(L("Temps (s)"), load ? "i (mA)" : "e (V)"); q.add(load ? L("Courant induit") : L("f.é.m. induite"), load ? cI : cF, load ? ti.pts : te.pts);
        q.yMin(load ? 2 : 1); q.xRange(qMax(0.0, t - 6), qMax(6.0, t));
    }
    QVector<Readout> read() const override
    {
        return {{L("Spires"), QString::number(turns)}, {L("Flux total"), si(flux, "Wb", 1)}, {"e", num(e, 2) + " V"}, {L("|e| maximale"), num(emax, 2) + " V"}, {"i", num(i * 1000, 2) + " mA"}};
    }
    QString help() const override
    {
        return L("<b>TP3.</b> Aimant immobile : aucune tension, même au milieu de la bobine. C'est la <b>variation</b> du flux qui compte.<br><br>"
                 "Retournez l'aimant, changez le sens et la vitesse : notez le signe et l'amplitude de e. Bougez ensuite la bobine : le résultat est le même.<br><br>"
                 "Avec les DEL, essayez 200 puis 2000 spires : il faut dépasser environ 2 V pour allumer. L'énergie vient de la main qui déplace l'aimant.<br><br>"
                 "<b>Formules</b><br>e = −dΦ/dt avec Φ = N·B·S<br>i = e/(R + Rbobine)");
    }
};

// =================================================================== TP4-1 : Œrsted
class OerstedExp : public Experiment
{
    double I = 1, r = 1, th = 0, w = 0, ph = 0; bool above = true; static constexpr double Bh = 47e-6;
    double Bw() const { return wireField(I, r / 100); }
    double target() const { return std::atan2((above ? -1 : 1) * Bw(), Bh); }   // positif = vers l'est
public:
    void build(Controls &c) override
    {
        c.slider(L("Courant I"), &I, -1.5, 1.5, 0.05, "A", 2);
        c.slider(L("Distance fil - boussole"), &r, 0.5, 5, 0.1, "cm", 1);
        c.check(L("Fil au-dessus de la boussole"), &above);
        c.button(L("Inverser le courant"), [this] { I = -I; });
    }
    void step(double dt) override
    {
        for (int k = 0; k < 10; ++k) { const double h = dt / 10; w += (60 * std::hypot(1, Bw() / Bh) * std::sin(target() - th) - 4 * w) * h; th += w * h; }
        ph += I * 90 * dt;
    }
    void draw(QPainter &p) override
    {
        const QPointF c(420, 275); const QPolygonF loop({QPointF(420, 500), QPointF(420, 40), QPointF(700, 40), QPointF(700, 215)}), back({QPointF(700, 325), QPointF(700, 500), QPointF(420, 500)});
        auto drawWire = [&] { wire(p, loop, cCu.darker(120), 9); wire(p, loop, cCu.lighter(120), 4); flow(p, loop, ph); };
        wire(p, back, cCu.darker(120), 9); wire(p, back, cCu.lighter(120), 4); flow(p, back, ph);
        if (!above) drawWire();
        p.setOpacity(above ? 1 : 0.86);
        compass(p, c, 130, QPointF(std::sin(th), -std::cos(th)));
        p.setOpacity(1);
        const char *card[] = {QT_TRANSLATE_NOOP("Em", "N"), QT_TRANSLATE_NOOP("Em", "E"), QT_TRANSLATE_NOOP("Em", "S"), QT_TRANSLATE_NOOP("Em", "O")};
        for (int i = 0; i < 4; ++i) { const QPointF u(std::sin(i * PI / 2), -std::cos(i * PI / 2)); text(p, QRectF(c + u * 152 - QPointF(26, 14) + QPointF(i % 2 ? 0 : 24, 0), QSizeF(52, 28)), L(card[i]), 20, cInk, true); }
        if (above) { p.setOpacity(0.75); drawWire(); p.setOpacity(1); }
        p.setPen(QPen(cInk, 3)); p.setBrush(Qt::white); p.drawEllipse(QPointF(700, 270), 55, 55); p.drawLine(700, 215, 700, 325);
        text(p, QRectF(765, 255, 160, 30), "I = " + num(I, 2) + " A", 20, cI, true, Qt::AlignLeft | Qt::AlignVCenter);
        if (std::abs(I) > 0.01) arrow(p, QPointF(455, I > 0 ? 470 : 420), QPointF(455, I > 0 ? 420 : 470), cI, 5, "I");
        // composition des champs
        const QPointF o(125, 330); const double k = 110 / Bh, bx = std::tan(target()) * Bh * k;
        text(p, QRectF(20, 120, 230, 24), L("Composition des champs"), 15, cInk, true);
        const double z = qMin(1.0, 100 / qMax(1.0, std::abs(bx)));
        arrow(p, o, o + QPointF(0, -110 * z), cGrey, 4); arrow(p, o, o + QPointF(bx * z, 0), cB, 4); arrow(p, o, o + QPointF(bx * z, -110 * z), cN, 4);
        text(p, QRectF(20, 350, 230, 22), L("gris : Terre, vert : fil, rouge : total"), 13, cGrey);
    }
    void plot(Plot &q) const override
    {
        q.begin(L("Courant (A)"), L("Déviation (°)")); QVector<QPointF> v;
        for (int i = -60; i <= 60; ++i) v << QPointF(i * 0.025, std::atan2((above ? -1 : 1) * wireField(i * 0.025, r / 100), Bh) * 180 / PI);
        q.add(L("Déviation vers l'est (+) ou l'ouest (−)"), cN, v); q.mark({I, target() * 180 / PI}, cInk); q.yRange(-90, 90);
    }
    QVector<Readout> read() const override
    {
        return {{"I", num(I, 2) + " A"}, {"r", num(r, 1) + " cm"}, {L("Champ du fil"), si(std::abs(Bw()), "T", 1)}, {L("Champ terrestre"), "47 µT"}, {L("Déviation"), num(std::abs(th) * 180 / PI, 1) + "° " + (th > 0.005 ? L("est") : th < -0.005 ? L("ouest") : QString())}};
    }
    QString help() const override
    {
        return L("<b>TP4, expérience 1.</b> Le fil est aligné sur l'axe nord-sud. Sans courant, l'aiguille suit la Terre (47 µT, valeur du TP).<br><br>"
                 "Appliquez 1 A, puis de 0,5 à 1,5 A, et inversez le sens. Passez le fil sous la boussole : la déviation s'inverse.<br><br>"
                 "<b>Formules</b><br>Bfil = µ0·I/(2π·r)<br>tan α = Bfil/BTerre");
    }
};

// =================================================================== TP4-2 : spire suspendue
class LoopExp : public Experiment
{
    double I = 1, n = 5, d = 5, th = 0, w = 0, ph = 0; bool northRight = true;
    static constexpr double len = 0.25, R = 0.02, mass = 0.003;
    // flux de l'aimant (rayon 1 cm, longueur 4 cm, 1,2 T) à travers une spire, puis F = N·I·dPhi/dz
    static double phi(double z) { return coilFlux(z + 0.02, 1.2 * PI * 1e-4 * 0.04 / MU0, R, 1e-6, 0.04, 1); }
    double dphi(double z) const { const double h = 1e-4; return (phi(z + h) - phi(z - h)) / (2 * h); }
    double pos() const { return d / 100 + len * std::sin(th); }
    double force() const { return (northRight ? 1 : -1) * n * I * dphi(pos()); }   // > 0 : repousse
public:
    void build(Controls &c) override
    {
        c.slider(L("Courant I"), &I, -3, 3, 0.1, "A", 1);
        c.slider(L("Nombre de spires"), &n, 1, 10, 1, "", 0);
        c.slider(L("Distance aimant - spire"), &d, 3, 10, 0.5, "cm", 1);
        c.check(L("Pôle nord vers la spire"), &northRight);
        c.button(L("Inverser le courant"), [this] { I = -I; });
    }
    void step(double dt) override
    {
        for (int k = 0; k < 20; ++k) {
            const double h = dt / 20; w += (-G / len * std::sin(th) + force() / (mass * len) - 1.6 * w) * h; th += w * h;
            if (pos() < 0.004) { th = std::asin((0.004 - d / 100) / len); w = 0; }
        }
        ph += I * 60 * dt;
    }
    void draw(QPainter &p) override
    {
        const double face = 420, S = 4200, x = face + pos() * S * 0.8, x0 = face + d / 100 * S * 0.8, y = 360;
        magnet(p, QRectF(face - 220, y - 48, 220, 96), northRight);
        p.setPen(QPen(cGrey, 1.5, Qt::DashLine)); p.drawLine(QPointF(x0, 90), QPointF(x0, y));
        const QPolygonF up({QPointF(x0 - 14, 90), QPointF(x0 - 14, 50), QPointF(x0 - 120, 50)}), dn({QPointF(x0 + 120, 50), QPointF(x0 + 14, 50), QPointF(x0 + 14, 90)});
        wire(p, up); wire(p, dn);
        p.setPen(QPen(cCu.darker(140), 5)); p.setBrush(Qt::NoBrush); const QRectF e(x - 24, y - 84, 48, 168);
        p.drawArc(e, 90 * 16, 180 * 16);
        wire(p, {QPointF(x0 - 14, 90), QPointF(x - 10, y - 76)}, cCu.darker(110), 3); wire(p, {QPointF(x0 + 14, 90), QPointF(x + 10, y - 76)}, cCu.darker(110), 3);
        p.setPen(QPen(cCu.lighter(115), 7)); p.drawArc(e, -90 * 16, 180 * 16);
        // champ de l'aimant et moment de la spire (vers la droite si le courant I est positif)
        arrow(p, QPointF(northRight ? face + 5 : face + 65, y + 70), QPointF(northRight ? face + 65 : face + 5, y + 70), cB, 4, "B");
        if (std::abs(I) > 0.05) {
            arrow(p, QPointF(x, y), QPointF(x + (I > 0 ? 75 : -75), y), cF, 4, L("m"));
            arrow(p, QPointF(x + 24, y - (I > 0 ? 25 : -25)), QPointF(x + 24, y + (I > 0 ? 25 : -25)), cI, 5);   // main droite
        }
        if (std::abs(force()) > 5e-5) arrow(p, QPointF(x, y + 110), QPointF(x + (force() > 0 ? 1 : -1) * qMin(130.0, 20 + std::abs(force()) * 9000), y + 110), cN, 5, "F");
        meter(p, QRectF(60, 40, 180, 110), L("Source de courant"), num(I, 1) + " A");
        text(p, QRectF(0, 500, W, 26), std::abs(force()) < 5e-5 ? L("Pas de force") : force() > 0 ? L("La spire est repoussée") : L("La spire est attirée"), 20, cN, true);
    }
    bool hasPlot() const override { return false; }
    QVector<Readout> read() const override
    {
        return {{"I", num(I, 1) + " A"}, {L("Pôle face à la spire"), northRight ? "N" : "S"}, {"F", si(std::abs(force()), "N", 2)}, {L("Déviation"), num(th * 180 / PI, 1) + "°"},
                {L("Face de la spire côté aimant"), std::abs(I) < 0.05 ? QString("-") : I > 0 ? "S" : "N"}};
    }
    QString help() const override
    {
        return L("<b>TP4, expérience 2.</b> Parcourue par un courant, la spire se comporte comme un petit aimant avec une face nord et une face sud.<br><br>"
                 "Notez si elle est attirée ou repoussée dans les 4 cas (sens du courant × sens de l'aimant), et déduisez-en le sens du champ de la spire avec la règle de la main droite.<br><br>"
                 "<b>Formules</b><br>Moment magnétique : m = N·I·S<br>F = m·dB/dx : il faut un champ non uniforme.");
    }
};

// =================================================================== TP4-3 : deux bobines concentriques
class CoilsExp : public Experiment
{
    int shape = 0; double f = 1000, amp = 5, n1 = 500, n2 = 500, R = 100, ph = 0;
    static constexpr double len = 0.20, r1 = 0.02, r2 = 0.015; static constexpr int K = 2400;
    mutable QVector<QPointF> v1, e2; mutable double pk = 0, slope = 0;
    double M() const { return MU0 * n1 * n2 * PI * r2 * r2 / len; }
    double wave(double x) const { x -= std::floor(x); return shape == 0 ? (x < 0.25 ? 4 * x : x < 0.75 ? 2 - 4 * x : 4 * x - 4) : shape == 1 ? std::sin(2 * PI * x) : (x < 0.5 ? 1 : -1); }
    void calc() const
    {
        const double Lp = MU0 * n1 * n1 * PI * r1 * r1 / len, T = 1 / f, h = T / K, a = std::exp(-h * R / Lp); double i = 0;
        v1.clear(); e2.clear(); pk = 0; slope = 0;
        for (int k = 0; k < 5 * K; ++k) {
            const double u = amp * wave(double(k) / K), ni = u / R + (i - u / R) * a, di = (ni - i) / h; i = ni;
            if (k >= 3 * K) { pk = qMax(pk, std::abs(M() * di)); slope = qMax(slope, std::abs(di * R));
                if (k % 4 == 0) { v1 << QPointF((k - 3 * K) * h * 1000, i * R); e2 << QPointF((k - 3 * K) * h * 1000, -M() * di * 1000); } }
        }
    }
public:
    void build(Controls &c) override
    {
        auto u = [this] { calc(); };
        c.combo(L("Signal du GBF"), &shape, {L("Triangle"), L("Sinus"), L("Carré")}, u);
        c.slider(L("Fréquence"), &f, 100, 3000, 50, "Hz", 0, u); c.slider(L("Amplitude"), &amp, 1, 10, 0.5, "V", 1, u);
        c.slider(L("Spires inducteur N1"), &n1, 100, 1000, 50, "", 0, u); c.slider(L("Spires induit N2"), &n2, 100, 1000, 50, "", 0, u);
        c.slider(L("Résistance R"), &R, 20, 500, 10, "Ω", 0, u); calc();
    }
    void step(double dt) override { ph += dt * 0.35; }
    void draw(QPainter &p) override
    {
        const QRectF o(300, 200, 420, 260), in(330, 255, 360, 150);
        const double k = ph - std::floor(ph); const int id = int(k * (v1.size() / 2)); const double i = v1.isEmpty() ? 0 : v1[id].y() / amp, e = e2.isEmpty() || pk <= 0 ? 0 : e2[id].y() / 1000 / pk;
        wire(p, {QPointF(150, 230), QPointF(150, 130), QPointF(317, 130), QPointF(317, 200)});
        wire(p, {QPointF(150, 310), QPointF(150, 370), QPointF(60, 370), QPointF(60, 60), QPointF(400, 60), QPointF(400, 120), QPointF(460, 120)});
        wire(p, {QPointF(703, 200), QPointF(703, 120), QPointF(560, 120)});
        resistor(p, QRectF(460, 104, 100, 32), "R = " + num(R, 0) + " Ω");
        p.setPen(QPen(cInk, 3)); p.setBrush(QColor(225, 230, 238)); p.drawEllipse(QPointF(150, 270), 42, 42); text(p, QRectF(108, 250, 84, 40), L("GBF"), 18, cInk, true);
        coilBack(p, o, 15, QColor(90, 96, 108)); coilBack(p, in, 15, cN);
        if (std::abs(i) > 0.05) for (int j = -1; j <= 1; ++j) arrow(p, QPointF(510 - 130 * i, 330 + 40 * j), QPointF(510 + 130 * i, 330 + 40 * j), cB, 5 * std::abs(i) + 1.5);
        coilFront(p, in, 15, cN); coilFront(p, o, 15, QColor(90, 96, 108));
        wire(p, {QPointF(690, 330), QPointF(860, 330), QPointF(860, 230)}, cN);
        meter(p, QRectF(780, 120, 180, 110), "e2", num(e * pk * 1000, 0) + " mV"); meter(p, QRectF(780, 380, 180, 110), "VR", num(i * amp, 2) + " V");
        text(p, QRectF(300, 470, 420, 24), L("gris : inducteur (N1), rouge : induit (N2), vert : B"), 14, cGrey);
        text(p, QRectF(300, 494, 420, 24), L("Animation ralentie"), 13, cGrey);
    }
    void plot(Plot &q) const override
    {
        q.begin(L("Temps (ms)"), L("e2 (mV)  -  VR mis à l'échelle")); QVector<QPointF> s; const double k = pk * 1000 / amp;
        for (auto &a : v1) s << QPointF(a.x(), a.y() * k);
        q.add("VR", QColor(90, 96, 108), s); q.add("e2", cN, e2); const double x = (ph - std::floor(ph)) / f * 1000; if (!e2.isEmpty()) q.vline(x, "");
    }
    QVector<Readout> read() const override
    {
        return {{"f", num(f, 0) + " Hz"}, {L("dVR/dt maximale"), si(slope, "V/s", 2)}, {L("e2 (½ crête à crête)"), si(pk, "V", 1)}, {"N1", num(n1, 0)}, {"N2", num(n2, 0)}, {"R", num(R, 0) + " Ω"}};
    }
    QString help() const override
    {
        return L("<b>TP4, expérience 3.</b> Un triangle donne un carré, un sinus donne un cosinus : les deux bobines réalisent une <b>dérivation</b>, avec un signe −.<br><br>"
                 "Avec un carré, e2 est une suite de pics très brefs aux changements.<br><br>"
                 "<b>Formules</b><br>B1 = µ0·N1·i/l1 et i = VR/R<br>e2 = −µ0·N1·N2·S2/(l1·R)·dVR/dt<br><br>"
                 "Données : l1 = 20 cm, rayon de l'induit = 1,5 cm. Calculez e2 théorique et comparez au relevé.");
    }
};

// =================================================================== TP5-1 : rails de Laplace
class RailsExp : public Experiment
{
    double I = 1, B = 0.1, x = 0.10, v = 0, ph = 0; bool northUp = true, on = false; Trace tr{6}; double t = 0;
    static constexpr double gap = 0.06, m = 0.008, mu = 0.02, xmax = 0.24;
    double F() const { return on ? (northUp ? 1 : -1) * I * gap * B : 0; }
    static QPointF P(double x, double y, double z = 0) { return QPointF(150 + 2700 * x + 1500 * y, 400 - 1900 * y - 1500 * z); }
public:
    void build(Controls &c) override
    {
        c.check(L("Fermer le circuit"), &on); c.slider(L("Courant I"), &I, -5, 5, 0.1, "A", 1); c.slider(L("Champ de l'aimant B"), &B, 0.02, 0.5, 0.01, "T", 2);
        c.check(L("Pôle nord vers le haut"), &northUp); c.button(L("Inverser le courant"), [this] { I = -I; });
        c.button(L("Remettre la barre au milieu"), [this] { x = 0.12; v = 0; });
    }
    void step(double dt) override
    {
        for (int k = 0; k < 10; ++k) {
            const double h = dt / 10, f = F(), fr = mu * m * G;
            if (std::abs(v) < 1e-4 && std::abs(f) <= fr) v = 0;
            else { const double s = std::abs(v) > 1e-4 ? (v > 0 ? 1 : -1) : (f > 0 ? 1 : -1), nv = v + (f - s * fr) / m * h; v = (v * nv < 0 && std::abs(f) <= fr) ? 0 : nv; }
            x += v * h; if (x < 0.01) { x = 0.01; v = 0; } if (x > xmax) { x = xmax; v = 0; }
        }
        t += dt; tr.push(t, x * 100); if (on) ph += I * 40 * dt;
    }
    void draw(QPainter &p) override
    {
        // aimant : plaque sous les rails
        const QColor top = northUp ? cN : cS, bot = northUp ? cS : cN; const double x0 = 0.0, x1 = 0.25, y0 = -0.012, y1 = 0.072;
        auto quad = [&](double za, double zb, const QColor &c) {
            p.setPen(QPen(c.darker(150), 1.5)); p.setBrush(c.darker(115)); p.drawPolygon(QPolygonF({P(x0, y0, za), P(x1, y0, za), P(x1, y0, zb), P(x0, y0, zb)}));
            p.setBrush(c.darker(135)); p.drawPolygon(QPolygonF({P(x1, y0, za), P(x1, y1, za), P(x1, y1, zb), P(x1, y0, zb)}));
        };
        quad(-0.055, -0.035, bot); quad(-0.035, -0.015, top);
        p.setBrush(top.lighter(125)); p.setPen(QPen(top.darker(150), 1.5)); p.drawPolygon(QPolygonF({P(x0, y0, -0.015), P(x1, y0, -0.015), P(x1, y1, -0.015), P(x0, y1, -0.015)}));
        text(p, QRectF(P(0.125, y0, -0.025) - QPointF(20, 14), QSizeF(40, 28)), northUp ? "N" : "S", 20, Qt::white, true);
        text(p, QRectF(P(0.125, y0, -0.045) - QPointF(20, 14), QSizeF(40, 28)), northUp ? "S" : "N", 20, Qt::white, true);
        for (int i = 0; i < 4; ++i) { const QPointF a = P(0.03 + 0.06 * i, 0.03, -0.015), b = a - QPointF(0, 75); arrow(p, northUp ? a : b, northUp ? b : a, cB, 3, i == 3 ? "B" : ""); }
        // circuit : source, rail arrière, barre, rail avant
        for (double y : {gap, 0.0}) { wire(p, {P(-0.02, y), P(0.255, y)}, QColor(110, 116, 128), 9); wire(p, {P(-0.02, y), P(0.255, y)}, QColor(205, 210, 218), 4); }
        const QPolygonF c1({QPointF(740, 110), QPointF(930, 110), QPointF(930, P(0.255, 0).y()), P(0.255, 0)}), c2({P(0.255, gap), QPointF(P(0.255, gap).x() + 20, P(0.255, gap).y()), QPointF(P(0.255, gap).x() + 20, 170), QPointF(560, 170), QPointF(560, 110), QPointF(on ? 640 : 610, on ? 110 : 85)});
        wire(p, c1, cN); wire(p, c2, cInk);
        const QPointF a = P(x, -0.008, 0.004), b = P(x, gap + 0.008, 0.004);
        wire(p, {a, b}, QColor(130, 85, 30), 17); wire(p, {a, b}, QColor(225, 170, 90), 9);
        if (on) { QPolygonF path = c1; path << P(x, 0) << P(x, gap) << P(0.255, gap); flow(p, path, ph); flow(p, c2, ph); }
        if (std::abs(F()) > 1e-5) { const QPointF mpt = (a + b) / 2; arrow(p, mpt, mpt + QPointF((F() > 0 ? 1 : -1) * qMin(170.0, 35 + std::abs(F()) * 4000), 0), cF, 7, "F"); }
        meter(p, QRectF(620, 45, 170, 110), L("Source de courant"), num(on ? I : 0, 1) + " A");
        text(p, QRectF(0, 505, W, 24), on ? (std::abs(F()) <= mu * m * G && std::abs(v) < 1e-4 ? L("Force trop faible pour vaincre les frottements") : L("La force de Laplace pousse la barre")) : L("Fermez le circuit pour faire passer le courant"), 16, cGrey);
    }
    void plot(Plot &q) const override { q.begin(L("Temps (s)"), L("Position de la barre (cm)")); q.add("", cF, tr.pts); q.yRange(0, 25); q.xRange(qMax(0.0, t - 6), qMax(6.0, t)); }
    QVector<Readout> read() const override
    {
        return {{"I", num(on ? I : 0, 1) + " A"}, {"B", num(B, 2) + " T " + (northUp ? "↑" : "↓")}, {"F", si(std::abs(F()), "N", 2)}, {L("Sens"), std::abs(F()) < 1e-6 ? QString("-") : F() > 0 ? L("vers la droite") : L("vers la gauche")}, {"v", num(v, 2) + " m/s"}};
    }
    QString help() const override
    {
        return L("<b>TP5, expérience 1.</b> Essayez les 4 cas : deux sens du courant, deux sens de l'aimant. Inverser les deux à la fois ne change pas la force.<br><br>"
                 "<b>Main droite</b> : pouce = I, index = B, majeur = F.<br><br>"
                 "<b>Formules</b><br>dF = I·dl ∧ B, donc ici F = I·l·B<br>Données : écart entre les rails l = 6 cm, barre de 8 g.");
    }
};

// =================================================================== TP5-2 : aimant dans un tube
class TubeExp : public Experiment
{
    int mag = 1, tube = 0, mat = 0; bool run = false; double z = 0, v = 0, t = 0, zf = 0, dur = -1, durF = -1; QVector<QPointF> a, b;
    double len() const { return tube ? 1.345 : 1.035; }
    double mass() const { return mag ? 1.26e-3 : 0.95e-3; }
    double alpha() const
    {
        const double s[] = {5.96e7, 3.5e7, 0}, vol = mass() / 7500, m = 1.2 * vol / MU0;
        return tubeBrake(m, s[mat], 0.001, tube ? 0.007 : 0.005);
    }
    void reset() { run = false; z = v = t = zf = 0; dur = durF = -1; a.clear(); b.clear(); }
public:
    void build(Controls &c) override
    {
        auto r = [this] { reset(); };
        c.combo(L("Aimant"), &mag, {L("Cube (0,95 g)"), L("Cylindre (1,26 g)")}, r); c.combo(L("Tube"), &tube, {L("Étroit (1,035 m)"), L("Large (1,345 m)")}, r);
        c.combo(L("Matière du tube"), &mat, {L("Cuivre"), L("Aluminium"), L("Plastique (isolant)")}, r);
        c.button(L("Lâcher l'aimant"), [this] { reset(); run = true; }); c.button(L("Remettre en haut"), r);
    }
    void step(double dt) override
    {
        if (!run) return;
        const double al = alpha(), m = mass(), h = dt / 20;
        for (int k = 0; k < 20; ++k) {
            t += h;
            if (dur < 0) { const double vl = al > 0 ? m * G / al : 0; v = al > 0 ? vl + (v - vl) * std::exp(-al * h / m) : v + G * h; z += v * h; if (z >= len()) { z = len(); dur = t; } }
            if (durF < 0) { zf = G * t * t / 2; if (zf >= len()) { zf = len(); durF = t; } }
        }
        if (a.isEmpty() || t - a.last().x() > 0.01) { a << QPointF(t, z * 100); b << QPointF(t, zf * 100); }
        if (dur >= 0 && durF >= 0) run = false;
    }
    void draw(QPainter &p) override
    {
        const double k = 400 / 1.345, top = 70, h = len() * k, w = tube ? 74 : 56, x = 330, y = top + z * k;
        const QColor c = mat == 0 ? QColor(205, 120, 60) : mat == 1 ? QColor(180, 186, 196) : QColor(200, 225, 240);
        QLinearGradient g(x - w / 2 - 9, 0, x + w / 2 + 9, 0); g.setColorAt(0, c.darker(130)); g.setColorAt(0.4, c.lighter(125)); g.setColorAt(1, c.darker(140));
        p.setPen(QPen(c.darker(170), 1.5)); p.setBrush(g); p.drawRect(QRectF(x - w / 2 - 9, top, w + 18, h)); p.setBrush(QColor(250, 246, 240)); p.drawRect(QRectF(x - w / 2, top, w, h));
        if (run && dur < 0 && mat != 2 && v > 0.01)                // boucles de courant de Foucault, de sens opposés
            for (int s : {-1, 1}) for (int j = 0; j < 3; ++j) {
                const double yy = y + s * (28 + 13 * j); if (yy < top + 4 || yy > top + h - 4) continue;
                p.setPen(QPen(s < 0 ? cI : cF, 4 - j)); p.setBrush(Qt::NoBrush); p.drawEllipse(QPointF(x, yy), w / 2 + 5, 7);
                arrow(p, QPointF(x + s * 10, yy + 7), QPointF(x - s * 10, yy + 7), s < 0 ? cI : cF, 3);
            }
        const double mw = mag ? 22 : 30, mh = mag ? 40 : 30; magnetV(p, QRectF(x - mw / 2, qMin(y, top + h) - mh / 2, mw, mh), true);
        // chute libre, à côté
        p.setPen(QPen(cGrey, 1.5, Qt::DashLine)); p.drawLine(QPointF(500, top), QPointF(500, top + h)); p.setPen(QPen(cInk, 1.5)); p.setBrush(cGrey); p.drawEllipse(QPointF(500, top + zf * k), 13, 13);
        text(p, QRectF(420, 30, 160, 24), L("Chute libre"), 15, cGrey, true); text(p, QRectF(230, 30, 200, 24), L("Dans le tube"), 15, cInk, true);
        p.setPen(QPen(cInk, 1.5)); p.drawLine(QPointF(210, top), QPointF(210, top + h)); for (double u = 0; u <= len() + 1e-9; u += 0.1) { p.drawLine(QPointF(203, top + u * k), QPointF(217, top + u * k)); text(p, QRectF(130, top + u * k - 9, 66, 18), num(u, 1) + " m", 12, cGrey, false, Qt::AlignRight | Qt::AlignVCenter); }
        if (run && dur < 0) { const double fm = alpha() * v / (mass() * G); arrow(p, QPointF(x + 75, y), QPointF(x + 75, y + 60), cInk, 4, "P"); if (fm > 0.02) arrow(p, QPointF(x + 100, y), QPointF(x + 100, y - 60 * fm), cN, 4, "F"); }
        // chronomètre
        const QPointF o(780, 220); p.setPen(QPen(cInk, 5)); p.setBrush(Qt::white); p.drawEllipse(o, 110, 110); p.drawLine(o - QPointF(0, 110), o - QPointF(0, 130));
        p.setPen(QPen(cInk, 2)); for (int i = 0; i < 12; ++i) { const QPointF u(std::cos(i * PI / 6), std::sin(i * PI / 6)); p.drawLine(o + u * 95, o + u * 105); }
        const double tt = dur >= 0 ? dur : t, an = tt / 60 * 2 * PI; p.setPen(QPen(cN, 3)); p.drawLine(o, o + QPointF(std::sin(an), -std::cos(an)) * 88); text(p, QRectF(690, 240, 180, 44), num(tt, 2) + " s", 30, cInk, true);
        text(p, QRectF(630, 360, 300, 26), L("Chute libre : %1").arg(durF < 0 ? QString("…") : num(durF, 2) + " s"), 17, cGrey);
    }
    void plot(Plot &q) const override
    {
        q.begin(L("Temps (s)"), L("Distance parcourue (cm)")); if (a.size() < 2) { q.message(L("Lâchez l'aimant pour tracer sa chute")); return; }
        q.add(L("Chute libre"), cGrey, b); q.add(L("Dans le tube"), cN, a); q.yRange(0, 140);
    }
    QVector<Readout> read() const override
    {
        return {{L("Aimant"), mag ? L("cylindre") : L("cube")}, {L("Longueur"), num(len(), 3) + " m"}, {L("Durée dans le tube"), dur < 0 ? QString("-") : num(dur, 2) + " s"}, {L("Durée en chute libre"), durF < 0 ? QString("-") : num(durF, 2) + " s"}};
    }
    QString help() const override
    {
        return L("<b>TP5, expérience 2.</b> Relevez la durée dans les 4 cas (2 aimants × 2 tubes). Essayez aussi le tube en plastique : sans courant induit, pas de freinage.<br><br>"
                 "L'aimant qui tombe fait varier le flux dans le tube : des <b>courants de Foucault</b> apparaissent et s'opposent à la chute (loi de Lenz).<br><br>"
                 "<b>Formules</b><br>Chute libre : t = √(2·h/g)<br>Vitesse limite : m·g = α·v, donc α = m·g·t/h<br><br>"
                 "<i>Le TP ne donne ni le diamètre ni l'épaisseur des tubes : on prend 10 et 14 mm intérieurs et 1 mm d'épaisseur. Vos durées réelles peuvent différer.</i>");
    }
};

void addTpExperiments(std::vector<Entry> &v)
{
    const char *g = QT_TRANSLATE_NOOP("Em", "TP de physique appliquée");
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "TP1 - Sonde Pt100 et pont de Wheatstone"), mk<Pt100Exp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "TP2 - Capteur à effet Hall"), mk<HallExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "TP3 - Loi de Lenz-Faraday"), mk<LenzExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "TP4 - Expérience d'Œrsted"), mk<OerstedExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "TP4 - Spire suspendue et aimant"), mk<LoopExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "TP4 - Deux bobines concentriques"), mk<CoilsExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "TP5 - Rails de Laplace"), mk<RailsExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "TP5 - Aimant dans un tube"), mk<TubeExp>()});
}

} // namespace em
