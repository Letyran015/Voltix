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
    double dI() const { return I0 / 2 * std::tanh(vd * 1e-6 / (2 * VT)); }
public:
    void build(Controls &c) override
    {
        c.combo(L("Étage observé"), &stage, {L("Vue d'ensemble"), L("1. Entrée différentielle"), L("2. Étage de gain"), L("3. Étage de sortie")}); c.check(L("Faire varier l'écart tout seul"), &autoS); c.slider(L("Écart V+ − V−"), &vd, -100, 100, 1, "µV", 0, [this] { autoS = false; }); c.slider(L("Résistance de la charge"), &RL, 1, 20, 1, "kΩ", 0);
    }
    void step(double dt) override { if (autoS) { t += dt; vd = 60 * std::sin(2 * PI * t / 8); } ph += dt * 60; }
    void draw(QPainter &p) override
    {
        const double y0 = 46, y1 = 470, v = out(), k = v / Vmax; const QRectF z[4] = {{}, {80, 58, 300, 400}, {392, 58, 186, 400}, {590, 58, 180, 400}};
        if (stage) { p.setPen(QPen(cI, 2, Qt::DashLine)); p.setBrush(cPale); p.drawRoundedRect(z[stage], 12, 12); }
        seg(p, {90, y0}, {800, y0}, cHot, 3.5); seg(p, {90, y1}, {800, y1}, cVolt, 3.5); text(p, QRectF(10, y0 - 12, 72, 24), "+15 V", 15, cHot, true, Qt::AlignRight | Qt::AlignVCenter); text(p, QRectF(10, y1 - 12, 72, 24), "−15 V", 15, cVolt, true, Qt::AlignRight | Qt::AlignVCenter);
        auto isrc = [&](const QPointF &c, const QString &n) { p.setPen(QPen(cInk, 2.5)); p.setBrush(Qt::white); p.drawEllipse(c, 21, 21); arrow(p, c + QPointF(0, -13), c + QPointF(0, 14), cI, 3); text(p, QRectF(c.x() + 26, c.y() - 11, 60, 22), n, 13, cGrey, false, Qt::AlignLeft | Qt::AlignVCenter); };
        // étage 1 : paire différentielle Q1/Q2, miroir Q3/Q4
        for (double x : {184.0, 296.0}) { wire(p, QPolygonF({{x, y0}, {x, 75}})); wire(p, QPolygonF({{x, 165}, {x, 215}})); wire(p, QPolygonF({{x, 305}, {x, 345}, {240, 345}, {240, 379}})); } wire(p, QPolygonF({{240, 421}, {240, y1}})); wire(p, QPolygonF({{240, 120}, {240, 182}, {184, 182}})); dot(p, {184, 182}); dot(p, {240, 345}); dot(p, {240, 120});
        const double b = dI() / (I0 / 2) * 250; bjt(p, {198, 120}, false, 0.5, true); bjt(p, {282, 120}, false, 0.5); bjt(p, {170, 260}, true, qBound(0.1, 0.5 - b, 1.0)); bjt(p, {310, 260}, true, qBound(0.1, 0.5 + b, 1.0), true); isrc({240, 400}, "20 µA");
        label(p, {112, 260}, "V−", 17, cF, true); wire(p, QPolygonF({{355, 260}, {364, 260}, {364, 285}})); label(p, {364, 298}, "V+", 17, cVolt, true); label(p, {154, 120}, "Q3", 13, cGrey); label(p, {332, 120}, "Q4", 13, cGrey); label(p, {150, 216}, "Q1", 13, cGrey); label(p, {334, 216}, "Q2", 13, cGrey);
        // étage 2 : Q5 et sa compensation
        wire(p, QPolygonF({{296, 192}, {412, 192}, {412, 130}, {445, 130}})); dot(p, {296, 192}); wire(p, QPolygonF({{412, 192}, {412, 226}, {447, 226}})); dot(p, {412, 192}); capacitor(p, {455, 226}, false); wire(p, QPolygonF({{463, 226}, {504, 226}})); label(p, {455, 262}, "30 pF", 13, cGrey);
        wire(p, QPolygonF({{504, y0}, {504, 85}})); wire(p, QPolygonF({{504, 175}, {504, 379}})); wire(p, QPolygonF({{504, 421}, {504, y1}})); bjt(p, {490, 130}, false, 0.5 + 0.4 * k); label(p, {540, 112}, "Q5", 13, cGrey); dot(p, {504, 226}); isrc({504, 400}, ""); diode(p, {504, 268}, 90, true, 0.8); diode(p, {504, 308}, 90, true, 0.8);
        // étage 3 : paire complémentaire Q6/Q7
        wire(p, QPolygonF({{504, 226}, {610, 226}, {610, 160}, {655, 160}})); wire(p, QPolygonF({{504, 345}, {610, 345}, {655, 345}})); dot(p, {504, 345}); wire(p, QPolygonF({{714, y0}, {714, 115}})); wire(p, QPolygonF({{714, 205}, {714, 300}})); wire(p, QPolygonF({{714, 390}, {714, y1}})); bjt(p, {700, 160}, true, k > 0.01 ? 0.3 + 0.7 * k : 0); bjt(p, {700, 345}, false, k < -0.01 ? 0.3 - 0.7 * k : 0); label(p, {640, 128}, "Q6", 13, cGrey); label(p, {640, 378}, "Q7", 13, cGrey);
        wire(p, QPolygonF({{714, 252}, {880, 252}, {880, 290}})); dot(p, {714, 252}); resistor(p, QRectF(866, 290, 28, 80), "", true); text(p, QRectF(900, 318, 80, 24), L("Charge"), 14, cInk, false, Qt::AlignLeft | Qt::AlignVCenter); wire(p, QPolygonF({{880, 370}, {880, 390}})); ground(p, {880, 390}); label(p, {880, 224}, num(v, 1) + " V", 24, cHot, true); label(p, {880, 196}, "Vout", 15, cGrey);
        if (k > 0.01) flow(p, QPolygonF({{714, y0}, {714, 252}, {880, 252}, {880, 388}}), ph * (1 + 2 * k));
        if (k < -0.01) flow(p, QPolygonF({{880, 388}, {880, 252}, {714, 252}, {714, y1}}), ph * (1 - 2 * k));
        const QString w[4] = {L("Trois étages : comparer les entrées, amplifier l'écart, puis fournir le courant."), L("Q1 et Q2 se partagent 20 µA. Le moindre écart entre V+ et V− déséquilibre le partage."), L("Q5 amplifie ce déséquilibre. Le condensateur de 30 pF évite les oscillations, mais ralentit la sortie."), k > 0.01 ? L("Sortie positive : Q6 pousse le courant vers la charge.") : k < -0.01 ? L("Sortie négative : Q7 tire le courant depuis la charge.") : L("Sortie à 0 V : aucun courant dans la charge.")};
        note(p, QRectF(60, 488, 880, 44), w[stage], 17, cInk, true);
    }
    QVector<Readout> read() const override { return {{L("Écart V+ − V−"), num(vd, 0) + " µV"}, {L("Déséquilibre Q2 − Q1"), si(2 * dI(), "A", 1)}, {"Vout", num(out()) + " V"}, {L("Courant de charge"), si(out() / (RL * 1000), "A")}, {L("Transistor actif"), out() > 0.1 ? "Q6" : out() < -0.1 ? "Q7" : "-"}}; }
    void plot(Plot &q) const override { q.begin(L("Écart V+ − V− (µV)"), "Vout (V)"); QVector<QPointF> a; for (int i = -100; i <= 100; ++i) a << QPointF(i, qBound(-Vmax, A0 * i * 1e-6, Vmax)); q.add(QString(), cHot, a); q.xRange(-100, 100); q.yRange(-16, 16); q.mark({vd, out()}, cI); }
    QString help() const override
    {
        return L("Un vrai 741 contient une vingtaine de transistors. Ce schéma <b>simplifié</b> garde les trois étages essentiels.<br><br>Observez la courbe : 67 µV d'écart suffisent pour saturer la sortie. Voilà pourquoi on reboucle toujours la sortie pour amplifier.<br><br>Suivez la sortie : Q6 travaille pour les tensions positives, Q7 pour les négatives. Les deux diodes évitent un trou au passage par zéro.<br><br><b>Formules</b><br>Vout = 200 000·(V+ − V−)<br>Slew rate ≈ I/C = 20 µA/30 pF ≈ 0,67 V/µs");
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
