// Laboratoire d'électronique : transistor, charge d'une bobine ou d'un condensateur, filtres.
#include "ellab_core.h"
#include <complex>

namespace em {
using cplx = std::complex<double>;

// =================================================================== transistor NPN
class NpnExp : public Experiment
{
    double vin = 2.2, rb = 22, beta = 100, rc = 1000, ph = 0, phB = 0, fan = 0, t = 0; bool sweep = false;
    static constexpr double Vcc = 9, Vbe = 0.7, Vsat = 0.2;
    double ib(double v) const { return qMax(0.0, (v - Vbe) / (rb * 1000)); }
    double icMax() const { return (Vcc - Vsat) / rc; }
    double ic(double v) const { return qMin(beta * ib(v), icMax()); }
    int state() const { return ib(vin) <= 0 ? 0 : beta * ib(vin) < icMax() ? 1 : 2; }
    QString stateName() const { return state() == 0 ? L("Bloqué") : state() == 1 ? L("Amplification") : L("Saturé"); }
public:
    void build(Controls &c) override
    {
        c.slider(L("Tension de commande Vin"), &vin, 0, 5, 0.05, "V", 2, [this] { sweep = false; }); c.check(L("Balayage automatique"), &sweep);
        c.slider(L("Résistance de base Rb"), &rb, 5, 100, 1, "kΩ", 0); c.slider(L("Gain en courant β"), &beta, 20, 300, 5, "", 0); c.slider(L("Résistance du moteur"), &rc, 100, 2000, 50, "Ω", 0);
    }
    void step(double dt) override
    {
        if (sweep) { t += dt; vin = 2.5 - 2.5 * std::cos(2 * PI * t / 12); }
        const double k = ic(vin) / icMax(); ph += dt * 150 * k; if (ib(vin) > 0) phB += dt * (12 + 40 * qMin(1.0, ib(vin) / 2e-4)); fan += dt * 14 * k;
    }
    void draw(QPainter &p) override
    {
        const int s = state(); const double k = ic(vin) / icMax();
        const QPolygonF main({{500, 231}, {500, 50}, {350, 50}, {350, 210}, {350, 300}, {350, 430}, {500, 430}, {500, 259}}), base({{90, 304}, {90, 255}, {291, 255}, {336, 255}, {350, 300}, {350, 430}, {90, 430}, {90, 356}});
        wire(p, QPolygonF({{500, 231}, {500, 50}, {350, 50}, {350, 210}}), cHot); wire(p, QPolygonF({{350, 300}, {350, 430}, {500, 430}, {500, 259}})); wire(p, QPolygonF({{90, 304}, {90, 255}, {291, 255}})); wire(p, QPolygonF({{350, 430}, {90, 430}, {90, 356}}));
        battery(p, {500, 245}, "9 V"); acSource(p, {90, 330}); text(p, QRectF(122, 318, 90, 24), "Vin", 16, cInk, true, Qt::AlignLeft | Qt::AlignVCenter);
        resistor(p, QRectF(165, 243, 80, 24), "Rb"); bjt(p, {336, 255}, true, k); ground(p, {220, 430}); dot(p, {350, 430});
        if (k > 0) flow(p, main, ph);
        if (ib(vin) > 0) flow(p, base, phB, cVolt);
        p.setPen(QPen(cInk, 2.5)); p.setBrush(Qt::white); p.drawEllipse(QPointF(350, 125), 36, 36);
        p.save(); p.translate(350, 125); p.rotate(fan * 57.3); p.setPen(Qt::NoPen); p.setBrush(QColor(110, 165, 235));
        for (int i = 0; i < 4; ++i) { p.rotate(90); p.drawEllipse(QRectF(2, -8, 26, 16)); } p.restore(); dot(p, {350, 125});
        text(p, QRectF(200, 114, 106, 22), L("Moteur"), 15, cInk, false, Qt::AlignRight | Qt::AlignVCenter);
        text(p, QRectF(374, 186, 110, 22), L("Collecteur"), 13, cGrey, false, Qt::AlignLeft | Qt::AlignVCenter); text(p, QRectF(374, 300, 110, 22), L("Émetteur"), 13, cGrey, false, Qt::AlignLeft | Qt::AlignVCenter); label(p, {272, 282}, L("Base"), 13, cGrey);
        // intérieur du transistor
        label(p, {790, 118}, L("À l'intérieur du transistor"), 16, cInk, true);
        const QRectF e(620, 160, 130, 130), b(750, 160, 50, 130), c(800, 160, 170, 130);
        p.setPen(QPen(cInk, 2)); p.setBrush(QColor(206, 232, 218)); p.drawRect(e); p.drawRect(c); p.setBrush(QColor(248, 218, 160)); p.drawRect(b);
        label(p, {685, 308}, L("Émetteur (N)"), 13); label(p, {775, 146}, L("Base (P)"), 13); label(p, {885, 308}, L("Collecteur (N)"), 13);
        const int n = s == 0 ? 0 : 6 + int(26 * k);
        p.setPen(Qt::NoPen);
        for (int i = 0; i < n; ++i) {                          // électrons : de l'émetteur vers le collecteur
            const double u = std::fmod(ph * 0.004 + i * 0.61803, 1.0), y = 175 + 100 * std::fmod(std::abs(std::sin(i * 12.9898 + 1.0) * 43758.5453), 1.0) + 5 * std::sin(u * 20 + i);
            p.setBrush(cOn); p.drawEllipse(QPointF(626 + u * 338, y), 4, 4);
        }
        if (s) for (int i = 0; i < 2; ++i) { const double u = std::fmod(phB * 0.006 + i * 0.5, 1.0); p.setBrush(cVolt); p.drawEllipse(u < 0.7 ? QPointF(630 + u * 200, 200) : QPointF(770, 200 - (u - 0.7) * 130), 4, 4); }
        if (!s) {
            p.setBrush(cOn); for (int i = 0; i < 12; ++i) p.drawEllipse(QPointF(634 + std::fmod(i * 37.0, 100.0), 174 + std::fmod(i * 59.0, 104.0)), 4, 4);
            p.setPen(QPen(cHot, 4, Qt::DashLine)); p.drawLine(QPointF(750, 156), QPointF(750, 294));
        }
        const QColor sc = s == 0 ? cGrey : s == 1 ? cOn : cHot; p.setPen(Qt::NoPen); p.setBrush(sc); p.drawRoundedRect(QRectF(690, 40, 200, 40), 20, 20); label(p, {790, 60}, stateName(), 18, Qt::white, true);
        note(p, QRectF(610, 335, 370, 60), s == 0 ? L("La barrière de la jonction arrête les électrons : il faut environ 0,7 V sur la base.") : s == 1 ? L("Environ 1 électron sur %1 ressort par la base.").arg(num(beta + 1, 0)) : L("Le transistor laisse passer tout ce que le moteur peut prendre."), 15, sc);
        note(p, QRectF(560, 480, 420, 44), L("Dans les fils, les points montrent le sens conventionnel du courant, opposé à celui des électrons."), 13, cGrey);
    }
    QVector<Readout> read() const override { return {{"Vin", num(vin) + " V"}, {"Ib", si(ib(vin), "A", 1)}, {"Ic", si(ic(vin), "A", 2)}, {"Vce", num(ib(vin) > 0 ? Vcc - rc * ic(vin) : Vcc) + " V"}, {L("État"), stateName()}}; }
    void plot(Plot &q) const override
    {
        q.begin("Vin (V)", "Ic (mA)"); QVector<QPointF> v; for (int i = 0; i <= 200; ++i) v << QPointF(i * 0.025, ic(i * 0.025) * 1000);
        q.add("Ic", cOn, v); q.mark({vin, ic(vin) * 1000}, cHot); q.vline(Vbe, num(Vbe, 1) + " V"); q.xRange(0, 5);
    }
    QString help() const override
    {
        return L("Montez Vin lentement. Sous 0,7 V, rien ne passe : le transistor est <b>bloqué</b>.<br><br>Ensuite, un petit courant de base commande un courant 100 fois plus grand : c'est l'<b>amplification</b>.<br><br>Plus haut, Ic ne monte plus : le transistor est <b>saturé</b>. En commutation, on passe directement de bloqué à saturé.<br><br><b>Formules</b><br>Ib = (Vin − 0,7)/Rb<br>Ic = β·Ib, limité à (9 − 0,2)/R<br>Vce = 9 − R·Ic");
    }
};

// =================================================================== charge et décharge
class TransientExp : public Experiment
{
    int kind = 0; double R = 6, Lm = 300, C = 1000, x = 0, t = 0, ph = 0, since = 0; bool on = true, autoSw = true; Trace a{10}, b{10};
    static constexpr double E = 12;
    double tau() const { return kind ? R * C * 1e-6 : Lm * 1e-3 / R; }   // secondes
    double cur() const { return kind ? ((on ? E : 0) - x * E) / R : x * E / R; }
    double el() const { return kind ? x * E : (on ? E : 0) - x * E; }     // tension aux bornes de la bobine ou du condensateur
    double energy() const { return kind ? 0.5 * C * 1e-6 * x * x * E * E : 0.5 * Lm * 1e-3 * cur() * cur(); }
    double energyMax() const { return kind ? 0.5 * C * 1e-6 * E * E : 0.5 * Lm * 1e-3 * E * E / R / R; }
    void restart() { x = 0; t = since = 0; a.clear(); b.clear(); }
    void toggle() { on = !on; since = 0; }
public:
    void build(Controls &c) override
    {
        auto r = [this] { restart(); };
        c.combo(L("Composant"), &kind, {L("Bobine (circuit RL)"), L("Condensateur (circuit RC)")}, r); c.button(L("Basculer l'interrupteur"), [this] { autoSw = false; toggle(); }); c.check(L("Basculer tout seul"), &autoSw);
        c.slider(L("Résistance R"), &R, 1, 50, 1, "Ω", 0, r); c.slider(L("Inductance L"), &Lm, 50, 1000, 10, "mH", 0, r); c.slider(L("Capacité C"), &C, 100, 5000, 100, "µF", 0, r);
    }
    void step(double dt) override
    {
        const double d = dt * 0.9; x = (on ? 1 : 0) + (x - (on ? 1 : 0)) * std::exp(-d); t += d; since += d; ph += dt * 150 * cur() * R / E;   // temps compté en τ
        a.push(t, cur() * R / E * 100); b.push(t, el() / E * 100); if (autoSw && since > 5) toggle();
    }
    void draw(QPainter &p) override
    {
        const double y0 = 90, y1 = 400;
        wire(p, QPolygonF({{100, 221}, {100, y0}, {180, y0}})); wire(p, QPolygonF({{260, y0}, {600, y0}, {600, kind ? 237.0 : 180.0}})); wire(p, QPolygonF({{600, kind ? 253.0 : 310.0}, {600, y1}, {100, y1}, {100, 249}})); wire(p, QPolygonF({{180, 160}, {180, y1}})); dot(p, {180, y1});
        battery(p, {100, 235}, "12 V"); resistor(p, QRectF(350, y0 - 14, 100, 28), "R");
        seg(p, {260, y0}, on ? QPointF(180, y0) : QPointF(180, 160), cOn, 5); for (const QPointF &q : {QPointF(180, y0), QPointF(180, 160), QPointF(260, y0)}) { p.setPen(QPen(cInk, 2)); p.setBrush(Qt::white); p.drawEllipse(q, 5, 5); }
        if (kind) {
            capacitor(p, {600, 245}, true); const int n = int(x * 5 + 0.5);
            for (int i = 0; i < n; ++i) { label(p, {585.0 + 8 * i - 1, 224}, "+", 15, cHot, true); label(p, {585.0 + 8 * i - 1, 265}, "−", 15, cVolt, true); }
            text(p, QRectF(634, 233, 40, 24), "C", 17, cInk, true, Qt::AlignLeft | Qt::AlignVCenter);
        } else { field(p, {600, 245}, 60, 90, x); inductor(p, {600, 180}, {600, 310}, 4); text(p, QRectF(528, 233, 40, 24), "L", 17, cInk, true, Qt::AlignRight | Qt::AlignVCenter); }
        if (std::abs(cur() * R / E) > 0.004) flow(p, on ? QPolygonF({{100, 221}, {100, y0}, {600, y0}, {600, y1}, {100, y1}, {100, 249}}) : QPolygonF({{180, y1}, {180, 160}, {260, y0}, {600, y0}, {600, y1}, {180, y1}}), ph);
        note(p, QRectF(60, 440, 640, 60), kind ? (on ? L("Le condensateur se remplit : sa tension monte, le courant diminue.") : L("Source débranchée : le condensateur se vide, le courant change de sens.")) : (on ? L("La bobine s'oppose au changement : le courant monte progressivement.") : L("Source débranchée : l'énergie de la bobine fait encore circuler le courant.")), 17, cInk, true);
        panel(p, QRectF(760, 60, 200, 400)); note(p, QRectF(770, 70, 180, 40), L("Énergie stockée"), 15, cInk, true);
        p.setPen(QPen(cGrey, 2)); p.setBrush(QColor(238, 241, 246)); p.drawRect(QRectF(825, 125, 70, 270)); const double h = 270 * qBound(0.0, energy() / energyMax(), 1.0); p.setPen(Qt::NoPen); p.setBrush(kind ? cVolt : cF); p.drawRect(QRectF(826, 395 - h, 68, h)); label(p, {860, 425}, si(energy(), "J", 1), 18, cInk, true);
    }
    QVector<Readout> read() const override { return {{"τ", si(tau(), "s", 1)}, {"t / τ", num(since, 1)}, {L("Courant"), si(cur(), "A")}, {kind ? "uC" : "uL", num(el()) + " V"}, {L("Énergie stockée"), si(energy(), "J", 1)}}; }
    void plot(Plot &q) const override
    {
        q.begin(L("Temps, compté en τ"), "%"); q.add(L("Courant"), cI, a.pts); q.add(kind ? "uC" : "uL", kind ? cVolt : cF, b.pts); const double e = qMax(10.0, t); q.xRange(e - 10, e); q.yRange(-110, 110);
    }
    QString help() const override
    {
        return L("Au bout d'une durée τ, on atteint <b>63 %</b> de la valeur finale. Au bout de 5τ, c'est presque terminé.<br><br>Dans la bobine, le courant ne peut pas sauter. Dans le condensateur, c'est la tension.<br><br>À l'ouverture, uL change de signe : sans chemin pour le courant, la tension deviendrait énorme. C'est pourquoi on ajoute une <b>diode de roue libre</b> près d'un relais ou d'un moteur.<br><br><b>Formules</b><br>τ = L/R ou τ = R·C<br>uL = L·di/dt et iC = C·du/dt<br>E = ½·L·i² ou E = ½·C·u²");
    }
};

// =================================================================== filtres : partie commune
class FilterBase : public Experiment
{
protected:
    double f = 1000, ph = 0; int view = 0;
    virtual cplx H(double fr) const = 0;
    virtual double f0() const = 0;
    static double dB(double g) { return 20 * std::log10(qMax(g, 1e-9)); }
    static double deg(cplx h) { return std::arg(h) * 180 / PI; }
    void viewCombo(Controls &c) { c.combo(L("Courbe affichée"), &view, {L("Gain (diagramme de Bode)"), L("Phase"), L("Oscilloscope")}); }
    void source(QPainter &p, double x, double top, double bot) const
    {
        wire(p, QPolygonF({{x, 224}, {x, top}})); wire(p, QPolygonF({{x, 276}, {x, bot}})); acSource(p, {x, 250}); text(p, QRectF(x - 80, 238, 46, 24), "Vin", 16, cVolt, true, Qt::AlignRight | Qt::AlignVCenter);
    }
    void output(QPainter &p, double x, double top, double bot) const
    {
        for (double y : {top, bot}) { p.setPen(QPen(cInk, 2)); p.setBrush(Qt::white); p.drawEllipse(QPointF(x, y), 5, 5); }
        arrow(p, {x, bot - 16}, {x, top + 16}, cHot, 3); text(p, QRectF(x + 8, 238, 60, 24), "Vout", 16, cHot, true, Qt::AlignLeft | Qt::AlignVCenter);
    }
    // ce que devient un composant à cette fréquence : fil, ordinaire ou coupure
    void equiv(QPainter &p, const QRectF &r, const QString &name, double z, double ref) const
    {
        panel(p, r); text(p, r.adjusted(14, 6, -14, 0), name + " = " + si(z, "Ω", 1), 16, cInk, true, Qt::AlignLeft | Qt::AlignTop);
        const double y = r.top() + 50, x = r.left() + 28; const int k = z > 5 * ref ? 1 : z < ref / 5 ? -1 : 0; const QColor c = k > 0 ? cHot : k < 0 ? cOn : cGrey;
        seg(p, {x, y}, {x + 24, y}, c, 4); seg(p, {x + 56, y}, {x + 80, y}, c, 4);
        if (k == 0) { p.setBrush(Qt::white); p.setPen(QPen(c, 3)); p.drawRect(QRectF(x + 24, y - 8, 32, 16)); } else seg(p, {x + 24, y}, k < 0 ? QPointF(x + 56, y) : QPointF(x + 52, y - 18), c, 4);
        text(p, QRectF(x + 92, y - 14, r.width() - 128, 28), k > 0 ? L("presque coupé") : k < 0 ? L("presque un fil") : L("intermédiaire"), 14, c, true, Qt::AlignLeft | Qt::AlignVCenter);
    }
    void bars(QPainter &p, const QRectF &r) const
    {
        const double g = std::abs(H(f)); panel(p, r);
        for (int i = 0; i < 2; ++i) {
            const double y = r.top() + 22 + 34 * i, w = (r.width() - 170) * (i ? qMin(1.0, g) : 1.0);
            text(p, QRectF(r.left() + 12, y - 11, 50, 22), i ? "Vout" : "Vin", 15, i ? cHot : cVolt, true, Qt::AlignLeft | Qt::AlignVCenter); p.setPen(Qt::NoPen); p.setBrush(i ? cHot : cVolt); p.drawRoundedRect(QRectF(r.left() + 66, y - 8, qMax(2.0, w), 16), 4, 4);
            text(p, QRectF(r.right() - 96, y - 11, 84, 22), num(i ? g * 100 : 100, 1) + " %", 15, cInk, true, Qt::AlignRight | Qt::AlignVCenter);
        }
    }
public:
    void step(double dt) override { ph += dt * 2 * PI * 0.5; }
    QVector<Readout> read() const override
    {
        const cplx h = H(f); return {{"f", si(f, "Hz")}, {resonant() ? "f0" : "fc", si(f0(), "Hz")}, {L("Gain Vout/Vin"), num(std::abs(h), 3)}, {L("Gain en décibels"), num(dB(std::abs(h)), 1) + " dB"}, {L("Déphasage"), num(deg(h), 0) + "°"}};
    }
    virtual bool resonant() const { return false; }
    void plot(Plot &q) const override
    {
        const cplx h = H(f);
        if (view == 2) {
            q.begin(L("Temps (en périodes)"), L("Tension (V)")); QVector<QPointF> a, b;
            for (int i = 0; i <= 300; ++i) { const double u = i / 100.0, w = 2 * PI * u; a << QPointF(u, std::sin(w)); b << QPointF(u, std::abs(h) * std::sin(w + std::arg(h))); }
            q.add("Vin", cVolt, a); q.add("Vout", cHot, b); q.yRange(-1.1, 1.1); q.xRange(0, 3); return;
        }
        q.begin(L("Fréquence (Hz)"), view ? L("Phase (°)") : L("Gain (dB)")); QVector<QPointF> v;
        for (int i = 0; i <= 400; ++i) { const double l = 1 + i * 5 / 400.0; const cplx z = H(std::pow(10, l)); v << QPointF(l, view ? deg(z) : dB(std::abs(z))); }
        q.add(QString(), view ? cF : cB, v); q.xLog(); q.xRange(1, 6); view ? q.yRange(-100, 100) : q.yRange(-60, 5);
        q.vline(std::log10(f0()), resonant() ? "f0" : L("fc : −3 dB")); q.mark({std::log10(f), view ? deg(h) : qMax(-60.0, dB(std::abs(h)))}, cHot);
    }
};

class RcFilterExp : public FilterBase
{
    int kind = 0; double R = 1000, C = 1e-7;
    double zc(double fr) const { return 1 / (2 * PI * fr * C); }
    cplx H(double fr) const override { const cplx u(0, 2 * PI * fr * R * C); return kind ? u / (1.0 + u) : 1.0 / (1.0 + u); }
    double f0() const override { return 1 / (2 * PI * R * C); }
public:
    void build(Controls &c) override
    {
        c.combo(L("Filtre"), &kind, {L("Résistance puis condensateur"), L("Condensateur puis résistance")}); c.logSlider(L("Fréquence"), &f, 10, 1e6, "Hz"); c.logSlider(L("Résistance R"), &R, 100, 1e5, "Ω"); c.logSlider(L("Capacité C"), &C, 1e-9, 1e-5, "F"); viewCombo(c);
    }
    void draw(QPainter &p) override
    {
        const double top = 120, bot = 400; source(p, 110, top, bot);
        wire(p, QPolygonF({{110, top}, {kind ? 272.0 : 230.0, top}})); wire(p, QPolygonF({{kind ? 288.0 : 330.0, top}, {600, top}})); wire(p, QPolygonF({{110, bot}, {600, bot}}));
        if (kind) { capacitor(p, {280, top}, false); label(p, {280, top - 40}, "C", 17, cInk, true); wire(p, QPolygonF({{450, top}, {450, 210}})); wire(p, QPolygonF({{450, 300}, {450, bot}})); resistor(p, QRectF(436, 210, 28, 90), "R"); }
        else { resistor(p, QRectF(230, top - 14, 100, 28), "R"); wire(p, QPolygonF({{450, top}, {450, 247}})); wire(p, QPolygonF({{450, 263}, {450, bot}})); capacitor(p, {450, 255}, true); text(p, QRectF(482, 243, 40, 24), "C", 17, cInk, true, Qt::AlignLeft | Qt::AlignVCenter); }
        dot(p, {450, top}); dot(p, {450, bot}); output(p, 600, top, bot);
        label(p, {830, 70}, L("À cette fréquence"), 16, cInk, true); equiv(p, QRectF(690, 95, 285, 86), "Zc", zc(f), R); bars(p, QRectF(690, 205, 285, 78));
        const double g = std::abs(H(f)); note(p, QRectF(690, 300, 285, 70), g > 0.95 ? L("Le signal passe") : g < 0.1 ? L("Le signal est presque supprimé") : L("Le signal est affaibli"), 18, g > 0.95 ? cOn : g < 0.1 ? cHot : cI, true);
        note(p, QRectF(60, 450, 600, 60), kind ? L("C'est un filtre passe-haut : il laisse passer les hautes fréquences.") : L("C'est un filtre passe-bas : il laisse passer les basses fréquences."), 17, cInk, true);
    }
    QString help() const override
    {
        return L("<b>Sans calcul</b> : à basse fréquence, le condensateur est un interrupteur ouvert. À haute fréquence, c'est un fil. Regardez alors si Vout suit Vin.<br><br>Réglez f sur fc : le gain vaut 0,707, soit −3 dB, et le déphasage 45°.<br><br>Loin de fc, le gain perd <b>20 dB par décade</b> : 10 fois moins chaque fois que la fréquence varie d'un facteur 10.<br><br><b>Formules</b><br>Zc = 1/(2π·f·C)<br>fc = 1/(2π·R·C)<br>GdB = 20·log(Vout/Vin)");
    }
};

class RlcFilterExp : public FilterBase
{
    double Rs = 1000, R = 1e4, Lh = 1e-2, C = 1e-7;
    double req() const { return R * Rs / (R + Rs); }
    cplx H(double fr) const override { const double w = 2 * PI * fr; const cplx y(1 / R, w * C - 1 / (w * Lh)); return 1.0 / (1.0 + Rs * y); }
    double f0() const override { return 1 / (2 * PI * std::sqrt(Lh * C)); }
    double Q() const { return req() * std::sqrt(C / Lh); }
public:
    RlcFilterExp() { f = 5000; }
    bool resonant() const override { return true; }
    void build(Controls &c) override
    {
        c.logSlider(L("Fréquence"), &f, 10, 1e6, "Hz"); c.button(L("Se placer à la résonance"), [this] { f = f0(); }); c.logSlider(L("Résistance de la source Rs"), &Rs, 100, 1e5, "Ω"); c.logSlider(L("Résistance R"), &R, 100, 1e6, "Ω"); c.logSlider(L("Inductance L"), &Lh, 1e-4, 1e-1, "H"); c.logSlider(L("Capacité C"), &C, 1e-9, 1e-6, "F"); viewCombo(c);
    }
    void draw(QPainter &p) override
    {
        const double top = 120, bot = 400; source(p, 90, top, bot); wire(p, QPolygonF({{90, top}, {150, top}})); wire(p, QPolygonF({{230, top}, {620, top}})); wire(p, QPolygonF({{90, bot}, {620, bot}})); resistor(p, QRectF(150, top - 14, 80, 28), "Rs");
        wire(p, QPolygonF({{310, top}, {310, 247}})); wire(p, QPolygonF({{310, 263}, {310, bot}})); capacitor(p, {310, 255}, true); text(p, QRectF(340, 243, 40, 24), "C", 17, cInk, true, Qt::AlignLeft | Qt::AlignVCenter);
        wire(p, QPolygonF({{420, top}, {420, 210}})); wire(p, QPolygonF({{420, 300}, {420, bot}})); resistor(p, QRectF(406, 210, 28, 90), "R");
        wire(p, QPolygonF({{520, top}, {520, 195}})); wire(p, QPolygonF({{520, 315}, {520, bot}})); inductor(p, {520, 195}, {520, 315}, 4); text(p, QRectF(546, 243, 40, 24), "L", 17, cInk, true, Qt::AlignLeft | Qt::AlignVCenter);
        for (double x : {310.0, 420.0, 520.0}) { dot(p, {x, top}); dot(p, {x, bot}); } output(p, 620, top, bot);
        const double w = 2 * PI * f; label(p, {840, 40}, L("À cette fréquence"), 16, cInk, true); equiv(p, QRectF(705, 60, 275, 86), "Zc", 1 / (w * C), req()); equiv(p, QRectF(705, 156, 275, 86), "ZL", w * Lh, req()); bars(p, QRectF(705, 256, 275, 78));
        const double q = f / f0(); note(p, QRectF(700, 345, 285, 80), std::abs(q - 1) < 0.03 ? L("Résonance : L et C se compensent, seule R reste") : q < 1 ? L("Trop bas : la bobine court-circuite la sortie") : L("Trop haut : le condensateur court-circuite la sortie"), 16, std::abs(q - 1) < 0.03 ? cOn : cHot, true);
        note(p, QRectF(60, 450, 620, 60), L("C'est un filtre passe-bande : il ne laisse passer que les fréquences proches de f0."), 17, cInk, true);
    }
    QVector<Readout> read() const override { auto v = FilterBase::read(); v << Readout{L("Facteur de qualité Q"), num(Q())} << Readout{L("Bande passante"), si(f0() / Q(), "Hz")}; return v; }
    QString help() const override
    {
        return L("Étudiez les deux extrêmes. À basse fréquence, la bobine est un fil : Vout = 0. À haute fréquence, c'est le condensateur : Vout = 0. Entre les deux, le signal passe.<br><br>Augmentez R et Rs : le pic devient plus étroit et Q augmente. C'est ainsi qu'une radio choisit une station.<br><br>Rs est nécessaire : avec une source parfaite branchée directement, Vout serait toujours égal à Vin.<br><br><b>Formules</b><br>f0 = 1/(2π·√(L·C))<br>Q = Req·√(C/L), avec Req = R en parallèle avec Rs<br>Bande passante = f0/Q");
    }
};

void addSignalExperiments(std::vector<Entry> &v)
{
    static const char *g1 = QT_TRANSLATE_NOOP("Em", "Composants"), *g2 = QT_TRANSLATE_NOOP("Em", "Filtres");
    v.push_back({g1, QT_TRANSLATE_NOOP("Em", "Transistor NPN"), mk<NpnExp>()});
    v.push_back({g1, QT_TRANSLATE_NOOP("Em", "Charge d'une bobine ou d'un condensateur"), mk<TransientExp>()});
    v.push_back({g2, QT_TRANSLATE_NOOP("Em", "Passe-bas ou passe-haut (RC)"), mk<RcFilterExp>()});
    v.push_back({g2, QT_TRANSLATE_NOOP("Em", "Passe-bande (RLC parallèle)"), mk<RlcFilterExp>()});
}
} // namespace em
