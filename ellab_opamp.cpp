// Laboratoire d'électronique : amplificateur opérationnel (montages, limites réelles, structure interne).
#include "ellab_core.h"

namespace em {

// =================================================================== montages
class OpampExp : public Experiment
{
    int kind = 2; double A1 = 0.5, A2 = 0.3, A3 = 0.2, R1 = 1, Rf = 9, Vcc = 12, t = 0, ph = 0;    // t en périodes du signal
    static constexpr double A0 = 2e5;
    double v1(double x) const { return A1 * std::sin(2 * PI * x); }
    double v2(double x) const { return A2 * std::sin(6 * PI * x); }
    double v3(double x) const { return A3 * std::sin(10 * PI * x); }
    double gain() const { return kind == 0 ? A0 : kind == 1 ? 1 : kind == 2 ? 1 + Rf / R1 : -Rf / R1; }
    double in(double x) const { return kind == 4 ? v1(x) + v2(x) + v3(x) : v1(x); }
    double outV(double x) const { return qBound(-Vcc, gain() * in(x), Vcc); }
    double vm(double x) const                                  // potentiel réel de l'entrée −
    {
        const double o = outV(x); switch (kind) { case 0: return 0; case 1: return o; case 2: return o * R1 / (R1 + Rf); case 3: return (v1(x) * Rf + o * R1) / (R1 + Rf); default: return (in(x) / R1 + o / Rf) / (3 / R1 + 1 / Rf); }
    }
    double vp(double x) const { return kind < 3 ? v1(x) : 0; }
    bool sat(double x) const { return std::abs(gain() * in(x)) > Vcc; }
public:
    void build(Controls &c) override
    {
        c.combo(L("Montage"), &kind, {L("Comparateur (sans rebouclage)"), L("Suiveur"), L("Amplificateur non inverseur"), L("Amplificateur inverseur"), L("Sommateur inverseur")});
        c.slider(L("Amplitude de Vin (V1)"), &A1, 0, 3, 0.05, "V", 2); c.slider(L("Résistance R1"), &R1, 1, 20, 0.5, "kΩ", 1); c.slider(L("Résistance Rf"), &Rf, 1, 100, 1, "kΩ", 0); c.slider(L("Alimentation ±Vcc"), &Vcc, 5, 15, 1, "V", 0); c.slider(L("Amplitude de V2 (sommateur)"), &A2, 0, 3, 0.05, "V", 2); c.slider(L("Amplitude de V3 (sommateur)"), &A3, 0, 3, 0.05, "V", 2);
    }
    void step(double dt) override { t += dt * 0.35; const double o = outV(t); ph += dt * 130 * (kind == 2 || kind == 1 ? 1 : -1) * o / Vcc; }
    void draw(QPainter &p) override
    {
        const QPointF c(460, 230), m(400, 200), q(400, 260), o(530, 230); const double o1 = outV(t); const bool s = sat(t);
        wire(p, QPolygonF({o, {650, 230}})); p.setPen(QPen(cInk, 2)); p.setBrush(Qt::white); p.drawEllipse(QPointF(650, 230), 5, 5); label(p, {656, 200}, "Vout", 17, cHot, true); label(p, {656, 262}, num(o1) + " V", 18, cHot, true);
        auto input = [&](const QPointF &a, const QString &n, double v) { p.setPen(QPen(cInk, 2)); p.setBrush(Qt::white); p.drawEllipse(a, 5, 5); text(p, QRectF(a.x() - 118, a.y() - 22, 106, 22), n, 16, cVolt, true, Qt::AlignRight | Qt::AlignVCenter); text(p, QRectF(a.x() - 118, a.y() - 1, 106, 20), num(v) + " V", 14, cVolt, false, Qt::AlignRight | Qt::AlignVCenter); };
        if (kind) {                                            // rebouclage de la sortie sur l'entrée −
            const double top = kind == 4 ? 50 : 100, x = kind == 4 ? 330 : 350; const QPolygonF back({{590, 230}, {590, top}, {x, top}, {x, 200}, m});
            wire(p, back, cOn); if (kind > 1) resistor(p, QRectF(420, top - 14, 90, 28), "Rf"); dot(p, {590, 230}, cOn); dot(p, {x, 200}, cOn); if (kind > 1) flow(p, QPolygonF({{590, 230}, {590, top}, {x, top}, {x, 200}}), ph);
        }
        if (kind == 0) { wire(p, QPolygonF({m, {340, 200}, {340, 300}})); ground(p, {340, 300}); }
        if (kind == 2) { wire(p, QPolygonF({{350, 200}, {210, 200}, {210, 290}})); resistor(p, QRectF(240, 186, 80, 28), "R1"); ground(p, {210, 290}); }
        if (kind < 3) { wire(p, QPolygonF({q, {380, 260}, {380, 350}, {160, 350}})); input({160, 350}, "Vin", v1(t)); }
        else { wire(p, QPolygonF({q, {380, 260}, {380, 310}})); ground(p, {380, 310}); }
        if (kind == 3) { wire(p, QPolygonF({{160, 200}, {350, 200}})); resistor(p, QRectF(215, 186, 80, 28), "R1"); input({160, 200}, "Vin", v1(t)); }
        if (kind == 4) for (int k = 0; k < 3; ++k) { const double y = 100 + 100 * k; wire(p, QPolygonF({{160, y}, {330, y}, {330, 200}})); resistor(p, QRectF(205, y - 14, 80, 28), "R1"); input({160, y}, QString("V%1").arg(k + 1), k == 0 ? v1(t) : k == 1 ? v2(t) : v3(t)); }
        opamp(p, c, s ? QColor(255, 222, 218) : QColor(255, 248, 230)); label(p, {448, 160}, "+" + num(Vcc, 0) + " V", 13, cGrey); label(p, {448, 300}, "−" + num(Vcc, 0) + " V", 13, cGrey);
        // niveaux des deux entrées
        panel(p, QRectF(740, 40, 240, 330)); const double lim = qMax(0.5, qMax(A1, qMax(std::abs(vm(t)), std::abs(vp(t)))));
        for (int k = 0; k < 2; ++k) { const double v = k ? vm(t) : vp(t), x = 790 + 90 * k, h = 90 * qBound(-1.0, v / lim, 1.0); p.setPen(QPen(cGrey, 1.5)); p.setBrush(QColor(240, 243, 248)); p.drawRect(QRectF(x, 60, 50, 180)); p.setPen(Qt::NoPen); p.setBrush(k ? cF : cVolt); p.drawRect(QRectF(x, h > 0 ? 150 - h : 150, 50, std::abs(h))); label(p, {x + 25, 256}, k ? "V−" : "V+", 17, k ? cF : cVolt, true); }
        seg(p, {782, 150}, {938, 150}, cGrey, 1.5); label(p, {860, 292}, L("Écart V+ − V−"), 14, cGrey); const double e = vp(t) - vm(t); label(p, {860, 316}, std::abs(e) < 1e-4 ? "≈ 0" : si(e, "V"), 21, std::abs(e) < 1e-4 ? cOn : cHot, true);
        note(p, QRectF(746, 332, 228, 34), kind == 0 ? L("Il compare, c'est tout") : s ? L("Sortie saturée") : L("Court-circuit virtuel"), 15, kind && !s ? cOn : cHot, true);
        const QString w[5] = {L("Sans rebouclage, le gain de 200 000 envoie la sortie d'une butée à l'autre."), L("La sortie recopie l'entrée, mais peut fournir du courant : gain de 1."), L("La sortie s'ajuste pour que V− rejoigne V+. Seules les résistances fixent le gain."), L("L'entrée − reste à 0 V : c'est une masse virtuelle. Le signal est retourné."), L("Les courants des trois entrées s'ajoutent dans Rf : c'est le principe d'une table de mixage.")};
        note(p, QRectF(60, 430, 880, 60), kind && s ? L("Saturation : la sortie demandée est trop grande") : w[kind], 18, kind && s ? cHot : cInk, true);
    }
    QVector<Readout> read() const override
    {
        double a = 0, b = 0; for (int k = 0; k < 400; ++k) { a = qMax(a, std::abs(in(k / 400.0))); b = qMax(b, std::abs(outV(k / 400.0))); }
        return {{L("Gain prévu"), kind == 0 ? "200 000" : num(gain(), 2)}, {L("Entrée maximale"), num(a) + " V"}, {L("Sortie maximale"), num(b) + " V"}, {L("Gain mesuré"), kind && a > 1e-6 ? num((gain() < 0 ? -1 : 1) * b / a, 2) : "-"}, {L("État"), b >= Vcc - 1e-6 ? L("saturé") : L("linéaire")}};
    }
    void plot(Plot &q) const override
    {
        q.begin(L("Temps (en périodes)"), L("Tension (V)")); QVector<QPointF> a, b; const double t0 = qMax(0.0, t - 2.0); for (int k = 0; k <= 800; ++k) { const double x = t0 + k * 2.0 / 800; if (x > t + 1e-9) break; a << QPointF(x, in(x)); b << QPointF(x, outV(x)); }
        q.add(kind == 4 ? "V1 + V2 + V3" : "Vin", cVolt, a); q.add("Vout", cHot, b); q.xRange(t0, t0 + 2); q.yMin(1);
    }
    QString help() const override
    {
        return L("L'ampli op amplifie l'<b>écart</b> entre ses deux entrées, environ 200 000 fois. Seul, il ne sait que saturer.<br><br>En renvoyant la sortie sur l'entrée −, elle se corrige toute seule : V− rejoint V+. Le gain ne dépend plus que des résistances.<br><br>Augmentez Vin ou Rf jusqu'à la saturation : V+ et V− se séparent.<br><br><b>Formules</b><br>Suiveur : G = 1<br>Non inverseur : G = 1 + Rf/R1<br>Inverseur : G = −Rf/R1<br>Sommateur : Vout = −Rf/R1·(V1 + V2 + V3)<br><i>Ici la sortie atteint ±Vcc. Un vrai 741 s'arrête 1 à 2 V avant.</i>");
    }
};

// =================================================================== limites d'un ampli op réel
class RealOpampExp : public Experiment
{
    static constexpr int N = 3000; static constexpr double Vmax = 13.5, Imax = 0.025;
    int chip = 0, wave = 0; double G = 10, f = 1000, A = 0.5, RL = 2000, u = 0; QVector<double> vi, vo; double ampl = 0; bool slew = false, curLim = false, clip = false;
    double gbw() const { return chip ? 3e6 : 1e6; } double sr() const { return chip ? 13e6 : 0.5e6; } double fc() const { return gbw() / G; }
    double vin(double x) const { const double s = std::sin(2 * PI * x); return wave ? (s >= 0 ? A : -A) : A * s; }
    void compute()
    {
        vi.resize(N); vo.resize(N); double v = 0; const double lim = qMin(Vmax, Imax * RL), h = 1 / f / N, a = 1 - std::exp(-2 * PI * fc() * h), dm = sr() * h; slew = false;
        const int turns = 4 + int(qMin(60.0, 1.5 * f / fc())); for (int k = 0; k < turns; ++k) for (int n = 0; n < N; ++n) { vi[n] = vin((n + 0.5) / N); const double d = (G * vi[n] - v) * a; if (k == turns - 1 && std::abs(d) > dm * 1.0001) slew = true; v = qBound(-lim, v + qBound(-dm, d, dm), lim); vo[n] = v; }
        ampl = 0; for (double x : vo) ampl = qMax(ampl, std::abs(x)); curLim = Imax * RL < Vmax && G * A > Imax * RL; clip = G * A > Vmax;
    }
public:
    RealOpampExp() { compute(); }
    void build(Controls &c) override
    {
        auto r = [this] { compute(); };
        c.combo(L("Ampli op"), &chip, {QChar(0x2066) + ("741 (1 MHz - " + num(0.5, 1) + " V/µs)") + QChar(0x2069), QChar(0x2066) + QString("TL081 (3 MHz - 13 V/µs)") + QChar(0x2069)}, r); c.combo(L("Signal"), &wave, {L("Sinus"), L("Carré")}, r); c.logSlider(L("Fréquence"), &f, 100, 1e6, "Hz", r); c.slider(L("Gain du montage"), &G, 1, 100, 1, "", 0, r); c.slider(L("Amplitude de Vin"), &A, 0.05, 2, 0.05, "V", 2, r); c.logSlider(L("Résistance de la charge"), &RL, 10, 1e4, "Ω", r);
    }
    void step(double dt) override { u = std::fmod(u + dt / 4, 1.0); }
    void draw(QPainter &p) override
    {
        const int n = qBound(0, int(u * N), N - 1); wire(p, QPolygonF({{190, 260}, {120, 260}})); wire(p, QPolygonF({{320, 230}, {440, 230}, {440, 270}})); wire(p, QPolygonF({{190, 200}, {160, 200}, {160, 120}, {370, 120}, {370, 230}}), cOn); resistor(p, QRectF(220, 106, 90, 28), "Rf"); wire(p, QPolygonF({{160, 200}, {50, 200}, {50, 206}})); resistor(p, QRectF(72, 186, 64, 28), "R1"); dot(p, {160, 200}, cOn); dot(p, {370, 230}, cOn);
        opamp(p, {250, 230}, slew || curLim || clip || f > fc() ? QColor(255, 222, 218) : QColor(255, 248, 230)); label(p, {240, 230}, chip ? "TL081" : "741", 16, cInk, true); label(p, {96, 260}, "Vin", 16, cVolt, true); label(p, {470, 216}, "Vout", 16, cHot, true); ground(p, {50, 204});
        resistor(p, QRectF(426, 270, 28, 70), L("Charge")); wire(p, QPolygonF({{440, 340}, {440, 356}})); ground(p, {440, 356}); label(p, {250, 330}, num(vo[n]) + " V", 26, cHot, true);
        const double want = G * A, slope = wave ? want * 2 * PI * fc() * 2 : 2 * PI * f * want / std::hypot(1.0, f / fc());
        gauge(p, QRectF(600, 60, 360, 22), L("Fréquence / bande passante"), f / fc(), si(f, "Hz") + " / " + si(fc(), "Hz")); gauge(p, QRectF(600, 150, 360, 22), L("Vitesse demandée / vitesse maximale"), slope / sr(), num(slope / 1e6) + " / " + num(sr() / 1e6, 1) + " V/µs");
        gauge(p, QRectF(600, 240, 360, 22), L("Courant demandé / courant maximal"), qMin(want, Vmax) / RL / Imax, si(qMin(want, Vmax) / RL, "A", 1) + " / 25 mA"); gauge(p, QRectF(600, 330, 360, 22), L("Tension demandée / tension maximale"), want / Vmax, num(want, 1) + " / " + num(Vmax, 1) + " V");
        const QString w = curLim ? L("Courant limité : la charge est trop petite") : clip ? L("Saturation : la sortie demandée est trop grande") : slew ? L("Trop rapide : la sortie ne monte plus qu'en ligne droite") : f > fc() ? L("Fréquence trop haute : le gain s'effondre") : L("Tout va bien : il se comporte comme un ampli op parfait");
        note(p, QRectF(60, 430, 880, 60), w, 20, curLim || clip || slew || f > fc() ? cHot : cOn, true);
    }
    QVector<Readout> read() const override { return {{"f", si(f, "Hz")}, {L("Sortie idéale"), num(G * A) + " V"}, {L("Sortie réelle"), num(ampl) + " V"}, {L("Gain réel"), num(ampl / A)}, {L("Bande passante"), si(fc(), "Hz")}, {L("Fréquence maximale à cette amplitude"), si(sr() / (2 * PI * qMin(G * A, Vmax)), "Hz")}}; }
    void plot(Plot &q) const override
    {
        const double T = 1e6 / f; const bool ms = T > 2000; const double k = ms ? T / 1000 : T; q.begin(ms ? L("Temps (ms)") : L("Temps (µs)"), L("Tension (V)")); QVector<QPointF> a, b;
        for (int r = 0; r < 2; ++r) for (int n = 0; n < N; n += 5) { const double x = k * (r + double(n) / N); a << QPointF(x, G * vi[n]); b << QPointF(x, vo[n]); }
        q.add(L("Idéale"), cOff.darker(110), a); q.add(L("Réelle"), cHot, b); q.xRange(0, 2 * k); const double m = 1.12 * qMin(qMax(G * A, 0.1), 20.0); q.yRange(-m, m); q.mark({k * u, vo[qBound(0, int(u * N), N - 1)]}, cI);
    }
    QString help() const override
    {
        return L("Partez de 1 kHz et montez la fréquence : la sortie devient un <b>triangle</b>, puis s'écrase. Un 741 ne peut pas varier plus vite que 0,5 V par microseconde : c'est le <b>slew rate</b>.<br><br>Prenez un petit signal (Vin = 0,05 V) : cette fois, c'est la bande passante qui limite. Gain × bande passante = 1 MHz.<br><br>Descendez la charge sous 200 Ω : le courant plafonne à 25 mA. Il faut alors un amplificateur de puissance.<br><br>Comparez avec le TL081.<br><br><b>Formules</b><br>Bande passante = 1 MHz/G<br>fmax = SR/(2π·Vmax)<br><i>Valeurs typiques, arrondies.</i>");
    }
};

// =================================================================== à l'intérieur de l'ampli op
class InsideOpampExp : public Experiment
{
    int stage = 0; double vd = 20, RL = 2, t = 0, ph = 0; bool autoS = true;    // vd en µV, RL en kΩ
    static constexpr double A0 = 2e5, I0 = 20e-6, VT = 0.025, Vmax = 13.5;
    double out() const { return qBound(-Vmax, A0 * vd * 1e-6, Vmax); }
    double dI() const { return I0 / 2 * std::tanh(vd * 1e-6 / (4 * VT)); }
public:
    void build(Controls &c) override
    {
        c.combo(L("Étage observé"), &stage, {L("Vue d'ensemble"), L("1. Entrée différentielle"), L("2. Étage de gain"), L("3. Étage de sortie")}); c.check(L("Faire varier l'écart tout seul"), &autoS); c.slider(L("Écart V+ − V−"), &vd, -100, 100, 1, "µV", 0, [this] { autoS = false; }); c.slider(L("Résistance de la charge"), &RL, 1, 20, 1, "kΩ", 0);
    }
    void step(double dt) override { if (autoS) { t += dt; vd = 60 * std::sin(2 * PI * t / 8); } ph += dt * 60; }
    void draw(QPainter &p) override
    {
        const double y0 = 40, y1 = 485, v = out(), k = v / Vmax, z = 0.85;       // z : échelle des transistors (bornes à ±12, ±38)
        if (stage) {
            QPainterPath a; a.addRoundedRect(stage == 1 ? QRectF(62, 52, 306, 421) : stage == 2 ? QRectF(372, 52, 278, 421) : QRectF(652, 52, 150, 421), 12, 12);
            if (stage == 3) { QPainterPath b; b.addRoundedRect(QRectF(568, 178, 120, 96), 12, 12); a = a.united(b); }
            p.setPen(QPen(cI, 2, Qt::DashLine)); p.setBrush(cPale); p.drawPath(a);
        }
        seg(p, {90, y0}, {800, y0}, cHot, 3.5); seg(p, {90, y1}, {800, y1}, cVolt, 3.5);
        text(p, QRectF(10, y0 - 12, 72, 24), "+15 V", 15, cHot, true, Qt::AlignRight | Qt::AlignVCenter); text(p, QRectF(10, y1 - 12, 72, 24), "−15 V", 15, cVolt, true, Qt::AlignRight | Qt::AlignVCenter);
        auto tr = [&](double x, double y, bool npn, double on, bool mirror, const QPointF &at, const char *n) {
            p.save(); p.translate(x, y); p.scale(z, z); bjt(p, {0, 0}, npn, on > 0 ? qBound(0.1, on, 1.0) : 0, mirror); p.restore(); label(p, at, n, 13, cGrey);
        };
        auto res = [&](double x, double y, double lx, const char *n) { resistor(p, QRectF(x - 11, y, 22, 54), "", true); label(p, {lx, y + 27}, n, 13, cGrey); };
        auto bias = [&](const QPointF &c) { p.setPen(QPen(cInk, 2)); p.setBrush(Qt::white); p.drawEllipse(c, 5, 5); };

        // étage 1 : Q1/Q2 comparent, Q3/Q4 transmettent, Q5/Q6 (miroir) font la différence
        for (double x : {150.0, 290.0}) { seg(p, {x, y0}, {x, 72}); seg(p, {x, 148}, {x, 177}); seg(p, {x, 253}, {x, 292}); seg(p, {x, 368}, {x, y1}); }
        seg(p, {200, 215}, {240, 215}); seg(p, {220, 215}, {220, 172}); bias({220, 167}); label(p, {220, 150}, L("polarisation"), 12, cGrey);
        seg(p, {200, 330}, {240, 330}); wire(p, QPolygonF({{150, 272}, {220, 272}, {220, 330}})); dot(p, {220, 215}); dot(p, {150, 272}); dot(p, {220, 330});
        const double b = dI() / (I0 / 2) * 500, i1 = 0.5 + b, i2 = 0.5 - b;
        tr(138, 110, true, i1, false, {106, 78}, "Q1"); tr(302, 110, true, i2, true, {334, 78}, "Q2");
        tr(162, 215, false, i1, true, {115, 215}, "Q3"); tr(278, 215, false, i2, false, {325, 215}, "Q4");
        tr(162, 330, true, i1, true, {115, 330}, "Q5"); tr(278, 330, true, i1, false, {325, 330}, "Q6");
        label(p, {83, 110}, "V+", 17, cVolt, true); label(p, {354, 110}, "V−", 17, cF, true);

        // étage 2 : Q16 puis Q17, chargés par Q13 ; C1 assure la stabilité
        const double g2 = 0.5 - 0.35 * k;
        seg(p, {290, 272}, {422, 272}); dot(p, {290, 272}); seg(p, {472, y0}, {472, 234}); seg(p, {472, 310}, {472, 390}); seg(p, {472, 444}, {472, y1}); seg(p, {472, 345}, {550, 345}); dot(p, {472, 345});
        seg(p, {600, y0}, {600, 62}); seg(p, {600, 138}, {600, 190}); seg(p, {600, 262}, {600, 307}); seg(p, {600, 383}, {600, 400}); seg(p, {600, 454}, {600, y1}); seg(p, {545, 100}, {552, 100}); bias({540, 100});
        wire(p, QPolygonF({{392, 272}, {392, 228}})); wire(p, QPolygonF({{392, 212}, {392, 160}, {600, 160}})); capacitor(p, {392, 220}, true); dot(p, {392, 272}); label(p, {438, 212}, "C1", 13, cGrey); label(p, {438, 229}, "30 pF", 13, cGrey);
        tr(460, 272, true, g2, false, {434, 312}, "Q16"); tr(588, 345, true, g2, false, {548, 378}, "Q17"); tr(588, 100, false, 0.5, false, {633, 100}, "Q13");
        res(472, 390, 440, "R12"); res(600, 400, 631, "R11");

        // étage 3 : Q14 pousse, Q20 tire ; Q18 et Q19 les gardent prêts
        wire(p, QPolygonF({{600, 160}, {664, 160}, {664, 110}, {690, 110}})); wire(p, QPolygonF({{600, 286}, {664, 286}, {664, 390}, {690, 390}})); dot(p, {600, 160}); dot(p, {600, 286});
        p.setPen(QPen(cInk, 2.5)); p.setBrush(Qt::white); p.drawRoundedRect(QRectF(578, 190, 44, 72), 7, 7); label(p, {600, 214}, "Q18", 13, cInk); label(p, {600, 238}, "Q19", 13, cInk);
        seg(p, {740, y0}, {740, 72}); seg(p, {740, 148}, {740, 166}); seg(p, {740, 220}, {740, 280}); seg(p, {740, 334}, {740, 352}); seg(p, {740, 428}, {740, y1});
        tr(728, 110, true, k > 0.01 ? 0.3 + 0.7 * k : 0, false, {776, 110}, "Q14"); tr(728, 390, false, k < -0.01 ? 0.3 - 0.7 * k : 0, false, {776, 390}, "Q20");
        res(740, 166, 772, "R9"); res(740, 280, 772, "R10");
        wire(p, QPolygonF({{740, 250}, {890, 250}, {890, 290}})); dot(p, {740, 250}); resistor(p, QRectF(876, 290, 28, 80), "", true); text(p, QRectF(909, 318, 80, 24), L("Charge"), 14, cInk, false, Qt::AlignLeft | Qt::AlignVCenter); wire(p, QPolygonF({{890, 370}, {890, 390}})); ground(p, {890, 390});
        label(p, {890, 222}, num(v, 1) + " V", 24, cHot, true); label(p, {890, 194}, "Vout", 15, cGrey);
        if (k > 0.01) flow(p, QPolygonF({{740, y0}, {740, 250}, {890, 250}, {890, 388}}), ph * (1 + 2 * k));
        if (k < -0.01) flow(p, QPolygonF({{890, 388}, {890, 250}, {740, 250}, {740, y1}}), ph * (1 - 2 * k));
        const QString w[4] = {L("Trois étages : comparer les entrées, amplifier l'écart, puis fournir le courant."), L("Q1 et Q2 comparent les entrées. Q3 à Q6 ne gardent que la différence et l'envoient vers Q16."), L("Q16 et Q17 amplifient, avec Q13 comme charge. C1 évite les oscillations, mais ralentit la sortie."), k > 0.01 ? L("Sortie positive : Q14 pousse le courant vers la charge.") : k < -0.01 ? L("Sortie négative : Q20 tire le courant depuis la charge.") : L("Sortie à 0 V : aucun courant dans la charge.")};
        note(p, QRectF(60, 488, 880, 44), w[stage], 17, cInk, true);
    }
    QVector<Readout> read() const override { return {{L("Écart V+ − V−"), num(vd, 0) + " µV"}, {L("Déséquilibre Q1 − Q2"), si(2 * dI(), "A", 1)}, {"Vout", num(out()) + " V"}, {L("Courant de charge"), si(out() / (RL * 1000), "A")}, {L("Transistor actif"), out() > 0.1 ? "Q14" : out() < -0.1 ? "Q20" : "-"}}; }
    void plot(Plot &q) const override { q.begin(L("Écart V+ − V− (µV)"), "Vout (V)"); QVector<QPointF> a; for (int i = -100; i <= 100; ++i) a << QPointF(i, qBound(-Vmax, A0 * i * 1e-6, Vmax)); q.add(QString(), cHot, a); q.xRange(-100, 100); q.yRange(-16, 16); q.mark({vd, out()}, cI); }
    QString help() const override
    {
        return L("Ce schéma reprend les transistors principaux d'un <b>741</b>, avec leurs numéros habituels. Les circuits de polarisation et de protection ne sont pas dessinés.<br><br>Observez la courbe : 67 µV d'écart suffisent pour saturer la sortie. Voilà pourquoi on reboucle toujours la sortie pour amplifier.<br><br>Suivez la sortie : Q14 travaille pour les tensions positives, Q20 pour les négatives. Q18 et Q19 évitent un trou au passage par zéro.<br><br><b>Formules</b><br>Vout = 200 000·(V+ − V−)<br>Slew rate ≈ I/C = 20 µA/30 pF ≈ 0,67 V/µs");
    }
};

void addOpampExperiments(std::vector<Entry> &v)
{
    static const char *g = QT_TRANSLATE_NOOP("Em", "Amplificateur opérationnel");
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Les cinq montages de base"), mk<OpampExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Limites d'un ampli op réel (741)"), mk<RealOpampExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "À l'intérieur de l'ampli op"), mk<InsideOpampExp>()});
}
} // namespace em
