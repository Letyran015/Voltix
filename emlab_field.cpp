// Laboratoire d'électromagnétisme : aimants, bobines, force de Lorentz, induction et théorème de Gauss.
#include "emlab_core.h"

namespace em {

// =================================================================== aimants, boussole et lignes de champ
class MagnetExp : public Experiment
{
    int count = 1, drag = 0; double a1 = 0, a2 = 0; bool lines = true, earth = true; QPointF m1{430, 270}, m2{720, 270}, comp{640, 130}, grab;
    static constexpr double K = 39.8, half = 68;               // aimant de 8 cm (20 px = 1 cm), 0,2 T ; pôles à 12 px des bouts
    QVector<Charge> charges() const
    {
        QVector<Charge> c;
        auto add = [&](const QPointF &m, double a) { const QPointF u(std::cos(a * PI / 180), -std::sin(a * PI / 180)); c << Charge{m + u * half, K} << Charge{m - u * half, -K}; };
        if (count >= 1) add(m1, a1);
        if (count == 2) add(m2, a2);
        return c;
    }
    QPointF field() const { return fieldAt(charges(), comp) + QPointF(0, earth ? -2e-5 : 0); }
    QPointF force() const                                       // force subie par l'aimant de droite
    {
        QPointF f; if (count < 2) return f; const auto c = charges();
        for (int i = 0; i < 2; ++i) for (int j = 2; j < 4; ++j) {
            const QPointF d = c[j].p - c[i].p; const double r = qMax(20.0, std::hypot(d.x(), d.y())), rm = r * 5e-4;
            f += d / r * ((c[i].q * c[j].q > 0 ? 1 : -1) * 9.9e-4 / (rm * rm));
        }
        return f;
    }
    mutable QVector<double> key; mutable QVector<QPainterPath> paths; mutable QVector<QPair<QPointF, QPointF>> heads;
    void calc() const
    {
        const QVector<double> k{double(count), a1, a2, m1.x(), m1.y(), m2.x(), m2.y()}; if (k == key) return;
        key = k; paths.clear(); heads.clear(); const auto c = charges();
        for (const Charge &q : c) if (q.q > 0)
            for (int i = 0; i < 18; ++i) {
                const double t = (i + 0.5) * PI / 9;
                paths << fieldLine(c, q.p + QPointF(std::cos(t), std::sin(t)) * 8, [&](QPointF p) { for (const Charge &o : c) if (o.q < 0 && QLineF(o.p, p).length() < 8) return true; return false; }, &heads);
            }
    }
    static void body(QPainter &p, const QPointF &m, double a) { p.save(); p.translate(m); p.rotate(-a); magnet(p, QRectF(-80, -25, 160, 50), true); p.restore(); }
public:
    void build(Controls &c) override
    {
        c.combo(L("Aimants"), &count, {L("Aucun (la Terre seule)"), L("Un aimant"), L("Deux aimants")});
        c.slider(L("Orientation du premier aimant"), &a1, 0, 360, 5, "°", 0); c.slider(L("Orientation du second aimant"), &a2, 0, 360, 5, "°", 0);
        c.check(L("Lignes de champ"), &lines); c.check(L("Champ terrestre (20 µT)"), &earth);
    }
    void draw(QPainter &p) override
    {
        if (lines) {
            calc(); p.setBrush(Qt::NoBrush); p.setPen(QPen(QColor(cB.red(), cB.green(), cB.blue(), 170), 1.7)); for (const auto &q : std::as_const(paths)) p.drawPath(q);
            for (const auto &h : std::as_const(heads)) arrow(p, h.first - h.second * 6, h.first + h.second * 6, cB, 1.8);
        }
        if (count >= 1) body(p, m1, a1);
        if (count == 2) {
            body(p, m2, a2); const QPointF f = force(); const double n = std::hypot(f.x(), f.y());
            if (n > 0.01) { const QPointF u = f / n * qMin(150.0, 45 + 60 * n); const QPointF o(0, -46); arrow(p, m2 + o, m2 + o + u, cF, 6, "F"); arrow(p, m1 + o, m1 + o - u, cF, 6, "F"); }
        }
        compass(p, comp, 34, field());
        if (earth) { arrow(p, QPointF(50, 110), QPointF(50, 50), cGrey, 4); text(p, QRectF(15, 114, 70, 20), L("Nord"), 14, cGrey, true); }
        text(p, QRectF(0, 508, W, 24), L("Glissez la boussole et les aimants à la souris."), 15, cGrey);
    }
    bool press(const QPointF &q) override
    {
        drag = QLineF(q, comp).length() < 36 ? 1 : count == 2 && QLineF(q, m2).length() < 80 ? 3 : count && QLineF(q, m1).length() < 80 ? 2 : 0;
        grab = q - (drag == 1 ? comp : drag == 2 ? m1 : m2); return drag;
    }
    void move(const QPointF &q) override { QPointF t = q - grab; t = {qBound(30.0, t.x(), W - 30), qBound(30.0, t.y(), H - 45)}; (drag == 1 ? comp : drag == 2 ? m1 : m2) = t; }
    void release() override { drag = 0; }
    bool hasPlot() const override { return false; }
    QVector<Readout> read() const override
    {
        const QPointF b = field(), f = force(); QString s = "-";
        if (count == 2) { const QPointF d = m2 - m1; s = f.x() * d.x() + f.y() * d.y() > 0 ? L("répulsion") : L("attraction"); }
        return {{L("B à la boussole"), si(std::hypot(b.x(), b.y()), "T", 2)}, {L("Force entre aimants"), count == 2 ? si(std::hypot(f.x(), f.y()), "N", 2) : QString("-")}, {L("Effet"), s}};
    }
    QString help() const override
    {
        return L("L'aiguille s'aligne sur le champ : elle est <b>tangente</b> à la ligne de champ. Hors de l'aimant, les lignes vont du nord vers le sud.<br><br>"
                 "Éloignez la boussole de l'aimant : le champ terrestre finit par l'emporter.<br><br>"
                 "Avec deux aimants : deux pôles identiques se repoussent, deux pôles opposés s'attirent.");
    }
};

// lignes de champ d'un empilement de spires (axe horizontal), en mètres autour du centre
static QPointF stackField(double z, double rho, double R, double len, int n, double I)
{
    QPointF b; for (int i = 0; i < n; ++i) b += loopField(z - len * ((i + 0.5) / n - 0.5), rho, R, I); return b;
}

// =================================================================== champ d'une bobine
class CoilExp : public Experiment
{
    double U = 6; bool swap = false, lines = true; QPointF probe{700, 200}, grab; static constexpr double R = 0.05, len = 0.03, S = 2000, Rb = 12; static constexpr int N = 200, K = 7;
    const QPointF c{480, 280}; QVector<QPainterPath> paths; QVector<QPair<QPointF, QPointF>> heads; double ph = 0;
    double I() const { return (swap ? -1 : 1) * U / Rb; }
    QPointF field(const QPointF &q, double i) const { const QPointF b = stackField((q.x() - c.x()) / S, (c.y() - q.y()) / S, R, len, K, i * N / K); return {b.x(), -b.y()}; }
public:
    CoilExp()
    {
        for (double r : {0.0, 0.25, -0.25, 0.5, -0.5, 0.72, -0.72, 0.88, -0.88})
            for (int d : {1, -1}) {
                QPointF s = c - QPointF(0, r * R * S); QPainterPath path(s); const double h = 4;
                for (int k = 0; k < 900; ++k) {
                    QPointF b = field(s, 1); QPointF m = s + b / std::hypot(b.x(), b.y()) * (d * h / 2); b = field(m, 1); const QPointF u = b / std::hypot(b.x(), b.y());
                    s += u * (d * h); path.lineTo(s); if (k % 55 == 28) heads.append({s, u});
                    if (r != 0 && k > 10 && ((s.x() - c.x()) * d < 0)) break;  // l'autre moitié est tracée dans l'autre sens
                    if (s.x() < -300 || s.x() > 1300 || s.y() < -500 || s.y() > 1100) break;
                }
                paths << path;
            }
    }
    void build(Controls &q) override
    {
        q.slider(L("Tension du générateur"), &U, 0, 12, 0.5, "V", 1); q.check(L("Inverser les fils"), &swap); q.check(L("Lignes de champ"), &lines);
    }
    void step(double dt) override { ph += I() * 80 * dt; }
    void draw(QPainter &p) override
    {
        const bool on = U > 0.01; const int d = I() > 0 ? 1 : -1; const double h = R * S;
        if (lines && on) {
            p.setBrush(Qt::NoBrush); p.setPen(QPen(QColor(cB.red(), cB.green(), cB.blue(), 170), 1.7)); for (const auto &q : std::as_const(paths)) p.drawPath(q);
            for (const auto &q : std::as_const(heads)) arrow(p, q.first - q.second * (6 * d), q.first + q.second * (6 * d), cB, 1.8);
        }
        const QPolygonF w1({QPointF(110, 230), QPointF(110, 60), QPointF(c.x() - 24, 60), QPointF(c.x() - 24, c.y() - h)}), w2({QPointF(c.x() + 24, c.y() - h), QPointF(c.x() + 24, 40), QPointF(70, 40), QPointF(70, 230)});
        wire(p, w1, cN); wire(p, w2, cInk); if (on) { flow(p, w1, ph); flow(p, w2, ph); }
        meter(p, QRectF(25, 230, 150, 105), L("Générateur"), num(swap ? -U : U, 1) + " V");
        for (int s : {-1, 1}) {                                // coupe du bobinage
            p.setPen(QPen(cCu.darker(150), 2)); p.setBrush(cCu.lighter(150)); p.drawRoundedRect(QRectF(c.x() - 32, c.y() + s * h - 14, 64, 28), 5, 5);
            if (on) for (int i = -1; i <= 1; ++i) inOut(p, c + QPointF(20 * i, s * h), 8, (s < 0) == (d > 0), cI);   // main droite
        }
        if (on) {
            arrow(p, c - QPointF(60 * d, 0), c + QPointF(60 * d, 0), cB, 6, "B");
            text(p, QRectF(c.x() + d * 105 - 20, c.y() + 26, 40, 40), "N", 30, cN, true); text(p, QRectF(c.x() - d * 105 - 20, c.y() + 26, 40, 40), "S", 30, cS, true);
        }
        const QPointF b = field(probe, I()); compass(p, probe, 30, b); const double n = std::hypot(b.x(), b.y());
        if (n > 1e-7) arrow(p, probe, probe + b / n * qMin(130.0, 34 + n * 25000), cF, 3.5);
        text(p, QRectF(0, 508, W, 24), L("Bobine vue en coupe : le point sort vers vous, la croix s'éloigne. Glissez la boussole."), 15, cGrey);
    }
    bool press(const QPointF &q) override { grab = q - probe; return QLineF(q, probe).length() < 34; }
    void move(const QPointF &q) override { const QPointF t = q - grab; probe = {qBound(200.0, t.x(), W - 35), qBound(35.0, t.y(), H - 45)}; }
    void plot(Plot &q) const override
    {
        q.begin(L("Position sur l'axe (cm)"), "B (mT)"); QVector<QPointF> v; for (int i = -100; i <= 100; ++i) v << QPointF(i * 0.2, 1000 * stackField(i * 0.002, 0, R, len, K, I() * N / K).x());
        q.add(L("Champ sur l'axe"), cB, v); q.yMin(0.5);
    }
    QVector<Readout> read() const override
    {
        const QPointF b = field(probe, I()); return {{"U", num(swap ? -U : U, 1) + " V"}, {"I", num(I(), 2) + " A"}, {L("B au centre"), si(std::abs(field(c, I()).x()), "T", 2)}, {L("B à la boussole"), si(std::hypot(b.x(), b.y()), "T", 2)},
                {L("Face nord"), U < 0.01 ? QString("-") : I() > 0 ? L("à droite") : L("à gauche")}};
    }
    QString help() const override
    {
        return L("Alimentée, la bobine devient un <b>électroaimant</b> avec une face nord et une face sud. Sans courant, plus de champ.<br><br>"
                 "<b>Main droite</b> : les doigts suivent le courant dans les spires, le pouce donne le sens de B, donc la face nord.<br><br>"
                 "Inversez les fils : les faces s'échangent. Doublez la tension : B double.<br><br>"
                 "Données : 200 spires, rayon 5 cm, 12 Ω. Au centre, B ≈ µ0·N·I/(2·R).");
    }
};

// =================================================================== solénoïde et teslamètre
class SolenoidExp : public Experiment
{
    int k = 0; double I = 0.9, x = 0, grab = 0, ph = 0; static constexpr double R = 0.025, S = 1300, cx = 500, cy = 320;
    static int turns(int i) { static const int n[] = {200, 140, 100, 60, 40, 20, 10}; return n[i]; }
    static double length(int i) { static const double l[] = {0.416, 0.291, 0.208, 0.125, 0.084, 0.042, 0.021}; return l[i]; }
    double B(double z) const { return solenoidField(z, turns(k) / length(k), length(k), R, I); }
public:
    void build(Controls &c) override
    {
        QStringList l; for (int i = 0; i < 7; ++i) l << L("%1 spires, %2 cm").arg(turns(i)).arg(num(length(i) * 100, 1));
        c.combo(L("Portion alimentée"), &k, l); c.slider(L("Courant I"), &I, 0, 7, 0.05, "A", 2);
        auto *px = &xcm; c.slider(L("Position de la sonde"), px, -30, 30, 0.5, "cm", 1, [this] { x = xcm / 100; });
    }
    double xcm = 0;
    void step(double dt) override { ph += I * 25 * dt; }
    void draw(QPainter &p) override
    {
        const double l = length(k) * S, h = R * S * 2 + 30; const QRectF r(cx - l / 2, cy - h / 2, l, h); const int n = qMax(4, int(l / 13));
        const QPolygonF w({QPointF(r.left() + 13, r.top()), QPointF(r.left() + 13, 190), QPointF(150, 190), QPointF(150, 140)}), w2({QPointF(290, 60), QPointF(560, 60), QPointF(560, 190), QPointF(r.right() - 13, 190), QPointF(r.right() - 13, r.top())});
        wire(p, w, cN); wire(p, w2, cInk); if (I > 0.01) { flow(p, w, -ph); flow(p, w2, -ph); }
        coilBack(p, r, n);
        const double px = cx + x * S; p.setPen(QPen(cInk, 1.5)); p.setBrush(QColor(210, 215, 222)); p.drawRect(QRectF(px, cy - 5, W - px - 20, 10)); p.setBrush(cF); p.drawRect(QRectF(px - 7, cy - 8, 14, 16));
        if (I > 0.01) for (int j : {-1, 1}) arrow(p, QPointF(cx - qMin(90.0, l / 2), cy + 24 * j), QPointF(cx + qMin(90.0, l / 2), cy + 24 * j), cB, 2 + I * 0.5, j > 0 ? "B" : "");
        coilFront(p, r, n, cCu, I > 0.01 ? -1 : 0);
        meter(p, QRectF(60, 40, 230, 100), L("Ampèremètre"), num(I, 2) + " A"); meter(p, QRectF(690, 40, 230, 100), L("Teslamètre"), num(B(x) * 1000, 3) + " mT"); wire(p, {QPointF(W - 20, cy), QPointF(W - 20, 90), QPointF(920, 90)}, cF, 2.5);
        p.setPen(QPen(cInk, 1.4)); p.drawLine(QPointF(cx - 0.3 * S, 450), QPointF(cx + 0.3 * S, 450));
        for (int i = -30; i <= 30; i += 5) { const double u = cx + i * S / 100; p.setPen(QPen(cInk, 1.4)); p.drawLine(QPointF(u, 445), QPointF(u, 455)); text(p, QRectF(u - 25, 458, 50, 18), QString::number(i), 12, cGrey); }
        text(p, QRectF(0, 490, W, 24), L("Glissez la sonde le long de l'axe (cm depuis le centre)"), 15, cGrey);
    }
    bool press(const QPointF &q) override { const double px = cx + x * S; grab = q.x() - px; return q.x() > px - 25 && std::abs(q.y() - cy) < 25; }
    void move(const QPointF &q) override { xcm = qBound(-30.0, std::round((q.x() - grab - cx) / S * 200) / 2, 30.0); x = xcm / 100; }
    void plot(Plot &q) const override
    {
        q.begin(L("Position sur l'axe (cm)"), "B (mT)"); QVector<QPointF> v; for (int i = -150; i <= 150; ++i) v << QPointF(i * 0.2, 1000 * B(i * 0.002));
        q.add(L("Champ sur l'axe"), cB, v); q.mark({x * 100, B(x) * 1000}, cF); q.vline(-length(k) * 50, L("bord")); q.vline(length(k) * 50, L("bord")); q.yMin(0.05);
    }
    QVector<Readout> read() const override
    {
        const double n = turns(k) / length(k); return {{"N", QString::number(turns(k))}, {"L", num(length(k) * 100, 1) + " cm"}, {"I", num(I, 2) + " A"}, {"x", num(x * 100, 1) + " cm"}, {L("B mesuré"), num(B(x) * 1000, 3) + " mT"}, {"µ0·n·I", num(MU0 * n * I * 1000, 3) + " mT"}};
    }
    QString help() const override
    {
        return L("Relevez B au centre pour plusieurs courants : B est <b>proportionnel à I</b>.<br><br>Déplacez la sonde : le champ est presque uniforme à l'intérieur et tombe de moitié au bord.<br><br>"
                 "Raccourcissez la bobine : la formule du solénoïde infini µ0·n·I devient fausse.<br><br><b>Formule</b><br>B = µ0·n·I avec n = N/L ≈ 480 spires par mètre. Diamètre : 5 cm.");
    }
};

// =================================================================== force de Lorentz
class LorentzExp : public Experiment
{
    double B = 1, E = 0, v0 = 10, t = 0, vx = 0, vy = 0, x = 0, y = 0; int sign = 0; QVector<QPointF> trail; Trace sp{400};
    static constexpr double qm = 1.7588e11, S = 2000, slow = 9e-9;
    double q() const { return sign ? 1 : -1; }
    void launch() { t = 0; x = 0; y = 0; vx = v0 * 1e6; vy = 0; trail.clear(); sp.clear(); }
    QPointF pos() const { return {330 + x * S, 270 - y * S}; }
public:
    LorentzExp() { launch(); }
    void build(Controls &c) override
    {
        auto r = [this] { launch(); };
        c.combo(L("Particule"), &sign, {L("Électron (charge −)"), L("Positon (charge +)")}, r); c.slider(L("Champ magnétique B"), &B, -3, 3, 0.1, "mT", 1, r); c.slider(L("Champ électrique E"), &E, 0, 5, 0.1, "kV/m", 1, r); c.slider(L("Vitesse de départ"), &v0, 0, 20, 0.5, "×10⁶ m/s", 1, r); c.button(L("Relancer"), r);
    }
    void step(double dt) override
    {
        const int n = 40; const double h = dt * slow / n, k = q() * qm * h / 2, tb = k * B * 1e-3, s = 2 * tb / (1 + tb * tb);
        for (int i = 0; i < n; ++i) {                          // schéma de Boris : la vitesse reste exacte dans un champ B seul
            vy += k * E * 1000; const double ux = vx + vy * tb, uy = vy - vx * tb; vx += uy * s; vy -= ux * s; vy += k * E * 1000; x += vx * h; y += vy * h;
        }
        t += dt * slow * 1e9; const QPointF p = pos(); trail << p; if (trail.size() > 900) trail.removeFirst(); sp.push(t, std::hypot(vx, vy) / 1e6);
        if (p.x() < -150 || p.x() > W + 150 || p.y() < -250 || p.y() > H + 250) launch();
    }
    void draw(QPainter &p) override
    {
        if (std::abs(B) > 0.05) for (int i = 0; i < 12; ++i) for (int j = 0; j < 6; ++j) inOut(p, QPointF(60 + 80 * i, 50 + 84 * j), 7, B > 0, QColor(150, 200, 172));
        if (E > 0.05) for (int i = 0; i < 6; ++i) arrow(p, QPointF(100 + 160 * i, 110), QPointF(100 + 160 * i, 110 - 14 * E - 14), QColor(235, 170, 110), 3, i == 0 ? "E" : "");
        p.setBrush(Qt::NoBrush); for (int i = 1; i < trail.size(); ++i) { QColor c = cF; c.setAlphaF(0.15 + 0.7 * i / trail.size()); p.setPen(QPen(c, 2.5)); p.drawLine(trail[i - 1], trail[i]); }
        const QPointF o = pos(); const double fx = q() * vy * B * 1e-3, fy = q() * (E * 1000 - vx * B * 1e-3), f = std::hypot(fx, fy), v = std::hypot(vx, vy);
        if (v > 1e4) arrow(p, o, o + QPointF(vx, -vy) / v * qMin(110.0, 25 + v * 5e-6), cS, 4, "v");
        if (f > 1) arrow(p, o, o + QPointF(fx, -fy) / f * qMin(110.0, 25 + f * 0.004), cN, 4, "F");
        p.setPen(QPen(Qt::white, 2)); p.setBrush(sign ? cN : cS); p.drawEllipse(o, 14, 14); text(p, QRectF(o - QPointF(14, 15), QSizeF(28, 28)), sign ? "+" : "−", 20, Qt::white, true);
        text(p, QRectF(0, 508, W, 24), L("Ralenti environ 100 millions de fois. Cercle avec un point : B vient vers vous."), 15, cGrey);
    }
    void plot(Plot &q) const override { q.begin(L("Temps (ns)"), "|v| (×10⁶ m/s)"); q.add(L("Vitesse"), cS, sp.pts); q.yMin(2); }
    QVector<Readout> read() const override
    {
        const double b = std::abs(B) * 1e-3; const bool m = b > 1e-5; return {{"B", num(B, 1) + " mT"}, {"E", num(E, 1) + " kV/m"}, {L("Rayon m·v/(q·B)"), m && E < 0.05 ? num(v0 * 1e6 / (qm * b) * 100, 2) + " cm" : QString("-")}, {L("Période"), m ? num(2 * PI / (qm * b) * 1e9, 1) + " ns" : QString("-")}, {L("Dérive E/B"), m && E > 0.05 ? num(E * 1000 / b / 1e6, 2) + " ×10⁶ m/s" : QString("-")}};
    }
    QString help() const override
    {
        return L("Avec B seul, la force reste perpendiculaire à la vitesse : la particule tourne en cercle et <b>sa vitesse ne change pas</b>.<br><br>"
                 "Doublez la vitesse : le rayon double, mais la période reste la même. Changez le signe de la charge : elle tourne dans l'autre sens.<br><br>Ajoutez E : le cercle dérive à la vitesse E/B, dans le même sens pour les deux charges.<br><br>"
                 "<b>Formules</b><br>F = q·(E + v ∧ B)<br>r = m·v/(q·B)<br>T = 2π·m/(q·B)");
    }
};

// =================================================================== spire tournante (alternateur)
class SpinExp : public Experiment
{
    double B = 0.2, f = 0.5, N = 100, th = 0.6, t = 0; bool turning = true; Trace a{6}, b{6}; double w = 0; int drag = 0; static constexpr double S = 0.01; double prev = 0;
    double phiMax() const { return N * B * S; }
public:
    void build(Controls &c) override { c.slider(L("Champ B"), &B, 0, 1, 0.05, "T", 2); c.slider(L("Tours par seconde"), &f, 0, 3, 0.1, "", 1); c.slider(L("Nombre de spires"), &N, 1, 500, 1, "", 0); c.check(L("Faire tourner la spire"), &turning); }
    void step(double dt) override
    {
        if (!drag) { if (turning) th += 2 * PI * f * dt; w = turning ? 2 * PI * f : 0; } else { w += ((th - prev) / qMax(dt, 1e-3) - w) * 0.4; }
        prev = th; t += dt; a.push(t, phiMax() * std::cos(th) * 1000); b.push(t, phiMax() * w * std::sin(th) * 1000);
    }
    void draw(QPainter &p) override
    {
        const QPointF c(500, 260); magnet(p, QRectF(-120, 160, 300, 200), true); magnet(p, QRectF(820, 160, 300, 200), true);
        for (int i = 0; i < 5; ++i) if (B > 0.01) arrow(p, QPointF(200, 180 + 40 * i), QPointF(800, 180 + 40 * i), QColor(150, 200, 172), 1.5 + 2 * B);
        text(p, QRectF(205, 150, 30, 24), "B", 18, cB, true);
        const QPointF n(std::cos(th), -std::sin(th)), s(-n.y(), n.x()); wire(p, {c - s * 120, c + s * 120}, cCu.darker(140), 12); wire(p, {c - s * 120, c + s * 120}, cCu.lighter(115), 6);
        const double e = w * std::sin(th) * B; if (std::abs(e) > 0.01) { inOut(p, c + s * 120, 13, e < 0, cI); inOut(p, c - s * 120, 13, e > 0, cI); } else { p.setPen(QPen(cInk, 2)); p.setBrush(cCu); p.drawEllipse(c + s * 120, 12, 12); p.drawEllipse(c - s * 120, 12, 12); }
        arrow(p, c, c + n * 95, cF, 4, "n"); const double an = std::fmod(std::fmod(th * 180 / PI, 360) + 360, 360); p.setPen(QPen(cF, 2)); p.setBrush(Qt::NoBrush); p.drawArc(QRectF(c.x() - 40, c.y() - 40, 80, 80), 0, int(an * 16)); text(p, QRectF(c.x() - 60, 400, 120, 24), "θ = " + num(an, 0) + "°", 17, cF, true);
        meter(p, QRectF(220, 430, 200, 96), L("Flux Φ"), num(phiMax() * std::cos(th) * 1000, 0) + " mWb"); meter(p, QRectF(580, 430, 200, 96), L("f.é.m. e"), num(phiMax() * w * std::sin(th) * 1000, 0) + " mV");
        text(p, QRectF(0, 20, W, 24), L("Spire vue par la tranche. Vous pouvez la tourner à la souris."), 15, cGrey);
    }
    bool press(const QPointF &q) override { if (QLineF(q, QPointF(500, 260)).length() > 150) return false; drag = 1; turning = false; move(q); prev = th; w = 0; return true; }
    void move(const QPointF &q) override { const double g = std::atan2(q.x() - 500, q.y() - 260); double d = std::fmod(g - th, PI); if (d > PI / 2) d -= PI; if (d < -PI / 2) d += PI; th += d; }
    void release() override { drag = 0; }
    void plot(Plot &q) const override { q.begin(L("Temps (s)"), "Φ (mWb), e (mV)"); q.add("Φ", cB, a.pts); q.add("e", cF, b.pts); q.yMin(1); q.xRange(qMax(0.0, t - 6), qMax(6.0, t)); }
    QVector<Readout> read() const override { return {{"Φ", num(phiMax() * std::cos(th) * 1000, 1) + " mWb"}, {"e", num(phiMax() * w * std::sin(th) * 1000, 0) + " mV"}, {L("e maximale"), num(phiMax() * 2 * PI * f * 1000, 0) + " mV"}, {L("Fréquence"), num(f, 1) + " Hz"}}; }
    QString help() const override
    {
        return L("C'est le principe de l'<b>alternateur</b>. Quand le flux est maximal, il ne varie plus : la f.é.m. est nulle. Quand le flux passe par zéro, il varie le plus vite : la f.é.m. est maximale.<br><br>"
                 "Doublez la vitesse : la fréquence et l'amplitude de e doublent, mais pas le flux.<br><br><b>Formules</b><br>Φ = N·B·S·cos θ<br>e = −dΦ/dt = N·B·S·ω·sin θ<br>Surface de la spire : 100 cm²");
    }
};

// =================================================================== théorème de Gauss
class GaussExp : public Experiment
{
    int kind = 0; double r = 1.5; static constexpr double R0 = 95; const QPointF c{420, 268};
    bool sphere() const { return kind < 2; }
    double inside(double x) const { return kind == 2 ? 1 : x >= 1 ? 1 : kind == 1 ? 0 : kind == 0 ? x * x * x : x * x; }  // charge intérieure / charge totale
    double E(double x) const { return inside(x) / (sphere() ? x * x : x); }
public:
    void build(Controls &q) override { q.combo(L("Objet chargé"), &kind, {L("Boule pleine"), L("Sphère creuse"), L("Fil infini"), L("Cylindre plein infini")}); q.slider(L("Rayon de la surface de Gauss r/R"), &r, 0.1, 2.6, 0.02, "", 2); }
    void draw(QPainter &p) override
    {
        p.setPen(QPen(cN, kind == 1 ? 17 : 2)); p.setBrush(kind == 1 ? QBrush(QColor(252, 250, 248)) : QBrush(QColor(250, 205, 190)));
        if (kind == 2) { p.setBrush(cN); p.drawEllipse(c, 7, 7); } else p.drawEllipse(c, R0, R0);
        const double g = r * R0;
        auto plus = [&](const QPointF &o) { const bool in = QLineF(o, c).length() < g; text(p, QRectF(o - QPointF(10, 11), QSizeF(20, 20)), "+", 17, kind == 1 ? QColor(Qt::white) : in ? cN : QColor(215, 150, 135), true); };
        if (kind == 1) for (int i = 0; i < 20; ++i) plus(c + QPointF(std::cos(i * PI / 10), std::sin(i * PI / 10)) * (R0 - 1) * 1.0);
        else if (kind != 2) for (int i = 0; i < 46; ++i) { const double a = i * 2.39996, s = R0 * 0.94 * std::sqrt((i + 0.5) / 46); plus(c + QPointF(std::cos(a), std::sin(a)) * s); }
        p.setBrush(QColor(142, 68, 173, 22)); p.setPen(QPen(cF, 2.5, Qt::DashLine)); p.drawEllipse(c, g, g);
        const double e = E(r); if (e > 0.01) for (int i = 0; i < 12; ++i) { const QPointF u(std::cos(i * PI / 6), std::sin(i * PI / 6)); arrow(p, c + u * g, c + u * (g + 14 + qMin(110.0, 62 * e)), cB, 3, i == 11 ? "E" : ""); }
        text(p, QRectF(740, 90, 250, 26), sphere() ? L("Surface de Gauss : une sphère") : L("Surface de Gauss : un cylindre"), 15, cF, true);
        text(p, QRectF(740, 130, 250, 26), sphere() ? "E·4π·r² = Qint/ε0" : "E·2π·r·h = Qint/ε0", 19, cInk, true);
        meter(p, QRectF(780, 190, 180, 96), "Qint / Q", num(100 * inside(r), 0) + " %"); meter(p, QRectF(780, 310, 180, 96), "E / E(R)", num(e, 2));
        text(p, QRectF(0, 508, W, 24), sphere() ? L("Glissez la surface en pointillés.") : L("Objet vu en coupe. Glissez la surface en pointillés."), 15, cGrey);
    }
    bool press(const QPointF &q) override { const double d = QLineF(q, c).length(); if (d > 2.8 * R0) return false; move(q); return true; }
    void move(const QPointF &q) override { r = qBound(0.1, std::round(QLineF(q, c).length() / R0 * 50) / 50, 2.6); }
    void plot(Plot &q) const override
    {
        q.begin("r / R", "E / E(R)"); QVector<QPointF> v; for (int i = kind == 2 ? 30 : 1; i <= 260; ++i) { if (kind == 1 && i == 100) v << QPointF(0.9999, 0); v << QPointF(i / 100.0, E(i / 100.0)); }
        q.add("E", cB, v); q.vline(1, L("surface de l'objet")); if (E(r) <= 3.5) q.mark({r, E(r)}, cF); q.xRange(0, 2.6); q.yRange(0, kind == 2 ? 3.5 : 1.2);
    }
    QVector<Readout> read() const override { return {{"r / R", num(r, 2)}, {"Qint / Q", num(100 * inside(r), 1) + " %"}, {"E / E(R)", num(E(r), 3)}}; }
    QString help() const override
    {
        return L("Seules les charges <b>à l'intérieur</b> de la surface de Gauss comptent.<br><br>Dans la sphère creuse, Qint = 0 : le champ est nul. Dans la boule pleine, E augmente avec r.<br><br>Dehors, E diminue en 1/r² pour une sphère et en 1/r pour un fil ou un cylindre.<br><br>"
                 "<b>Formule</b><br>Flux de E à travers la surface = Qint/ε0<br>Pour le fil, R est une distance choisie comme référence.");
    }
};

void addFieldExperiments(std::vector<Entry> &v)
{
    const char *g = QT_TRANSLATE_NOOP("Em", "Champs, forces et induction");
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Aimants, boussole et lignes de champ"), mk<MagnetExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Champ d'une bobine"), mk<CoilExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Solénoïde et teslamètre"), mk<SolenoidExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Force de Lorentz"), mk<LorentzExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Spire tournante : flux et f.é.m."), mk<SpinExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Théorème de Gauss"), mk<GaussExp>()});
}

} // namespace em
