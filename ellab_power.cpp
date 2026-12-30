// Laboratoire d'électronique : conversion d'énergie (pont en H, hacheur élévateur, chargeur de téléphone).
#include "ellab_core.h"

namespace em {

// =================================================================== pont en H
// Une période est calculée d'avance en régime établi ; un curseur la parcourt lentement.
class HBridgeExp : public Experiment
{
    static constexpr int N = 3600; static constexpr double V = 24;
    int mode = 0; double f = 50, m = 0.9, k = 15, R = 10, Lm = 20, u = 0, ph = 0; bool showTri = true;
    QVector<double> v, i, ref, tri; QVector<char> A, B; double thd = 0, i1 = 0;
    void compute()
    {
        v.resize(N); i.resize(N); ref.resize(N); tri.resize(N); A.resize(N); B.resize(N);
        for (int n = 0; n < N; ++n) {
            const double x = (n + 0.5) / N; ref[n] = m * std::sin(2 * PI * x); tri[n] = 2 / PI * std::asin(std::sin(2 * PI * std::round(k) * x));
            A[n] = mode ? ref[n] > tri[n] : x < 0.5; B[n] = mode ? -ref[n] > tri[n] : x >= 0.5; v[n] = V * (A[n] - B[n]);
        }
        const double T = 1 / f, a = std::exp(-T / N * R / (Lm * 1e-3)); double c = 0;
        for (int r = 0; r < 12; ++r) for (int n = 0; n < N; ++n) { c = v[n] / R + (c - v[n] / R) * a; i[n] = c; }
        double s = 0, co = 0, sq = 0; for (int n = 0; n < N; ++n) { const double w = 2 * PI * (n + 0.5) / N; s += i[n] * std::sin(w); co += i[n] * std::cos(w); sq += i[n] * i[n]; }
        i1 = 2 * std::hypot(s, co) / N; const double h1 = i1 * i1 / 2; thd = h1 > 1e-12 ? std::sqrt(qMax(0.0, sq / N - h1) / h1) : 0;
    }
    int at() const { return qBound(0, int(u * N), N - 1); }
public:
    HBridgeExp() { compute(); }
    void build(Controls &c) override
    {
        auto r = [this] { compute(); };
        c.combo(L("Commande"), &mode, {L("Onde carrée"), L("MLI : sinus comparé à un triangle")}, r); c.slider(L("Fréquence de sortie"), &f, 10, 100, 1, "Hz", 0, r); c.slider(L("Amplitude du sinus (MLI)"), &m, 0, 1, 0.05, "", 2, r);
        c.slider(L("Triangles par période (MLI)"), &k, 5, 41, 2, "", 0, r); c.slider(L("Résistance R"), &R, 2, 50, 1, "Ω", 0, r); c.slider(L("Inductance L"), &Lm, 0, 100, 1, "mH", 0, [this] { if (Lm < 0.01) Lm = 0.01; compute(); });
    }
    void step(double dt) override { u = std::fmod(u + dt / 9, 1.0); ph += dt * 170 * i[at()] * R / V; }
    void draw(QPainter &p) override
    {
        const int n = at(); const bool a = A[n], b = B[n]; const double c = i[n], ck = c * R / V;
        wire(p, QPolygonF({{90, 186}, {90, 50}, {650, 50}, {650, 90}})); wire(p, QPolygonF({{90, 214}, {90, 350}, {650, 350}, {650, 310}})); battery(p, {90, 200}, "24 V");
        for (double x : {300.0, 650.0}) { wire(p, QPolygonF({{x, 50}, {x, 90}})); wire(p, QPolygonF({{x, 150}, {x, 250}})); wire(p, QPolygonF({{x, 310}, {x, 350}})); }
        const bool on[4] = {a, !a, b, !b}; const double sx[4] = {300, 300, 650, 650}, sy[4] = {90, 250, 90, 250}; const bool dio[4] = {a && c < 0, !a && c > 0, b && c > 0, !b && c < 0};
        for (int s = 0; s < 4; ++s) {
            const double x = sx[s], y = sy[s]; wire(p, QPolygonF({{x, y - 8}, {x + 52, y - 8}, {x + 52, y + 68}, {x, y + 68}}), dio[s] && std::abs(ck) > 0.01 ? cOn : cGrey, 2.4); diode(p, {x + 52, y + 30}, -90, dio[s] && std::abs(ck) > 0.01, 0.95);
            switchV(p, {x, y}, {x, y + 60}, on[s]); text(p, QRectF(x - 62, y + 20, 36, 22), QString("S%1").arg(s + 1), 16, on[s] ? cOn : cGrey, true, Qt::AlignRight | Qt::AlignVCenter);
        }
        wire(p, QPolygonF({{300, 200}, {400, 200}})); resistor(p, QRectF(400, 187, 70, 26), "R"); wire(p, QPolygonF({{470, 200}, {490, 200}})); inductor(p, {490, 200}, {590, 200}, 4); label(p, {540, 164}, "L", 15); wire(p, QPolygonF({{590, 200}, {650, 200}}));
        dot(p, {300, 200}); dot(p, {650, 200}); label(p, {280, 200}, "A", 18, cInk, true); label(p, {672, 200}, "B", 18, cInk, true);
        const double yA = a ? 50 : 350, yB = b ? 50 : 350, dA = dio[a ? 0 : 1] ? 52 : 0, dB = dio[b ? 2 : 3] ? 52 : 0;
        if (std::abs(ck) > 0.01) {                             // chemin du courant, compté de A vers B
            QPolygonF q; if (yA != yB) q << QPointF(90, a ? 186 : 214) << QPointF(90, yA);
            else q << QPointF(650, yA);
            q << QPointF(300, yA); if (dA > 0) q << QPointF(300, a ? 82 : 318) << QPointF(352, a ? 82 : 318) << QPointF(352, a ? 158 : 242) << QPointF(300, a ? 158 : 242);
            q << QPointF(300, 200) << QPointF(650, 200); if (dB > 0) q << QPointF(650, b ? 158 : 242) << QPointF(702, b ? 158 : 242) << QPointF(702, b ? 82 : 318) << QPointF(650, b ? 82 : 318);
            q << QPointF(650, yB); if (yA != yB) q << QPointF(90, yB) << QPointF(90, b ? 186 : 214); flow(p, q, ph, ck > 0 ? cI : cF);
        }
        panel(p, QRectF(755, 40, 230, 310)); const QString st = a && !b ? "S1 + S4" : b && !a ? "S3 + S2" : a ? "S1 + S3" : "S2 + S4";
        label(p, {870, 66}, L("Interrupteurs fermés"), 15, cGrey); label(p, {870, 94}, st, 22, cOn, true); label(p, {870, 134}, L("Tension vAB"), 15, cGrey); label(p, {870, 162}, num(v[n], 0) + " V", 24, v[n] > 0 ? cI : v[n] < 0 ? cF : cGrey, true);
        label(p, {870, 202}, L("Courant"), 15, cGrey); label(p, {870, 230}, num(c) + " A", 24, c > 0 ? cI : cF, true);
        note(p, QRectF(765, 262, 210, 80), (dio[0] || dio[1] || dio[2] || dio[3]) && std::abs(ck) > 0.01 ? L("Le courant de la bobine passe par une diode") : v[n] == 0 ? L("Roue libre : la charge est court-circuitée") : L("La source alimente la charge"), 15, cInk);
        if (mode) {
            const QRectF r(90, 392, 780, 120); panel(p, r.adjusted(-10, -8, 10, 8)); QVector<double> mref = ref; for (double &x : mref) x = -x;
            spark(p, r, tri, -1.05, 1.05, cOff, 1.6); spark(p, r, mref, -1.05, 1.05, cF, 2); spark(p, r, ref, -1.05, 1.05, cI, 3); seg(p, {r.left() + u * r.width(), r.top() - 6}, {r.left() + u * r.width(), r.bottom() + 6}, cHot, 2);
            note(p, QRectF(886, 392, 110, 120), L("Le sinus dépasse le triangle : S1 se ferme"), 13, cGrey);
        } else note(p, QRectF(90, 400, 780, 90), L("Deux interrupteurs en diagonale à la fois : la charge voit +24 V puis −24 V. Fermer S1 et S2 ensemble mettrait la source en court-circuit."), 17, cInk);
    }
    QVector<Readout> read() const override
    {
        return {{L("Fréquence"), num(f, 0) + " Hz"}, {L("Fondamental de vAB"), num(mode ? m * V : 4 / PI * V, 1) + " V"}, {L("Courant maximal (fondamental)"), si(i1, "A")}, {L("Distorsion du courant"), num(thd * 100, 1) + " %"}};
    }
    void plot(Plot &q) const override
    {
        q.begin(L("Temps (ms)"), L("Tension (V) - courant mis à l'échelle")); QVector<QPointF> a, b; const double T = 1000 / f;
        for (int n = 0; n < N; n += 2) { a << QPointF(T * n / N, v[n]); b << QPointF(T * n / N, i[n] * R); }
        q.add("vAB", cOff.darker(115), a); q.add(L("Courant × R"), cI, b); q.xRange(0, T); q.yRange(-V * 1.15, V * 1.15); q.mark({T * u, i[at()] * R}, cHot);
    }
    QString help() const override
    {
        return L("Quatre interrupteurs transforment une tension continue en tension <b>alternative</b>. C'est le cœur d'un onduleur et d'un variateur de moteur.<br><br>L'onde carrée contient beaucoup d'harmoniques. Passez en <b>MLI</b> : les impulsions sont larges au sommet du sinus et fines près de zéro. L'inductance lisse alors le courant.<br><br>Relevez la distorsion du courant dans les deux cas, puis avec plus de triangles ou plus d'inductance.<br><br><b>Formules</b><br>Onde carrée : fondamental = 4·Vdc/π<br>MLI : fondamental = m·Vdc, avec m l'amplitude du sinus");
    }
};

// =================================================================== hacheur élévateur (boost)
class BoostExp : public Experiment
{
    static constexpr int N = 400; static constexpr double T = 1e-5, C = 10e-6;
    double Vin = 5, D = 0.58, Lu = 22, R = 10, u = 0, ph = 0, phL = 0; int view = 0;
    QVector<double> iL, vo; QVector<QPointF> start; double vm = 0, im = 0, imin = 0, imax = 0; bool dcm = false;
    void compute()
    {
        const double Lh = Lu * 1e-6, h = T / N; double i = 0, v = 0; iL.resize(N); vo.resize(N); start.clear();
        auto period = [&](bool keep) { for (int n = 0; n < N; ++n) {
            const bool on = (n + 0.5) / N < D; double iD = 0;
            if (on) i += Vin / Lh * h; else { const double i0 = i; i = qMax(0.0, i + (Vin - v) / Lh * h); iD = (i0 + i) / 2; }
            v += (iD - v / R) / C * h; if (keep) { iL[n] = i; vo[n] = v; } } };
        const int pre = 150; for (int k = 0; k < pre; ++k) { start << QPointF(k * T * 1000, v); period(false); }
        double last = v; for (int k = 0; k < 4000; ++k) { period(false); if (k % 20 == 19) { if (std::abs(v - last) < 1e-6 * v) break; last = v; } }
        period(true); vm = im = 0; imin = 1e9; imax = 0; for (int n = 0; n < N; ++n) { vm += vo[n] / N; im += iL[n] / N; imin = qMin(imin, iL[n]); imax = qMax(imax, iL[n]); } dcm = imin < 1e-6;
    }
    int at() const { return qBound(0, int(u * N), N - 1); }
public:
    BoostExp() { compute(); }
    void build(Controls &c) override
    {
        auto r = [this] { compute(); };
        c.slider(L("Tension d'entrée"), &Vin, 3, 12, 0.5, "V", 1, r); c.slider(L("Rapport cyclique D"), &D, 0.1, 0.8, 0.01, "", 2, r); c.slider(L("Inductance L"), &Lu, 5, 100, 1, "µH", 0, r); c.slider(L("Résistance de la charge"), &R, 5, 100, 1, "Ω", 0, r);
        c.combo(L("Courbe affichée"), &view, {L("Courant dans la bobine"), L("Tension de sortie"), L("Démarrage")});
    }
    void step(double dt) override { u = std::fmod(u + dt / 5, 1.0); const double k = qMax(imax, 1e-6); phL += dt * 170 * iL[at()] / k; ph += dt * qMin(170.0, 170 * vm / R / k + 25); }
    void draw(QPainter &p) override
    {
        const int n = at(); const bool on = u < D, dio = !on && iL[n] > 1e-6; const double k = iL[n] / qMax(imax, 1e-6), y0 = 120, y1 = 390;
        wire(p, QPolygonF({{100, 241}, {100, y0}, {190, y0}})); wire(p, QPolygonF({{310, y0}, {820, y0}, {820, 200}})); wire(p, QPolygonF({{820, 290}, {820, y1}, {100, y1}, {100, 269}})); wire(p, QPolygonF({{420, y0}, {420, 215}})); wire(p, QPolygonF({{420, 295}, {420, y1}})); wire(p, QPolygonF({{660, y0}, {660, 247}})); wire(p, QPolygonF({{660, 263}, {660, y1}}));
        field(p, {250, y0}, 84, 46, k); inductor(p, {190, y0}, {310, y0}, 4); label(p, {250, y0 + 26}, "L", 17, cInk, true); battery(p, {100, 255}, num(Vin, 1) + " V");
        switchV(p, {420, 215}, {420, 295}, on); text(p, QRectF(440, 243, 40, 24), "S", 17, on ? cOn : cGrey, true, Qt::AlignLeft | Qt::AlignVCenter); diode(p, {540, y0}, 0, dio, 1.2); label(p, {540, y0 - 32}, "D", 17, cInk, true); capacitor(p, {660, 255}, true); text(p, QRectF(690, 243, 40, 24), "C", 17, cInk, true, Qt::AlignLeft | Qt::AlignVCenter); resistor(p, QRectF(806, 200, 28, 90), L("Charge"));
        for (double x : {420.0, 660.0}) { dot(p, {x, y0}); dot(p, {x, y1}); }
        if (on) flow(p, QPolygonF({{100, 241}, {100, y0}, {420, y0}, {420, y1}, {100, y1}, {100, 269}}), phL); else if (dio) flow(p, QPolygonF({{100, 241}, {100, y0}, {660, y0}, {820, y0}, {820, y1}, {100, y1}, {100, 269}}), phL);
        if (!dio) flow(p, QPolygonF({{660, 247}, {660, y0}, {820, y0}, {820, y1}, {660, y1}, {660, 263}}), ph, cVolt); else if (iL[n] > vm / R) flow(p, QPolygonF({{660, y0}, {660, y1}}), ph, cVolt);
        label(p, {900, 325}, num(vm, 1) + " V", 28, cHot, true); label(p, {900, 354}, L("en sortie"), 14, cGrey);
        note(p, QRectF(130, 14, 740, 44), on ? L("Interrupteur fermé : la bobine se charge, le condensateur alimente la sortie") : dio ? L("Interrupteur ouvert : la bobine ajoute sa tension à celle de la source") : L("Bobine vide : le condensateur alimente seul la sortie"), 19, on ? cI : dio ? cOn : cVolt, true);
        const QRectF b(130, 440, 740, 34); p.setPen(Qt::NoPen); p.setBrush(QColor(250, 214, 170)); p.drawRect(QRectF(b.left(), b.top(), b.width() * D, b.height())); p.setBrush(QColor(190, 228, 205)); p.drawRect(QRectF(b.left() + b.width() * D, b.top(), b.width() * (1 - D), b.height()));
        label(p, {b.left() + b.width() * D / 2, b.center().y()}, L("fermé"), 15, cInk, true); label(p, {b.left() + b.width() * (1 + D) / 2, b.center().y()}, L("ouvert"), 15, cInk, true); seg(p, {b.left() + u * b.width(), b.top() - 8}, {b.left() + u * b.width(), b.bottom() + 8}, cHot, 3);
        note(p, QRectF(130, 486, 740, 30), L("Une période de 10 µs, ralentie 500 000 fois"), 14, cGrey);
    }
    QVector<Readout> read() const override
    {
        return {{L("Tension de sortie"), num(vm) + " V"}, {"Vin/(1 − D)", num(Vin / (1 - D)) + " V"}, {L("Courant d'entrée"), si(im, "A")}, {L("Courant de sortie"), si(vm / R, "A")}, {L("Puissance d'entrée"), si(Vin * im, "W")}, {L("Puissance de sortie"), si(vm * vm / R, "W")}, {L("Conduction"), dcm ? L("discontinue") : L("continue")}};
    }
    void plot(Plot &q) const override
    {
        if (view == 2) { q.begin(L("Temps (ms)"), L("Tension de sortie (V)")); q.add("Vout", cHot, start); return; }
        q.begin(L("Temps (µs)"), view ? L("Tension de sortie (V)") : L("Courant dans la bobine (A)")); QVector<QPointF> a; for (int k = 0; k < 3; ++k) for (int n = 0; n < N; n += 4) a << QPointF(10 * (k + double(n) / N), view ? vo[n] : iL[n]);
        q.add(view ? "Vout" : "iL", view ? cHot : cF, a); q.xRange(0, 30); q.mark({10 * u, view ? vo[at()] : iL[at()]}, cI); if (view) q.yMin(vm * 0.05);
    }
    QString help() const override
    {
        return L("Pas de transformateur : seulement un interrupteur et une bobine. Fermé, la bobine emmagasine de l'énergie. Ouvert, elle la pousse vers la sortie à travers la diode.<br><br>Augmentez D : la tension monte. Mais la puissance ne se crée pas : le courant d'entrée augmente d'autant.<br><br>Prenez une petite bobine et une charge de 100 Ω : le courant s'annule à chaque période. C'est la <b>conduction discontinue</b>, et la formule ne marche plus.<br><br><b>Formules</b><br>Vout = Vin/(1 − D)<br>Vin·Iin = Vout·Iout<br>E = ½·L·i²<br><i>Composants supposés parfaits, C = 10 µF, 100 kHz.</i>");
    }
};

// =================================================================== chargeur de téléphone
class ChargerExp : public Experiment
{
    static constexpr int N = 800; static constexpr double Vp = 325.27, ratio = 1 / 15.0;
    int stage = 0; double P = 10, Cu = 15, u = 0, ph = 0, us = 0, batt = 0.35; QVector<double> ac, rect, dc, chg; double lo = 0, hi = 0;
    double duty() const { const double v = (lo + hi) / 2 * ratio; return 5 / (5 + v); }
    void compute()
    {
        ac.resize(N); rect.resize(N); dc.resize(N); chg.resize(N); double v = Vp; const double h = 0.02 / N;
        for (int k = 0; k < 3; ++k) for (int n = 0; n < N; ++n) { ac[n] = Vp * std::sin(2 * PI * n / N); rect[n] = std::abs(ac[n]); const double e = v * v - 2 * P / 0.85 / (Cu * 1e-6) * h; v = e > 0 ? std::sqrt(e) : 0; chg[n] = rect[n] >= v; v = qMax(v, rect[n]); dc[n] = v; }
        lo = 1e9; hi = 0; for (double x : dc) { lo = qMin(lo, x); hi = qMax(hi, x); }
    }
    double prim(double x) const { return std::fmod(x, 1) < duty() ? (lo + hi) / 2 : -5 / ratio; }
    double sec(double x) const { return -prim(x) * ratio; }
    double out(double x) const { const double w = std::fmod(x, 1), d = duty(); return 5 + 0.04 * (w < d ? 0.5 - w / d : -0.5 + (w - d) / (1 - d)); }
public:
    ChargerExp() { compute(); }
    void build(Controls &c) override
    {
        auto r = [this] { compute(); };
        c.combo(L("Étape observée"), &stage, {L("1. Redressement"), L("2. Lissage"), L("3. Découpage"), L("4. Transformateur"), L("5. Sortie")}); c.slider(L("Puissance fournie au téléphone"), &P, 1, 20, 1, "W", 0, r); c.slider(L("Condensateur de lissage"), &Cu, 2, 68, 1, "µF", 0, r);
    }
    void step(double dt) override { u = std::fmod(u + dt / 5, 1.0); us = std::fmod(us + dt / 2.5, 3.0); ph += dt * 110; batt += dt * P * 0.0012; if (batt > 1) batt = 0.1; }
    void draw(QPainter &p) override
    {
        const int n = qBound(0, int(u * N), N - 1); const bool pos = ac[n] >= 0, cond = chg[n] || stage == 0, on = std::fmod(us, 1) < duty(); const double y0 = 60, y1 = 255;
        const double zx[6] = {12, 232, 332, 452, 562, 775};
        p.setPen(QPen(cI, 2, Qt::DashLine)); p.setBrush(cPale); p.drawRoundedRect(QRectF(zx[stage], 22, zx[stage + 1] - zx[stage] - 6, 262), 10, 10);
        const QColor h = cond ? (pos ? cHot : cVolt) : cInk, l = cond ? (pos ? cVolt : cHot) : cInk;
        wire(p, QPolygonF({{45, 129}, {45, y0}, {140, y0}, {140, 105}}), h); wire(p, QPolygonF({{45, 181}, {45, 230}, {140, 230}, {140, 205}}), l); acSource(p, {45, 155}); label(p, {52, 40}, "230 V ~", 15, cInk, true);
        const QPointF T(140, 105), Rr(190, 155), Bb(140, 205), Lf(90, 155);
        for (int k = 0; k < 4; ++k) { const QPointF a = k == 0 ? T : k == 1 ? Bb : Lf, b = k < 2 ? Rr : k == 2 ? T : Bb; const bool d = cond && (pos ? (k == 0 || k == 3) : (k == 1 || k == 2)); wire(p, QPolygonF({a, b}), d ? cOn : cInk); diode(p, (a + b) / 2, std::atan2(b.y() - a.y(), b.x() - a.x()) * 180 / PI, d, 0.8); }
        for (const QPointF &q : {T, Rr, Bb, Lf}) dot(p, q);
        wire(p, QPolygonF({Rr, {215, 155}, {215, y0}, {430, y0}, {430, 95}})); wire(p, QPolygonF({Lf, {90, y1}, {420, y1}, {420, 250}})); wire(p, QPolygonF({{275, y0}, {275, 147}})); wire(p, QPolygonF({{275, 163}, {275, y1}})); capacitor(p, {275, 155}, true, cVolt); dot(p, {275, y0}); dot(p, {275, y1});
        bjt(p, {406, 205}, true, on ? 1 : 0); wire(p, QPolygonF({{420, 160}, {430, 160}, {430, 155}})); panel(p, QRectF(338, 188, 24, 34), QColor(220, 228, 242)); label(p, {350, 205}, "⎍", 15); inductor(p, {430, 95}, {430, 155}, 4); inductor(p, {490, 155}, {490, 95}, 4);
        for (double x : {456.0, 464.0}) seg(p, {x, 92}, {x, 158}, cGrey, 3);
        wire(p, QPolygonF({{490, 95}, {490, y0}, {650, y0}, {650, 80}})); wire(p, QPolygonF({{490, 155}, {490, 200}, {650, 200}, {650, 180}})); diode(p, {585, y0}, 0, !on, 0.9); wire(p, QPolygonF({{620, y0}, {620, 122}})); wire(p, QPolygonF({{620, 138}, {620, 200}})); capacitor(p, {620, 130}, true, cVolt); dot(p, {620, y0}); dot(p, {620, 200});
        p.setPen(QPen(cInk, 3)); p.setBrush(QColor(40, 46, 58)); p.drawRoundedRect(QRectF(665, 70, 74, 124), 11, 11); wire(p, QPolygonF({{650, 80}, {665, 80}})); wire(p, QPolygonF({{650, 180}, {665, 180}})); p.setPen(QPen(Qt::white, 2)); p.setBrush(Qt::NoBrush); p.drawRoundedRect(QRectF(684, 98, 36, 68), 5, 5); p.setPen(Qt::NoPen); p.setBrush(QColor(70, 205, 120)); p.drawRect(QRectF(687, 101 + 62 * (1 - batt), 30, 62 * batt));
        p.setPen(QPen(cGrey, 2, Qt::DashLine)); p.drawPolyline(QPolygonF({QPointF(635, 200), QPointF(635, 240), QPointF(350, 240), QPointF(350, 222)})); label(p, {560, 228}, L("régulation"), 12, cGrey);
        if (cond) flow(p, pos ? QPolygonF({{45, 129}, {45, y0}, {140, y0}, T, Rr, {215, 155}, {215, y0}, {275, y0}, {275, 147}}) : QPolygonF({{45, 181}, {45, 230}, {140, 230}, Bb, Rr, {215, 155}, {215, y0}, {275, y0}, {275, 147}}), ph);
        if (on) flow(p, QPolygonF({{275, 147}, {275, y0}, {430, y0}, {430, 160}, {420, 160}, {420, y1}, {275, y1}, {275, 163}}), ph);
        else flow(p, QPolygonF({{490, 95}, {490, y0}, {620, y0}, {650, y0}, {650, 80}}), ph);
        // explication et cinq petites courbes
        const QString t[5] = {L("Quatre diodes : à chaque demi-période, deux conduisent. La tension garde toujours le même signe."), L("Le condensateur se remplit au sommet, puis se vide lentement : la tension reste proche de 325 V."), L("Un transistor coupe et rétablit cette tension environ 100 000 fois par seconde."), L("À cette fréquence, un minuscule transformateur suffit. Il abaisse la tension et isole le téléphone du secteur."), L("Une diode et un condensateur redonnent une tension continue. La régulation ajuste le découpage pour rester à 5 V.")};
        panel(p, QRectF(785, 22, 204, 262)); note(p, QRectF(796, 30, 182, 246), t[stage], 16);
        const QString nm[5] = {L("1. Redressement"), L("2. Lissage"), L("3. Découpage"), L("4. Transformateur"), L("5. Sortie")};
        for (int k = 0; k < 5; ++k) {
            const QRectF r(12 + 197 * k, 305, 188, 165); panel(p, r, k == stage ? cPale : QColor(Qt::white), k == stage ? cI : QColor(208, 213, 221)); label(p, {r.center().x(), r.top() + 16}, nm[k], 14, cInk, true);
            const QRectF g = r.adjusted(12, 36, -12, -14); QVector<double> y; double a = 0, b = 350;
            if (k == 0) y = rect; else if (k == 1) y = dc; else { for (int j = 0; j < 600; ++j) { const double x = j / 200.0; y << (k == 2 ? prim(x) : k == 3 ? sec(x) : out(x)); } if (k == 2) { a = -120; b = 380; } else if (k == 3) { a = -26; b = 12; } else { a = 0; b = 6; } }
            if (a < 0) seg(p, {g.left(), g.bottom() + a / (b - a) * g.height()}, {g.right(), g.bottom() + a / (b - a) * g.height()}, cOff, 1.5);
            if (k == 1) spark(p, g, rect, a, b, cOff, 1.4);
            spark(p, g, y, a, b, k < 2 ? cI : k < 4 ? cF : cHot, 2.4); const double x = g.left() + (k < 2 ? u : us / 3) * g.width(); seg(p, {x, g.top()}, {x, g.bottom()}, cGrey, 1.4);
        }
        note(p, QRectF(20, 482, 960, 44), L("N'ouvrez jamais un vrai chargeur : le condensateur reste chargé à 325 V, même débranché."), 17, cHot, true);
    }
    QVector<Readout> read() const override { return {{L("Tension lissée maximale"), num(hi, 0) + " V"}, {L("Tension lissée minimale"), num(lo, 0) + " V"}, {L("Ondulation"), num(hi - lo, 0) + " V"}, {L("Rapport cyclique"), num(duty())}, {L("Courant de sortie"), si(P / 5, "A")}}; }
    void plot(Plot &q) const override
    {
        QVector<QPointF> a, b;
        if (stage < 2) {
            q.begin(L("Temps (ms)"), L("Tension (V)")); for (int n = 0; n < N; n += 2) { a << QPointF(20.0 * n / N, stage ? rect[n] : ac[n]); b << QPointF(20.0 * n / N, stage ? dc[n] : rect[n]); }
            q.add(stage ? L("Redressée") : L("Secteur"), cOff.darker(110), a); q.add(stage ? L("Lissée") : L("Redressée"), cI, b); q.xRange(0, 20); q.mark({20 * u, b[qMin(int(b.size()) - 1, int(u * b.size()))].y()}, cHot); return;
        }
        q.begin(L("Temps (µs)"), L("Tension (V)")); for (int j = 0; j <= 900; ++j) { const double x = j / 300.0; a << QPointF(10 * x, stage == 2 ? prim(x) : stage == 3 ? sec(x) : out(x)); }
        q.add(nameOf(), stage == 4 ? cHot : cF, a); q.xRange(0, 30); if (stage == 4) q.yRange(4.8, 5.2);
    }
    QString nameOf() const { return stage == 2 ? L("Primaire") : stage == 3 ? L("Secondaire") : L("Sortie"); }
    QString help() const override
    {
        return L("Suivez les 5 étapes, du secteur (230 V efficaces) jusqu'au téléphone (5 V continus).<br><br>À l'étape 2, réduisez le condensateur ou augmentez la puissance : l'ondulation grandit.<br><br>Pourquoi découper à 100 kHz ? Plus la fréquence est haute, plus le transformateur est petit. À 50 Hz, il pèserait plusieurs centaines de grammes.<br><br><b>Formules</b><br>Tension crête : 230·√2 ≈ 325 V<br>Ondulation ≈ I/(2·f·C)<br><i>Modèle simplifié : transformateur de rapport 1/15, rendement 85 %.</i>");
    }
};

void addPowerExperiments(std::vector<Entry> &v)
{
    static const char *g = QT_TRANSLATE_NOOP("Em", "Conversion d'énergie");
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Pont en H (continu vers alternatif)"), mk<HBridgeExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Hacheur élévateur (boost)"), mk<BoostExp>()});
    v.push_back({g, QT_TRANSLATE_NOOP("Em", "Chargeur de téléphone"), mk<ChargerExp>()});
}
} // namespace em
