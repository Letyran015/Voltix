// Laboratoire d'électromagnétisme : moteurs et haut-parleur.
#include "emlab_core.h"

namespace em {

static QPointF polar(const QPointF &c, double r, double a) { return c + QPointF(std::cos(a), -std::sin(a)) * r; }   // angle dans le sens direct
static double wrap(double a) { a = std::fmod(a + PI, 2 * PI); return a < 0 ? a + PI : a - PI; }
static double turn(double a) { a = std::fmod(a, 2 * PI); return a < 0 ? a + 2 * PI : a; }

// =================================================================== moteur à courant continu
class DcMotorExp : public Experiment
{
    double U = 9, load = 0, th = 0.4, w = 0, i = 0, ph = 0; int loops = 0; bool radial = false, comm = true, force = true, cur = true;
    static constexpr double k = 1, Ra = 2, J = 0.25;           // gros moteur lent, pour que l'œil suive
    int n() const { return loops == 0 ? 1 : loops == 1 ? 2 : 6; }
    double g(double a) const { const double c = std::cos(a); return radial ? std::tanh(c * 6) : c; }
    double shape(double a) const { if (!comm) return g(a); double s = 0; for (int j = 0; j < n(); ++j) s += std::abs(g(a + j * PI / n())); return s / n(); }
    bool dead() const { return comm && n() == 1 && std::abs(std::cos(th)) < 0.04; }
public:
    void build(Controls &c) override
    {
        c.slider(L("Tension U"), &U, -12, 12, 0.5, "V", 1); c.slider(L("Couple de charge"), &load, 0, 5, 0.1, "N·m", 1);
        c.combo(L("Cadres sur le rotor"), &loops, {L("1 cadre"), L("2 cadres"), L("6 cadres")});
        c.check(L("Collecteur et balais"), &comm, [this] { if (!comm) loops = 0; }); c.check(L("Champ radial"), &radial); c.check(L("Montrer le courant"), &cur); c.check(L("Montrer les forces"), &force);
        c.button(L("Lancer à la main"), [this] { w += U < 0 ? -2 : 2; });
    }
    void step(double dt) override
    {
        if (!comm) loops = 0;
        for (int q = 0; q < 10; ++q) {
            const double h = dt / 10, s = shape(th); i = dead() ? 0 : (U - k * s * w) / Ra;
            const double T = k * s * i, fr = load + 0.05; double nw;
            if (std::abs(w) < 1e-3) nw = std::abs(T) <= fr ? 0 : w + (T - (T > 0 ? fr : -fr)) / J * h;
            else { nw = w + (T - (w > 0 ? fr : -fr) - 0.02 * w) / J * h; if (nw * w < 0) nw = 0; }
            w = nw; th += w * h;
        }
        ph += i * 30 * dt;
    }
    void draw(QPainter &p) override
    {
        const QPointF c(430, 230);
        for (int s : {-1, 1}) {                                // pièces polaires
            QPainterPath b; const double x = c.x() + s * 290; b.moveTo(x, c.y() - 130); b.lineTo(c.x() + s * 110, c.y() - 130); b.arcTo(QRectF(c.x() - 170, c.y() - 170, 340, 340), s > 0 ? 50 : 130, s > 0 ? -100 : 100); b.lineTo(x, c.y() + 130); b.closeSubpath();
            const QColor q = s < 0 ? cN : cS; p.setPen(QPen(q.darker(160), 2)); p.setBrush(q); p.drawPath(b); text(p, QRectF(c.x() + s * 230 - 30, c.y() - 30, 60, 60), s < 0 ? "N" : "S", 44, Qt::white, true);
        }
        const QColor lb(150, 200, 172); if (radial) { p.setPen(QPen(cGrey, 2)); p.setBrush(QColor(224, 228, 234)); p.drawEllipse(c, 95, 95); }
        for (int j = -2; j <= 2; ++j) { if (radial) { const double a = j * 0.34; arrow(p, polar(c, 160, PI - a), polar(c, 128, PI - a), lb, 3); arrow(p, polar(c, 128, a), polar(c, 160, a), lb, 3); } else arrow(p, c + QPointF(-158 + std::abs(j) * 14, j * 45), c + QPointF(158 - std::abs(j) * 14, j * 45), lb, 2.5); }
        text(p, QRectF(c.x() - 150, c.y() - 160, 30, 24), "B", 18, cB, true);
        for (int j = 0; j < n(); ++j) {
            const double a = th + j * PI / n(); const QPointF A = polar(c, 112, a), Bp = polar(c, 112, a + PI); wire(p, {A, Bp}, cCu.darker(130), n() == 6 ? 5 : 9); wire(p, {A, Bp}, cCu.lighter(120), n() == 6 ? 2 : 4);
            // conducteur de droite : courant vers l'observateur si U > 0 (rôle du collecteur)
            const double dA = (comm ? (std::cos(a) >= 0 ? 1 : -1) : 1) * (i > 0 ? 1 : i < 0 ? -1 : 0); const double m = std::abs(g(a));
            for (int e = 0; e < 2; ++e) {
                const QPointF o = e ? Bp : A; const double d = e ? -dA : dA;
                if (cur && std::abs(i) > 0.03) inOut(p, o, 13, d > 0, cI); else { p.setPen(QPen(cInk, 2)); p.setBrush(cCu); p.drawEllipse(o, 12, 12); }
                if (force && std::abs(i) > 0.03) {              // F = I·l ∧ B
                    const double f = qMin(95.0, 26 * std::abs(i) + 12) * (radial ? (m > 0.3 ? 1 : 0) : 1); const QPointF dir = radial ? polar({}, 1, a + (e ? PI : 0) + PI / 2) * (std::cos(a + (e ? PI : 0)) >= 0 ? 1 : -1) : QPointF(0, -1);
                    if (f > 1) arrow(p, o + dir * (14 * d), o + dir * (d * (14 + f)), cF, 4);
                }
            }
        }
        if (std::abs(w) > 0.05) { p.setPen(QPen(cInk, 3)); p.setBrush(Qt::NoBrush); p.drawArc(QRectF(c.x() - 30, c.y() - 30, 60, 60), 30 * 16, 120 * 16); const double a = w > 0 ? 150 * PI / 180 : 30 * PI / 180; const QPointF e = polar(c, 30, a), d = polar({}, 1, a + (w > 0 ? PI / 2 : -PI / 2)); arrow(p, e - d * 4, e + d * 13, cInk, 3); }
        // collecteur, dessiné à part sous le moteur
        const QPointF q(430, 462); wire(p, {QPointF(150, 420), QPointF(150, 462), QPointF(q.x() - 58, 462)}, cS); wire(p, {QPointF(710, 420), QPointF(710, 462), QPointF(q.x() + 58, 462)}, cN);
        if (cur && std::abs(i) > 0.03) { flow(p, {QPointF(710, 420), QPointF(710, 462), QPointF(q.x() + 58, 462)}, ph); flow(p, {QPointF(q.x() - 58, 462), QPointF(150, 462), QPointF(150, 420)}, ph); }
        text(p, QRectF(690, 392, 40, 26), "+", 24, cN, true); text(p, QRectF(130, 392, 40, 26), "−", 24, cS, true);
        if (comm) { const int m = 2 * n(); for (int j = 0; j < m; ++j) { const double gap = m == 2 ? 8 : 5, a0 = th * 180 / PI + (j - 0.5) * 360.0 / m + gap; p.setPen(QPen(j % 2 ? cCu.lighter(130) : cCu.darker(110), 13, Qt::SolidLine, Qt::FlatCap)); p.setBrush(Qt::NoBrush); p.drawArc(QRectF(q.x() - 36, q.y() - 36, 72, 72), int(std::fmod(a0, 360) * 16), int((360.0 / m - 2 * gap) * 16)); }
            p.setPen(QPen(cInk, 1.5)); p.setBrush(QColor(70, 74, 82)); p.drawRect(QRectF(q.x() - 60, q.y() - 9, 18, 18)); p.drawRect(QRectF(q.x() + 42, q.y() - 9, 18, 18)); text(p, QRectF(q.x() - 120, 506, 240, 22), L("collecteur et balais"), 14, cGrey);
        } else { p.setPen(QPen(cCu, 6)); p.setBrush(Qt::NoBrush); p.drawEllipse(q, 34, 34); p.drawEllipse(q, 22, 22); text(p, QRectF(q.x() - 150, 506, 300, 22), L("bagues lisses : le courant ne s'inverse plus"), 14, cN); }
        meter(p, QRectF(790, 70, 180, 100), L("Vitesse"), num(w * 30 / PI, 0) + " " + L("tr/min")); meter(p, QRectF(790, 195, 180, 100), L("Courant"), num(i, 2) + " A");
        const QString s = dead() && std::abs(w) < 0.01 ? L("Point mort : lancez-le à la main") : !comm && std::abs(w) < 0.3 && std::abs(U) > 0.1 ? L("Sans collecteur, le cadre se bloque") : std::abs(w) < 0.01 && std::abs(U) > 0.1 ? L("Bloqué : la charge est trop forte") : QString();
        text(p, QRectF(775, 315, 210, 60), s, 14, cN, true, Qt::AlignCenter | Qt::TextWordWrap);
    }
    void plot(Plot &q) const override
    {
        q.begin(L("Angle du rotor (°)"), L("Couple au démarrage (N·m)")); QVector<QPointF> v; for (int a = 0; a <= 360; a += 2) v << QPointF(a, k * U / Ra * shape(a * PI / 180)); q.add(L("Couple"), cF, v);
        q.mark({turn(th) * 180 / PI, k * U / Ra * shape(th)}, cInk); q.xRange(0, 360); q.yRange(-6.5, 6.5);
    }
    QVector<Readout> read() const override { return {{"U", num(U, 1) + " V"}, {"I", num(i, 2) + " A"}, {L("Vitesse"), num(w * 30 / PI, 0) + " " + L("tr/min")}, {L("f.c.é.m."), num(k * shape(th) * w, 1) + " V"}, {L("Couple moteur"), num(k * shape(th) * i, 2) + " N·m"}, {L("Puissance mécanique"), num(k * shape(th) * i * w, 1) + " W"}}; }
    QString help() const override
    {
        return L("Les forces de Laplace sur les deux côtés du cadre sont opposées : elles le font tourner.<br><br>Tous les demi-tours, le <b>collecteur</b> inverse le courant. Décochez-le : le cadre oscille puis se bloque.<br><br>"
                 "Passez à 2 puis 6 cadres, ou au champ radial : le couple devient régulier et le point mort disparaît.<br><br><b>Formules</b><br>F = I·l·B<br>U = E + R·I avec E = k·Ω<br>C = k·I<br>Ici k = 1 V·s/rad et R = 2 Ω.");
    }
};

// =================================================================== moteurs à champ tournant
class RotatingExp : public Experiment
{
    int kind = 0; double f = 0.5, load = 0.2, th = 0, w = 0, fa = 0, t = 0, steps = 0; int target = 0; bool automatic = true; double acc = 0; Trace u{4}, v{4}, z{4}; double T = 0; QString state;
    double amp(int j) const { const double a = std::cos(fa - j * 2 * PI / 3); return kind >= 2 ? std::round(a / 0.866) : a; }
    void reset() { th = kind == 3 ? PI / 6 : 0; w = 0; fa = kind >= 2 ? PI / 6 : 0; target = 0; acc = 0; steps = 0; u.clear(); v.clear(); z.clear(); }
public:
    void build(Controls &c) override
    {
        c.combo(L("Type de moteur"), &kind, {L("Synchrone triphasé"), L("Asynchrone (à cage)"), L("Brushless (sans balais)"), L("Pas à pas")}, [this] { reset(); });
        c.slider(L("Vitesse demandée (négatif : marche arrière)"), &f, -2, 2, 0.05, L("tr/s"), 2); c.slider(L("Charge (1 = couple maximal)"), &load, 0, 1.4, 0.05, "", 2);
        c.check(L("Pas à pas : avancer tout seul"), &automatic); c.button(L("Pas à pas : faire un pas"), [this] { if (kind == 3) { automatic = false; target += f < 0 ? -1 : 1; } }); c.button(L("Repartir de l'arrêt"), [this] { reset(); });
    }
    void step(double dt) override
    {
        const double wf = 2 * PI * f;
        if (kind == 3 && automatic) { acc += f * 6 * dt; while (std::abs(acc) >= 1) { target += acc > 0 ? 1 : -1; acc -= acc > 0 ? 1 : -1; } }
        for (int q = 0; q < 20; ++q) {
            const double h = dt / 20; double J = 0.02, damp = 0;
            if (kind == 0) { fa += wf * h; T = std::sin(wrap(fa - th)); damp = 0.12 * (w - wf); }
            else if (kind == 1) { fa += wf * h; const double g = std::abs(wf) < 1e-6 ? 0 : (wf - w) / wf; T = std::abs(wf) < 1e-6 ? -0.3 * w : asyncTorque(g, 0.2, 1) * (wf > 0 ? 1 : -1); J = 0.12; }
            else if (kind == 2) {                              // le capteur place le champ entre 60 et 120° en avance sur le rotor
                const int s = int(std::floor(th / (PI / 3) + 0.5)); const double dir = f < 0 ? -1 : 1; fa = s * PI / 3 + dir * PI / 2; const double cmd = qBound(-1.3, 1.2 * (wf - w), 1.3) * dir; T = cmd * std::sin(fa - th); J = 0.08;
            } else { fa = PI / 6 + target * PI / 3; T = std::sin(wrap(fa - th)); damp = 0.13 * w; }
            const double fr = load, m = T - damp;
            if (std::abs(w) < 0.02 && std::abs(m) <= fr) w = 0; else { const double s = std::abs(w) >= 0.02 ? (w > 0 ? 1 : -1) : (m > 0 ? 1 : -1), nw = w + (m - s * fr) / J * h; w = w * nw < 0 && std::abs(m) <= fr ? 0 : nw; }
            th += w * h;
        }
        t += dt; u.push(t, amp(0)); v.push(t, amp(1)); z.push(t, amp(2));
        const double sl = std::abs(wf) > 1e-6 ? (wf - w) / wf : 0;
        state = kind == 0 ? (std::abs(wf) > 0.1 && load > 1 ? L("Décroché : la charge dépasse le couple maximal") : std::abs(w - wf) < 0.15 * std::abs(wf) + 0.05 ? L("Le rotor suit exactement le champ") : L("Accrochage en cours"))
              : kind == 1 ? (std::abs(wf) < 1e-6 ? QString() : sl > 0.9 && load > 0.35 ? L("Calé : la charge est trop forte au démarrage") : L("Le rotor glisse de %1 % derrière le champ").arg(num(100 * sl, 0)))
              : kind == 2 ? (std::abs(w) > std::abs(wf) + 0.3 || w * wf < -0.1 ? L("Freinage régénératif : l'énergie retourne à la batterie") : L("Le champ garde environ 90° d'avance sur le rotor"))
              : load > 1 ? L("Pas perdus : la charge est trop forte") : L("Un pas = 60° ici, contre 1,8° sur un vrai moteur (200 pas par tour)");
    }
    void draw(QPainter &p) override
    {
        const QPointF c(360, 268); p.setPen(QPen(QColor(90, 96, 108), 2)); p.setBrush(QColor(176, 182, 192)); p.drawEllipse(c, 235, 235); p.setBrush(QColor(244, 246, 250)); p.drawEllipse(c, 197, 197);
        const char *nm[] = {"U", "V", "W"}; const QColor pc[] = {cI, cB, cF};
        for (int j = 0; j < 6; ++j) {                          // bobine j : phase et face présentée au rotor
            const int ph = (j * 2) % 3; const bool opp = j % 2; const double a = j * PI / 3, i = amp(ph) * (opp ? -1 : 1); p.save(); p.translate(polar(c, 168, a)); p.rotate(-a * 180 / PI); p.setPen(QPen(QColor(90, 96, 108), 2)); p.setBrush(QColor(196, 202, 212)); p.drawRect(QRectF(-34, -17, 66, 34));
            const QColor face = i > 0 ? cS : cN; QColor mix(200 + int((face.red() - 200) * std::abs(i)), 204 + int((face.green() - 204) * std::abs(i)), 210 + int((face.blue() - 210) * std::abs(i))); p.setBrush(mix); p.drawRect(QRectF(-38, -25, 10, 50));
            p.setPen(QPen(pc[ph], 5)); for (int k = 0; k < 6; ++k) p.drawLine(QPointF(-22 + 9 * k, -22), QPointF(-22 + 9 * k, 22)); p.restore();
            text(p, QRectF(polar(c, 216, a) - QPointF(20, 12), QSizeF(40, 24)), QString(nm[ph]) + (opp ? "'" : ""), 17, Qt::white, true);
        }
        p.save(); p.translate(c); p.rotate(-th * 180 / PI); p.setPen(QPen(cInk, 2));
        if (kind == 1) { p.setBrush(QColor(208, 213, 221)); p.drawEllipse(QPointF(), 118, 118); p.setBrush(cCu); for (int j = 0; j < 14; ++j) p.drawEllipse(QPointF(std::cos(j * PI / 7), std::sin(j * PI / 7)) * 104, 8, 8); p.setPen(QPen(cInk, 5)); p.drawLine(0, 0, 80, 0); }
        else { p.setBrush(cN); p.drawPie(QRectF(-115, -115, 230, 230), -62 * 16, 124 * 16); p.setBrush(cS); p.drawPie(QRectF(-115, -115, 230, 230), 118 * 16, 124 * 16); p.setBrush(QColor(208, 213, 221)); p.drawEllipse(QPointF(), 58, 58); text(p, QRectF(66, -16, 40, 32), "N", 26, Qt::white, true); text(p, QRectF(-106, -16, 40, 32), "S", 26, Qt::white, true); }
        p.setPen(QPen(cInk, 2)); p.setBrush(cInk); p.drawEllipse(QPointF(), 12, 12); p.restore();
        arrow(p, c, polar(c, 124, fa), QColor(20, 150, 80), 6, "B");
        if (kind == 2) for (int j = 0; j < 3; ++j) { const QPointF o = polar(c, 134, PI / 2 + j * 2 * PI / 3); const bool on = std::cos(th - PI / 2 - j * 2 * PI / 3) > 0; p.setPen(QPen(cInk, 1.5)); p.setBrush(on ? QColor(255, 210, 40) : QColor(70, 74, 82)); p.drawRect(QRectF(o.x() - 8, o.y() - 8, 16, 16)); }
        // alimentation des trois phases
        text(p, QRectF(640, 30, 340, 24), kind == 0 || kind == 1 ? L("Réseau ou onduleur triphasé") : kind == 2 ? L("Batterie et onduleur") : L("Carte de commande"), 17, cInk, true);
        for (int j = 0; j < 3; ++j) { const double y = 80 + 42 * j, i = amp(j); text(p, QRectF(650, y, 30, 28), nm[j], 19, pc[j], true); p.setPen(QPen(cGrey, 1)); p.setBrush(Qt::white); p.drawRect(QRectF(690, y + 4, 200, 20)); p.setPen(Qt::NoPen); p.setBrush(pc[j]); p.drawRect(QRectF(qMin(790.0, 790 + 100 * i), y + 4, 100 * std::abs(i), 20)); p.setPen(QPen(cInk, 1.5)); p.drawLine(QPointF(790, y), QPointF(790, y + 28)); text(p, QRectF(900, y, 70, 28), num(i, 2), 15); }
        meter(p, QRectF(660, 230, 150, 95), L("Champ"), num(kind == 2 ? w / (2 * PI) : f, 2) + " " + L("tr/s")); meter(p, QRectF(830, 230, 150, 95), L("Rotor"), num(w / (2 * PI), 2) + " " + L("tr/s"));
        p.setFont(QFont(p.font())); text(p, QRectF(645, 345, 345, 60), state, 15, cN, true, Qt::AlignCenter | Qt::TextWordWrap);
        text(p, QRectF(645, 420, 345, 60), kind == 2 ? L("Carrés jaunes : capteurs de position actifs. Vert : champ du stator.") : L("Vert : champ du stator. Rouge et bleu : pôles N et S."), 14, cGrey, false, Qt::AlignCenter | Qt::TextWordWrap);
    }
    void plot(Plot &q) const override { q.begin(L("Temps (s)"), L("Courant (relatif)")); q.add("U", cI, u.pts); q.add("V", cB, v.pts); q.add("W", cF, z.pts); q.yRange(-1.25, 1.25); q.xRange(qMax(0.0, t - 4), qMax(4.0, t)); }
    QVector<Readout> read() const override { const double wf = 2 * PI * f; return {{L("Champ"), num(kind == 2 ? w / (2 * PI) : f, 2) + " " + L("tr/s")}, {L("Rotor"), num(w / (2 * PI), 2) + " " + L("tr/s")}, {L("Charge"), num(load, 2)}, {L("Glissement"), kind == 1 && std::abs(wf) > 1e-6 ? num(100 * (wf - w) / wf, 1) + " %" : QString("-")}, {L("Avance du champ"), kind == 1 ? QString("-") : num(wrap(fa - th) * 180 / PI, 0) + "°"}}; }
    QString help() const override
    {
        return L("Trois bobinages décalés de 120° et trois courants décalés de 120° créent un <b>champ qui tourne</b>.<br><br><b>Synchrone</b> : le rotor aimanté suit le champ à la même vitesse. Montez la charge au-dessus de 1 : il décroche.<br><br>"
                 "<b>Asynchrone</b> : le champ induit des courants dans la cage. Le rotor tourne toujours un peu moins vite : c'est le glissement.<br><br><b>Brushless</b> : des capteurs indiquent quelles bobines alimenter. C'est le moteur des voitures électriques. Baissez vite la vitesse pour voir le freinage régénératif.<br><br>"
                 "<b>Pas à pas</b> : chaque commutation fait avancer le rotor d'un angle précis.");
    }
};

// =================================================================== haut-parleur
class SpeakerExp : public Experiment
{
    double f = 100, I = 1, ph = 0; bool flip = false; static constexpr double Bl = 5, m = 0.01, f0 = 50, Q = 0.9;
    double gain(double ff) const { const double r = ff / f0; return Bl / (m * 4 * PI * PI * f0 * f0) / std::hypot(1 - r * r, r / Q); }   // m par A
    double phase(double ff) const { const double r = ff / f0; return std::atan2(r / Q, 1 - r * r); }
    double cur(double a) const { return I * std::sin(a); }
    double pos(double a) const { return (flip ? -1 : 1) * I * gain(f) * std::sin(a - phase(f)); }
public:
    void build(Controls &c) override { c.slider(L("Fréquence du son"), &f, 10, 1000, 5, "Hz", 0); c.slider(L("Amplitude du courant"), &I, 0, 2, 0.05, "A", 2); c.check(L("Inverser les fils"), &flip); }
    void step(double dt) override { ph += 2 * PI * 0.6 * dt; }
    void draw(QPainter &p) override
    {
        const double y = 265, x = pos(ph) * 7000, i = cur(ph); const double dir = (flip ? -1 : 1) * i;
        p.setPen(QPen(QColor(90, 96, 108), 2)); p.setBrush(QColor(176, 182, 192)); p.drawRect(QRectF(150, y - 130, 30, 260)); p.drawRect(QRectF(180, y - 26, 130, 52)); p.drawRect(QRectF(280, y - 130, 30, 88)); p.drawRect(QRectF(280, y + 42, 30, 88));
        for (int s : {-1, 1}) { const QRectF r(180, s < 0 ? y - 130 : y + 62, 100, 68); p.setBrush(cN); p.drawRect(QRectF(r.left(), r.top(), 50, 68)); p.setBrush(cS); p.drawRect(QRectF(r.left() + 50, r.top(), 50, 68)); text(p, QRectF(r.left(), r.top(), 50, 68), "N", 24, Qt::white, true); text(p, QRectF(r.left() + 50, r.top(), 50, 68), "S", 24, Qt::white, true); }
        p.setPen(QPen(QColor(100, 80, 60), 4)); p.setBrush(Qt::NoBrush); for (int s : {-1, 1}) { p.drawLine(QPointF(276 + x, y + s * 34), QPointF(360 + x, y + s * 34)); QPainterPath m1; m1.moveTo(360 + x, y + s * 34); m1.quadTo(430 + x, y + s * 90, 520 + x * 0.9, y + s * 190); m1.quadTo(540 + x * 0.5, y + s * 222, 560, y + s * 205); p.drawPath(m1); p.setPen(QPen(QColor(90, 96, 108), 5)); p.drawLine(QPointF(310, y + s * 128), QPointF(560, y + s * 212)); p.setPen(QPen(QColor(100, 80, 60), 4)); for (int k = 0; k < 5; ++k) { p.setPen(QPen(cCu.darker(130), 1)); p.setBrush(cCu.lighter(115)); p.drawEllipse(QPointF(284 + x + 7 * k, y + s * 34), 4, 6); } p.setPen(QPen(QColor(100, 80, 60), 4)); p.setBrush(Qt::NoBrush); }
        p.drawArc(QRectF(345 + x, y - 34, 40, 68), -90 * 16, 180 * 16);
        if (std::abs(i) > 0.05) { inOut(p, QPointF(330 + x, y - 60), 11, dir < 0, cI); inOut(p, QPointF(330 + x, y + 60), 11, dir > 0, cI); arrow(p, QPointF(400 + x, y), QPointF(400 + x + dir * 60 + (dir > 0 ? 20 : -20), y), cF, 6, "F"); }
        const double lam = qBound(26.0, 6000 / f, 200.0), a = qMin(1.0, I * gain(f) * f * f * 0.05); p.setBrush(Qt::NoBrush); for (double r = std::fmod(ph / (2 * PI) * lam, lam); r < 400; r += lam) { if (r < 5) continue;
            QColor c = cS; c.setAlphaF(float(0.8 * a * (1 - r / 400))); p.setPen(QPen(c, 4)); p.drawArc(QRectF(430 - r, y - 100 - r, 260 + 2 * r, 200 + 2 * r), -40 * 16, 80 * 16); }
        text(p, QRectF(130, 420, 200, 22), L("aimant"), 14, cGrey); text(p, QRectF(560, 480, 200, 22), L("membrane"), 14, cGrey); meter(p, QRectF(790, 30, 180, 100), L("Déplacement"), num(pos(ph) * 1000, 2) + " mm");
        text(p, QRectF(0, 510, W, 24), L("Animation ralentie : la membrane fait en réalité %1 allers-retours par seconde.").arg(num(f, 0)), 15, cGrey);
    }
    void plot(Plot &q) const override { q.begin(L("Fréquence (Hz)"), L("Amplitude du déplacement (mm)")); QVector<QPointF> v; for (int k = 10; k <= 400; k += 2) v << QPointF(k, I * gain(k) * 1000); q.add(L("Membrane"), cF, v); if (f <= 400) q.mark({f, I * gain(f) * 1000}, cInk); q.vline(f0, L("résonance")); q.yMin(0.5); }
    QVector<Readout> read() const override { return {{"f", num(f, 0) + " Hz"}, {"I", num(I, 2) + " A"}, {L("Force maximale"), num(Bl * I, 2) + " N"}, {L("Amplitude"), num(I * gain(f) * 1000, 3) + " mm"}}; }
    QString help() const override { return L("La bobine est placée dans le champ radial d'un aimant. Le courant du son crée une <b>force de Laplace</b> qui pousse puis tire la membrane.<br><br>Fréquence du courant = fréquence du son. Plus le courant est fort, plus le son est fort.<br><br>Plus la fréquence monte, plus le mouvement est petit.<br><br><b>Formule</b><br>F = B·l·I avec B·l = 5 T·m"); }
};

// =================================================================== servomoteur, moteur linéaire, vibreur
class OtherExp : public Experiment
{
    int kind = 0; double cmd = 90, a = 90, w = 0, v = 0.5, x = 0, field = 0, n = 9000, ph = 0, t = 0; Trace tc{4}, ta{4};
    static constexpr double tau = 0.06, me = 0.001, re = 0.002;
public:
    void build(Controls &c) override { c.combo(L("Type de moteur"), &kind, {L("Servomoteur"), L("Moteur linéaire"), L("Vibreur de téléphone")}); c.slider(L("Servo : angle demandé"), &cmd, 0, 180, 1, "°", 0); c.slider(L("Linéaire : vitesse"), &v, -1, 1, 0.05, "m/s", 2); c.slider(L("Vibreur : vitesse"), &n, 0, 12000, 100, L("tr/min"), 0); }
    void step(double dt) override { t += dt; for (int i = 0; i < 10; ++i) { const double h = dt / 10; w += (90 * (cmd - a) - 15 * w) * h; w = qBound(-400.0, w, 400.0); a += w * h; } tc.push(t, cmd); ta.push(t, a); field += v * dt * 0.3; x += (field - 0.004 * v - x) * (1 - std::exp(-dt / 0.03)); ph += n / 60 * 2 * PI * dt / 100; }
    void draw(QPainter &p) override
    {
        if (kind == 0) {
            p.setPen(QPen(cInk, 2)); p.setBrush(QColor(60, 90, 150)); p.drawRoundedRect(QRectF(150, 260, 330, 190), 10, 10); text(p, QRectF(170, 370, 150, 40), L("moteur CC"), 17, Qt::white); text(p, QRectF(310, 370, 160, 40), L("réducteur"), 17, Qt::white); text(p, QRectF(170, 410, 290, 30), L("capteur d'angle + carte"), 15, QColor(210, 222, 245));
            const QPointF c(390, 300); p.setPen(QPen(cGrey, 1.5)); for (int d = 0; d <= 180; d += 15) p.drawLine(polar(c, 172, d * PI / 180), polar(c, d % 45 ? 180 : 190, d * PI / 180)); for (int d = 0; d <= 180; d += 45) text(p, QRectF(polar(c, 212, d * PI / 180) - QPointF(25, 11), QSizeF(50, 22)), QString("%1°").arg(d), 14, cGrey);
            p.setPen(QPen(cN, 2, Qt::DashLine)); p.drawLine(c, polar(c, 170, cmd * PI / 180)); wire(p, {c, polar(c, 150, a * PI / 180)}, QColor(110, 116, 128), 26); wire(p, {c, polar(c, 150, a * PI / 180)}, QColor(240, 242, 246), 20); p.setPen(QPen(cInk, 2)); p.setBrush(QColor(205, 210, 218)); p.drawEllipse(c, 26, 26);
            const double ms = 1 + cmd / 180; text(p, QRectF(640, 110, 330, 24), L("Signal de commande (20 ms)"), 16, cInk, true); wire(p, {QPointF(650, 220), QPointF(670, 220), QPointF(670, 160), QPointF(670 + ms * 14, 160), QPointF(670 + ms * 14, 220), QPointF(950, 220), QPointF(950, 160), QPointF(950 + ms * 14, 160), QPointF(950 + ms * 14, 220)}, cF, 3); text(p, QRectF(640, 235, 330, 26), L("impulsion : %1 ms").arg(num(ms, 2)), 17, cF); meter(p, QRectF(710, 300, 180, 100), L("Angle"), num(a, 0) + "°"); return;
        }
        if (kind == 1) {
            const double S = 1100, wl = 2 * tau * S, y = 330; p.setPen(QPen(cInk, 2)); p.setBrush(QColor(176, 182, 192)); p.drawRect(QRectF(30, y, 940, 80)); const QColor pc[] = {cI, cB, cF}; const char *nm[] = {"U", "V", "W"};
            const double k = 2 * PI / wl, off = field * S; for (int i = 0; i * wl / 6 < 940 - wl / 6; ++i) { const double cx = 30 + (i + 0.5) * wl / 6, b = std::cos(k * (cx - 30 - off)); const int j = i % 3; const QColor fc = b > 0 ? cN : cS; QColor q = fc; q.setAlphaF(float(std::abs(b))); p.setPen(QPen(cInk, 1)); p.setBrush(Qt::white); p.drawRect(QRectF(cx - 9, y - 10, 18, 12)); p.setBrush(q); p.drawRect(QRectF(cx - 9, y - 10, 18, 12)); p.setPen(QPen(pc[j], 5)); for (int e = 0; e < 3; ++e) p.drawLine(QPointF(cx - 7, y + 18 + 14 * e), QPointF(cx + 7, y + 18 + 14 * e)); text(p, QRectF(cx - 12, y + 56, 24, 20), nm[j], 13, pc[j], true); }
            double cx = std::fmod(x * S, 2 * wl); if (cx < 0) cx += 2 * wl; cx += 30 + wl * 1.5; for (int j = -2; j < 2; ++j) { const double mx = cx + (j + 0.5) * wl / 2; const bool nn = j & 1; p.setPen(QPen(cInk, 1.5)); p.setBrush(nn ? cN : cS); p.drawRect(QRectF(mx - wl / 4 + 2, y - 60, wl / 2 - 4, 38)); text(p, QRectF(mx - 25, y - 60, 50, 38), nn ? "N" : "S", 22, Qt::white, true); }
            p.setBrush(QColor(225, 230, 238)); p.setPen(QPen(cInk, 2)); p.drawRoundedRect(QRectF(cx - wl - 8, y - 104, 2 * wl + 16, 42), 8, 8); text(p, QRectF(cx - wl, y - 104, 2 * wl, 42), L("chariot"), 17); if (std::abs(v) > 0.02) arrow(p, QPointF(cx, y - 125), QPointF(cx + v * 110 + (v > 0 ? 25 : -25), y - 125), cF, 6, "v"); text(p, QRectF(0, 450, W, 26), L("Un stator déroulé : le champ glisse au lieu de tourner et entraîne le chariot (ralenti)."), 16, cGrey); return;
        }
        const double A = qMin(14.0, me * re * std::pow(n / 60 * 2 * PI, 2) * 8); const QPointF c = QPointF(360, 270) + QPointF(std::cos(ph), std::sin(ph)) * A;
        p.setPen(QPen(cInk, 3)); p.setBrush(QColor(50, 54, 62)); p.drawRoundedRect(QRectF(c.x() - 110, c.y() - 200, 220, 400), 24, 24); p.setBrush(QColor(214, 226, 240)); p.drawRoundedRect(QRectF(c.x() - 96, c.y() - 170, 192, 340), 6, 6); p.setPen(QPen(cInk, 2)); p.setBrush(QColor(190, 196, 205)); p.drawEllipse(c, 60, 60); p.setBrush(cCu); p.drawPie(QRectF(c.x() - 52, c.y() - 52, 104, 104), int(-(ph * 180 / PI - std::floor(ph / 2 / PI) * 360) * 16) - 90 * 16, 180 * 16); p.setBrush(cInk); p.drawEllipse(c, 8, 8);
        if (n > 0) arrow(p, c, c + QPointF(std::cos(ph), std::sin(ph)) * (60 + 5 * A), cF, 5, "F");
        text(p, QRectF(560, 130, 400, 90), L("Une masse décentrée tourne : la force change sans cesse de direction, tout l'appareil vibre."), 17, cInk, false, Qt::AlignCenter | Qt::TextWordWrap); meter(p, QRectF(660, 250, 200, 110), L("Force"), num(me * re * std::pow(n / 60 * 2 * PI, 2), 2) + " N"); text(p, QRectF(560, 390, 400, 24), L("Animation ralentie 100 fois"), 15, cGrey);
    }
    void plot(Plot &q) const override
    {
        if (kind == 0) { q.begin(L("Temps (s)"), L("Angle (°)")); q.add(L("Demandé"), cN, tc.pts); q.add(L("Obtenu"), cS, ta.pts); q.yRange(-10, 200); q.xRange(qMax(0.0, t - 4), qMax(4.0, t)); return; }
        QVector<QPointF> l; if (kind == 1) { q.begin(L("Vitesse (m/s)"), L("Fréquence des courants (Hz)")); for (int i = 0; i <= 50; ++i) l << QPointF(i / 50.0, i / 50.0 / (2 * tau)); q.add("f", cB, l); q.mark({std::abs(v), std::abs(v) / (2 * tau)}, cInk); return; }
        q.begin(L("Vitesse (tr/min)"), L("Force (N)")); for (int i = 0; i <= 120; ++i) l << QPointF(i * 100, me * re * std::pow(i * 100 / 60.0 * 2 * PI, 2)); q.add("F", cF, l); q.mark({n, me * re * std::pow(n / 60 * 2 * PI, 2)}, cInk);
    }
    QVector<Readout> read() const override
    {
        return {{L("Servo : demandé / obtenu"), kind == 0 ? num(cmd, 0) + "° / " + num(a, 0) + "°" : QString("-")}, {L("Linéaire : fréquence"), kind == 1 ? num(std::abs(v) / (2 * tau), 2) + " Hz" : QString("-")}, {L("Vibreur : force"), kind == 2 ? num(me * re * std::pow(n / 60 * 2 * PI, 2), 2) + " N" : QString("-")}};
    }
    QString help() const override { return L("<b>Servomoteur</b> : un moteur CC, un réducteur et un capteur d'angle. La carte corrige jusqu'à atteindre l'angle demandé par la largeur de l'impulsion (1 à 2 ms).<br><br><b>Moteur linéaire</b> : v = 2·τ·f, avec τ = 6 cm entre deux pôles.<br><br><b>Vibreur</b> : F = m·r·ω², avec m = 1 g et r = 2 mm. Doublez la vitesse : la force est multipliée par 4."); }
};

void addMotorExperiments(std::vector<Entry> &v)
{
    const char *g = QT_TRANSLATE_NOOP("Em", "Moteurs et applications");
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Moteur à courant continu"), mk<DcMotorExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Moteurs à champ tournant"), mk<RotatingExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Servomoteur, linéaire et vibreur"), mk<OtherExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Haut-parleur"), mk<SpeakerExp>()});
}

} // namespace em
