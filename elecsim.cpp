#include "elecsim.h"
#include "core.h"
#include "elib.h"
#include "plcitem.h"
#include "foliolink.h"
#include "spice.h"
#include "symbolitem.h"
#include "wireitem.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <numeric>

namespace {

// union-find
struct UF {
    QVector<int> p;
    explicit UF(int n) : p(n) { std::iota(p.begin(), p.end(), 0); }
    int f(int x) { while (p[x] != x) { p[x] = p[p[x]]; x = p[x]; } return x; }
    void u(int a, int b) { if (a < 0 || b < 0) return; a = f(a); b = f(b); if (a != b) p[a] = b; }
};

bool has(const QString &k, std::initializer_list<const char *> parts)
{
    for (const char *s : parts)
        if (k.contains(QLatin1String(s)))
            return true;
    return false;
}
bool starts(const QString &k, std::initializer_list<const char *> parts)
{
    for (const char *s : parts)
        if (k.startsWith(QLatin1String(s)))
            return true;
    return false;
}

QColor lampColor(const QString &kind, const LibItem *li)
{
    QString t = kind;
    if (li) t += " " + li->propValue("Valeur") + " " + li->propValue("Champ 3");
    t = t.toLower();
    if (t.endsWith("_r") || t.contains("rouge")) return QColor(255, 40, 30);
    if (t.endsWith("_g") || t.contains("vert")) return QColor(40, 230, 70);
    if (t.endsWith("_o") || t.contains("orange")) return QColor(255, 150, 20);
    if (t.endsWith("_w") || t.contains("blanc")) return QColor(255, 255, 235);
    if (t.contains("bleu")) return QColor(60, 140, 255);
    return QColor(255, 225, 60);
}

} // namespace

ElecSim::ElecSim(QObject *parent) : QObject(parent)
{
    m_timer.setInterval(60);
    connect(&m_timer, &QTimer::timeout, this, &ElecSim::tick);
}

ElecSim::~ElecSim() = default;

// ------------------------------------------------------------------ classement des appareils
void ElecSim::classify(Comp &c)
{
    const QString k = c.kind;
    const QString id = k.mid(2);
    auto *li = dynamic_cast<LibItem *>(c.sym);
    const int n = c.sym->pinCount();
    const QString role = li ? li->role() : QString();
    auto pairs = [&](bool fromDrawing, bool defClosed) {
        for (int i = 0; i + 1 < n; i += 2) {
            Pole p;
            p.a = i;
            p.b = i + 1;
            bool found = false;
            const bool dc = li ? li->poleDrawnClosed(i, i + 1, &found) : false;
            p.restClosed = (fromDrawing && found) ? dc : defClosed;
            c.poles << p;
        }
    };
    auto allTogether = [&] {
        QList<int> g;
        for (int i = 0; i < n; ++i) g << i;
        c.bridges << g;
    };

    if (dynamic_cast<AutomateItem *>(c.sym)) { c.k = KPlc; return; }
    if (!k.startsWith("e_") || !li) { c.k = KNone; return; }

    // --- bobines et contacts asservis
    if (role == "coil") {
        c.k = KCoil;
        c.loads << qMakePair(0, 1);
        return;
    }
    if (role == "contact" || role == "power" || role == "thcontact") {
        c.k = KSlave;
        c.master = li->propValue("Bobine").trimmed();
        if (c.master.isEmpty()) c.master = c.ref;
        if (k.endsWith("_t")) c.timer = 1;
        else if (k.endsWith("_r")) c.timer = 2;
        if (n == 3) {
            Pole p; p.a = 0; p.b = 1; p.c = 2; p.restClosed = true;
            c.poles << p;
        } else {
            pairs(true, k.contains("_nc"));
        }
        return;
    }
    if (role == "thermal") {
        c.k = KThermal;
        for (int i = 0; i + 1 < n; i += 2) c.bridges << QList<int>{i, i + 1};
        return;
    }

    // --- sources
    if (starts(id, {"ar_"})) { c.k = KSource; return; }
    if (starts(id, {"pi_", "pv_pan"})) { c.k = KSource; return; }
    if (starts(id, {"al_", "tr_box"})) { c.k = KSupply; return; }
    if (id == "tr_m" || id == "tr_me" || id == "tr_w") { c.k = KTransfo; return; }
    if (id == "tr_3" || id == "tr_3b") { c.k = KTransfo3; return; }

    // --- récepteurs
    if (starts(id, {"bv_v", "bd_x"})) { c.k = KLamp; c.loads << qMakePair(0, 1); return; }
    if (id == "m3_6") { c.k = KMotor6; return; }
    if (starts(id, {"mi_3", "m3_"})) { c.k = KMotor3; return; }
    if (id == "mi_cc" || id == "mc_m") { c.k = KMotorDC; c.loads << qMakePair(0, 1); return; }
    if (starts(id, {"mi_1", "mi_ms"})) { c.k = KMotorDC; c.loads << qMakePair(0, 1); return; }
    if (id == "ev_4") { c.k = KLoad; c.loads << qMakePair(0, 2) << qMakePair(1, 2); return; }
    if (starts(id, {"ef_", "ev_1", "ev_2", "ev_3", "ev_m", "cp_"})) { c.k = KLoad; c.loads << qMakePair(0, 1); return; }
    if (id == "im_v" || id == "im_hz") { c.k = KLoad; c.loads << qMakePair(0, 1); return; }

    // --- conducteurs permanents
    if (id == "im_a" || id == "im_g" || starts(id, {"im_sh", "rm_", "uc_", "pv_con", "pv_ch", "ht_pr", "ht_tri",
                                                      "is_pont", "mt_pont", "cn_mf"})) {
        for (int i = 0; i + 1 < n; i += 2) c.bridges << QList<int>{i, i + 1};
        c.k = KBridge;
        return;
    }
    if (id == "im_w") { c.bridges << QList<int>{0, 1}; c.k = KBridge; return; }
    if (starts(id, {"bn_", "ck_assoc"})) {
        for (int i = 0; i + 1 < n; i += 2) c.bridges << QList<int>{i, i + 1};
        c.k = KBridge;
        return;
    }
    if (starts(id, {"bd_se", "bd_cou", "bd_fu"})) { c.k = KProtect; pairs(true, true); return; }
    if (starts(id, {"bd_", "bp_", "bs_"})) { allTogether(); c.k = KBridge; return; }

    // --- appareils de protection et de sectionnement (fermés au démarrage, clic = ouverture)
    if (starts(id, {"xd_", "dj_", "c60", "dm_", "dmo_", "ms_", "fu_", "is_", "id_", "pv_dj", "pv_dd", "pv_sec",
                    "ht_dj", "ht_sec", "ht_fu"})) {
        c.k = KProtect;
        pairs(true, true);
        return;
    }

    // --- relais de contrôle de phases : 15-18 fermé si L1 L2 L3 présentes dans le bon ordre, sinon 15-16
    if (id == "co_2") {
        c.k = KPhase;
        Pole no; no.a = 3; no.b = 5; no.restClosed = false;
        Pole nc; nc.a = 3; nc.b = 4; nc.restClosed = true;
        c.poles << no << nc;
        return;
    }
    // --- commutateur 3 positions : commun 0, P1 -> broche 1, P2 -> broche 2
    if (id == "cs_3p") {
        c.k = KSwitch;
        c.sel3 = true;
        return;
    }
    // --- organes de commande manoeuvrés à la souris
    if (starts(id, {"ch_1", "ch_2"})) {
        c.k = KSwitch;
        Pole p; p.a = 2; p.b = 3; p.c = 4; p.restClosed = true;
        c.poles << p;
        return;
    }
    if (starts(id, {"in_1", "in_3", "in_6", "do_co"})) {
        c.k = KSwitch;
        Pole p; p.a = 0; p.b = 1; p.c = 2; p.restClosed = true;
        c.poles << p;
        return;
    }
    if (starts(id, {"dp_m3", "dp_c3", "dp_i3", "do_p", "do_r3"})) {      // détecteur 3 fils : BN -> BK si détection
        c.k = KSwitch;
        Pole p; p.a = 0; p.b = 2; p.restClosed = false;
        c.poles << p;
        return;
    }
    if (starts(id, {"dp_c4", "do_4"})) {
        c.k = KSwitch;
        Pole p; p.a = 0; p.b = 2; p.restClosed = false;
        Pole q; q.a = 0; q.b = 3; q.restClosed = true;
        c.poles << p << q;
        return;
    }
    if (starts(id, {"dp_", "do_2", "do_r2"})) {                            // détecteur 2 fils : contact NO
        c.k = KSwitch;
        Pole p; p.a = 0; p.b = 1; p.restClosed = false;
        c.poles << p;
        return;
    }
    if (starts(id, {"bv_", "pc_", "cs_", "fc_", "cc_", "in_", "ck_int2"}) && id != "pc_pot"
        && !starts(id, {"cc_th", "cc_tc"})) {
        c.k = KSwitch;
        c.push = has(id, {"bp_", "bpl_", "pc_lum", "pc_ped"});
        if (n == 2) {
            pairs(true, id.contains("_nc"));
            if (id.contains("_h_"))                                        // dessin horizontal : d'après le nom
                c.poles[0].restClosed = id.contains("_nc");
        } else {
            pairs(true, false);
            // repli d'après le nom si la lame n'a pas été trouvée
            if (id == "pc_sel2" && c.poles.size() == 2) { c.poles[0].restClosed = false; c.poles[1].restClosed = true; }
        }
        return;
    }
    c.k = KNone;
}

// ------------------------------------------------------------------ modèle
void ElecSim::setFolios(const QList<Folio> &folios)
{
    m_folios = folios;
    m_comps.clear();
    m_bySym.clear();
    m_allWires.clear();
    m_wireNode.clear();
    m_wireFolio.clear();
    m_nodes = 0;

    for (int f = 0; f < m_folios.size(); ++f) {
        const Folio &fo = m_folios[f];
        QList<WireItem *> wires;
        for (WireItem *w : fo.wires)
            if (w->points().size() >= 2)
                wires << w;
        Schema *sc = buildSchema(fo.syms, wires);
        int maxNet = -1;
        for (int c = 0; c < fo.syms.size(); ++c)
            for (int i = 0; i < fo.syms[c]->pinCount(); ++i)
                maxNet = qMax(maxNet, schema_pin_net(sc, c, i));
        for (int w = 0; w < wires.size(); ++w)
            maxNet = qMax(maxNet, schema_wire_net(sc, w));
        const int base = m_nodes;
        m_nodes += maxNet + 1;

        for (int c = 0; c < fo.syms.size(); ++c) {
            SymbolItem *s = fo.syms[c];
            Comp cp;
            cp.sym = s;
            cp.folio = f;
            cp.index = s->index;
            cp.kind = s->kind();
            cp.ref = s->ref.trimmed();
            for (int i = 0; i < s->pinCount(); ++i) {
                const int net = schema_pin_net(sc, c, i);
                cp.node << (net >= 0 ? base + net : m_nodes++);
                if (auto *li = dynamic_cast<LibItem *>(s)) cp.pinNames << li->pinName(i).trimmed();
                else if (auto *pl = dynamic_cast<AutomateItem *>(s)) cp.pinNames << pl->pinName(i);
                else cp.pinNames << QString();
            }
            classify(cp);
            m_bySym.insert(s, int(m_comps.size()));
            m_comps << cp;
            if (cp.k == KPlc && !m_prog.contains(cp.index))
                m_prog.insert(cp.index, static_cast<AutomateItem *>(s)->program());
        }
        for (int w = 0; w < wires.size(); ++w) {
            const int net = schema_wire_net(sc, w);
            m_allWires << wires[w];
            m_wireFolio << f;
            m_wireNode << (net >= 0 ? base + net : -1);
        }
        schema_free(sc);
    }
    // disjoncteurs : leurs contacts auxiliaires (champ Nom = repère du disjoncteur) suivent leur état
    m_breakers.clear();
    for (int i = 0; i < m_comps.size(); ++i)
        if (m_comps[i].k == KProtect && isBreakerKind(m_comps[i].kind) && !m_comps[i].ref.isEmpty())
            m_breakers.insert(m_comps[i].ref.toLower(), i);
    // renvois de folio : tous ceux qui portent le même nom sont un même conducteur
    m_linkPairs.clear();
    {
        QHash<QString, int> first;
        for (const Comp &c : std::as_const(m_comps)) {
            auto *rv = dynamic_cast<FolioLinkItem *>(c.sym);
            if (!rv || rv->name().isEmpty() || c.node.isEmpty() || c.node[0] < 0) continue;
            const QString key = rv->name().toUpper();
            if (first.contains(key)) m_linkPairs << qMakePair(first.value(key), c.node[0]);
            else first.insert(key, c.node[0]);
        }
    }
    m_nodeUse.fill(0, m_nodes);
    for (const Comp &c : std::as_const(m_comps))
        for (int n : c.node) if (n >= 0 && n < m_nodes) ++m_nodeUse[n];
    for (int n : std::as_const(m_wireNode)) if (n >= 0 && n < m_nodes) m_nodeUse[n] += 2;
    if (m_running) {
        solve();
        applyVisuals();
    }
}

void ElecSim::reloadPlc(int index)
{
    for (const Comp &c : std::as_const(m_comps))
        if (c.index == index && c.k == KPlc) {
            m_prog[index] = static_cast<AutomateItem *>(c.sym)->program();
            m_plc[index].reset();
        }
}

void ElecSim::start()
{
    m_running = true;
    m_clock.start();
    m_lastScan = 0;
    m_plc.clear();
    m_prog.clear();
    for (const Comp &c : std::as_const(m_comps))
        if (c.k == KPlc)
            m_prog.insert(c.index, static_cast<AutomateItem *>(c.sym)->program());
    SymbolItem::simMode = true;
    solve();
    applyVisuals();
    m_timer.start();
}

void ElecSim::stop()
{
    m_running = false;
    m_timer.stop();
    SymbolItem::simMode = false;
    for (Comp &c : m_comps) {
        c.sym->simFlags = 0;
        c.sym->simText.clear();
        c.sym->simLamp = QColor();
        if (auto *pl = dynamic_cast<AutomateItem *>(c.sym)) { pl->liveIn.clear(); pl->liveOut.clear(); pl->running = false; }
        c.sym->update();
    }
    for (WireItem *w : std::as_const(m_allWires)) {
        w->simColor = QColor();
        w->update();
    }
    m_user.clear();
    m_sel3.clear();
    m_phaseBad.clear();
    m_coil.clear();
    m_since.clear();
    m_tripped.clear();
    m_plc.clear();
    m_plcOn.clear();
    m_supplyOn.clear();
    m_pressed = -1;
    emit changed();
}

// ------------------------------------------------------------------ manoeuvres
static QString keyOf(const QString &ref, int index)
{
    return ref.isEmpty() ? QString("#%1").arg(index) : ref.toLower();
}

bool ElecSim::isManual(SymbolItem *s) const
{
    const int i = m_bySym.value(s, -1);
    if (i < 0) return false;
    const Comp &c = m_comps[i];
    return c.k == KSwitch || c.k == KProtect || c.k == KThermal
           || (c.k == KSlave && electroRole(c.kind) == "thcontact");
}

bool ElecSim::press(SymbolItem *s)
{
    if (!m_running) return false;
    const int i = m_bySym.value(s, -1);
    if (i < 0) return false;
    const Comp &c = m_comps[i];
    QString msg;
    if (c.k == KSwitch && c.sel3) {                    // P1 -> 0 -> P2 -> 0 -> P1...
        const QString key = keyOf(c.ref, c.index);
        static const int order[4] = {1, 2, 3, 0};
        const int cur = m_sel3.value(key, 0);
        const int nx = order[cur];
        m_sel3[key] = nx;
        msg = QString(QCoreApplication::translate("Schema", "%1 : position %2")).arg(c.ref, nx == 1 ? "P1" : nx == 3 ? "P2" : "0");
    } else if (c.k == KSwitch) {
        const QString key = keyOf(c.ref, c.index);
        if (c.push) {
            m_user[key] = true;
            m_pressed = i;
            msg = QString(QCoreApplication::translate("Schema", "%1 enfoncé")).arg(c.ref);
        } else {
            const bool v = !m_user.value(key);
            m_user[key] = v;
            msg = QString("%1 : %2").arg(c.ref, v ? QCoreApplication::translate("Schema", "actionné") : QCoreApplication::translate("Schema", "relâché"));
        }
    } else if (c.k == KProtect) {
        const QString key = keyOf(c.ref, c.index);
        const bool v = !m_user.value(key);
        m_user[key] = v;
        msg = QString("%1 %2").arg(c.ref, v ? QCoreApplication::translate("Schema", "ouvert") : QCoreApplication::translate("Schema", "fermé"));
    } else if (c.k == KThermal || (c.k == KSlave && electroRole(c.kind) == "thcontact")) {
        const QString key = (c.k == KThermal ? c.ref : c.master).toLower();
        if (m_tripped.contains(key)) m_tripped.remove(key);
        else m_tripped.insert(key);
        msg = QString(QCoreApplication::translate("Schema", "Relais thermique %1 %2")).arg(c.k == KThermal ? c.ref : c.master,
                                                    m_tripped.contains(key) ? QCoreApplication::translate("Schema", "déclenché (surcharge simulée)") : QCoreApplication::translate("Schema", "réarmé"));
    } else {
        return false;
    }
    solve();
    applyVisuals();
    if (!msg.isEmpty()) emit message(msg);
    return true;
}

void ElecSim::release()
{
    if (m_pressed < 0 || m_pressed >= m_comps.size()) { m_pressed = -1; return; }
    const Comp &c = m_comps[m_pressed];
    m_user[keyOf(c.ref, c.index)] = false;
    m_pressed = -1;
    solve();
    applyVisuals();
}

// ------------------------------------------------------------------ calcul
bool ElecSim::compatible(const Pot &a, const Pot &b)
{
    if (a.sys != b.sys || a.ph == b.ph) return false;
    if (a.ph == "PE" || b.ph == "PE") return false;
    return true;
}

int ElecSim::delayMs(const QString &master) const
{
    for (const Comp &c : m_comps)
        if (c.k == KCoil && c.ref.compare(master, Qt::CaseInsensitive) == 0) {
            auto *li = dynamic_cast<LibItem *>(c.sym);
            if (!li) break;
            for (const QString &f : {li->propValue("Valeur"), li->propValue("Champ 3"), li->propValue("Champ 4")}) {
                static const QRegularExpression re("([0-9]+(?:[.,][0-9]+)?)\\s*(ms|s|min|mn)?", QRegularExpression::CaseInsensitiveOption);
                const auto m = re.match(f);
                if (!m.hasMatch()) continue;
                double v = QString(m.captured(1)).replace(',', '.').toDouble();
                const QString u = m.captured(2).toLower();
                if (u == "ms") return int(v);
                if (u == "min" || u == "mn") return int(v * 60000);
                return int(v * 1000);
            }
            break;
        }
    return 3000;
}

bool ElecSim::contactActuated(const Comp &c) const
{
    if (c.k == KPhase)
        return m_supplyOn.value(c.index);
    if (c.k == KSwitch || c.k == KProtect)
        return m_user.value(keyOf(c.ref, c.index));
    if (c.k != KSlave) return false;
    const QString key = c.master.toLower();
    if (m_breakers.contains(key)) {                    // contact auxiliaire de disjoncteur : actionné si le disjoncteur est fermé
        const Comp &b = m_comps[m_breakers.value(key)];
        return !m_user.value(keyOf(b.ref, b.index));
    }
    if (electroRole(c.kind) == "thcontact")
        return m_tripped.contains(key);
    const bool on = m_coil.value(key);
    if (c.timer == 0) return on;
    const qint64 now = m_clock.isValid() ? m_clock.elapsed() : 0;
    const qint64 since = m_since.value(key, -1000000000);
    const int d = delayMs(c.master);
    if (c.timer == 1) return on && now - since >= d;
    return on || now - since < d;                       // au repos : reste actionné après la coupure
}

bool ElecSim::poleConducts(const Comp &c, const Pole &p, bool act) const
{
    if (c.k == KProtect) return !act;
    return p.restClosed != act;
}

void ElecSim::solve()
{
    const qint64 now = m_clock.isValid() ? m_clock.elapsed() : 0;
    m_status.clear();
    int iter = 0;
    for (; iter < 60; ++iter) {
        UF uf(qMax(1, m_nodes));
        // conducteurs
        for (const Comp &c : std::as_const(m_comps)) {
            for (const QList<int> &g : c.bridges)
                for (int i = 1; i < g.size(); ++i)
                    uf.u(c.node.value(g[0], -1), c.node.value(g[i], -1));
            if (!c.poles.isEmpty()) {
                const bool act = contactActuated(c);
                for (const Pole &p : c.poles) {
                    if (p.c >= 0) uf.u(c.node.value(p.a, -1), c.node.value(act ? p.c : p.b, -1));
                    else if (poleConducts(c, p, act)) uf.u(c.node.value(p.a, -1), c.node.value(p.b, -1));
                }
            }
            if (c.sel3) {
                const int pos = m_sel3.value(keyOf(c.ref, c.index), 0);
                if (pos == 1) uf.u(c.node.value(0, -1), c.node.value(1, -1));
                if (pos == 3) uf.u(c.node.value(0, -1), c.node.value(2, -1));
            }
            if (c.k == KPlc && m_plcOn.value(c.index)) {
                auto *pl = static_cast<AutomateItem *>(c.sym);
                const PlcRuntime &rt = m_plc[c.index];
                for (int j = 0; j < pl->outputs(); ++j)
                    if (rt.bits.value(QString("%Q0.%1").arg(j)))
                        uf.u(c.node.value(pl->pinComOf(j), -1), c.node.value(pl->pinOut(j), -1));
            }
        }
        for (const auto &lp : std::as_const(m_linkPairs)) uf.u(lp.first, lp.second);
        m_group.resize(m_nodes);
        for (int i = 0; i < m_nodes; ++i) m_group[i] = uf.f(i);

        // potentiels des sources
        m_pots.clear();
        auto put = [&](int node, const QString &sys, const QString &ph) {
            if (node < 0 || node >= m_nodes) return;
            QList<Pot> &l = m_pots[m_group[node]];
            for (const Pot &x : l) if (x.sys == sys && x.ph == ph) return;
            l.append({sys, ph});
        };
        for (const Comp &c : std::as_const(m_comps)) {
            const QString sid = QString::number(c.index);
            if (c.k == KSource) {
                const bool dc = c.kind.startsWith("e_pi_") || c.kind == "e_pv_pan";
                for (int i = 0; i < c.node.size(); ++i) {
                    const QString nm = c.pinNames.value(i).toUpper();
                    if (dc) {
                        QString ph = nm == "+" ? "+" : nm == "-" ? "0" : QString();
                        if (ph.isEmpty()) ph = (i == 0) ? "+" : "0";
                        if (c.kind == "e_pi_bat") ph = (i == 0) ? "0" : "+";
                        put(c.node[i], "B" + sid, ph);
                    } else {
                        if (nm == "L1") put(c.node[i], "R", "1");
                        else if (nm == "L2") put(c.node[i], "R", "2");
                        else if (nm == "L3") put(c.node[i], "R", "3");
                        else if (nm == "N") put(c.node[i], "R", "N");
                        else if (nm == "PE") put(c.node[i], "R", "PE");
                    }
                }
            } else if (c.k == KBridge && !m_supplyMap.isEmpty() && !c.ref.isEmpty()) {
                // bornes d'arrivee declarees dans « Alimentation du schema »
                const bool pairs = c.kind.startsWith("e_bn_") || c.kind.startsWith("e_ck_assoc");
                const int nt = pairs ? int(c.node.size()) / 2 : 1;
                for (int t = 0; t < nt; ++t) {
                    const QString tag = m_supplyMap.value(QString("%1:%2").arg(c.ref).arg(t + 1)).toUpper();
                    if (tag.isEmpty()) continue;
                    QString sys = "R", ph;
                    if (tag == "L1") ph = "1"; else if (tag == "L2") ph = "2"; else if (tag == "L3") ph = "3";
                    else if (tag == "N") ph = "N"; else if (tag == "PE") ph = "PE";
                    else if (tag == "+24V" || tag == "+") { sys = "DCX"; ph = "+"; }
                    else if (tag == "0V" || tag == "-") { sys = "DCX"; ph = "0"; }
                    if (ph.isEmpty()) continue;
                    put(c.node.value(pairs ? 2 * t : 0, -1), sys, ph);
                }
            } else if (c.k == KPlc && m_plcOn.value(c.index)) {
                auto *pl = static_cast<AutomateItem *>(c.sym);       // alimentation capteurs 24 V de l'automate
                put(c.node.value(pl->pinPlus(), -1), "P" + sid, "+");
                put(c.node.value(pl->pinZero(), -1), "P" + sid, "0");
            } else if (c.k == KSupply && m_supplyOn.value(c.index)) {
                const QString id = c.kind.mid(2);
                if (id == "al_1" || id == "al_3") { put(c.node.value(2), "D" + sid, "0"); put(c.node.value(3), "D" + sid, "+"); }
                else if (id == "al_2") { put(c.node.value(3), "D" + sid, "0"); put(c.node.value(4), "D" + sid, "0");
                                         put(c.node.value(5), "D" + sid, "+"); put(c.node.value(6), "D" + sid, "+"); }
                else { put(c.node.value(3), "D" + sid, "0"); put(c.node.value(4), "D" + sid, "+"); }
            } else if (c.k == KTransfo && m_supplyOn.value(c.index)) {
                put(c.node.value(2), "T" + sid, "1");
                put(c.node.value(3), "T" + sid, "2");
            } else if (c.k == KTransfo3 && m_supplyOn.value(c.index)) {
                const int off = (c.kind == "e_tr_3") ? 4 : 3;
                if (c.kind == "e_tr_3") put(c.node.value(3), "T" + sid, "N");
                for (int k = 0; k < 3; ++k) put(c.node.value(off + k), "T" + sid, QString::number(k + 1));
            }
        }
        // court-circuits
        m_shortGroups.clear();
        for (auto it = m_pots.cbegin(); it != m_pots.cend(); ++it) {
            const QList<Pot> &l = it.value();
            for (int a = 0; a < l.size(); ++a)
                for (int b = a + 1; b < l.size(); ++b)
                    if (compatible(l[a], l[b])) m_shortGroups.insert(it.key());
        }
        auto grp = [&](int node) { return (node >= 0 && node < m_nodes) ? m_group[node] : -1; };
        auto powered = [&](int na, int nb) {
            const int ga = grp(na), gb = grp(nb);
            if (ga < 0 || gb < 0 || ga == gb) return false;
            if (m_shortGroups.contains(ga) || m_shortGroups.contains(gb)) return false;
            for (const Pot &x : m_pots.value(ga))
                for (const Pot &y : m_pots.value(gb))
                    if (compatible(x, y)) return true;
            return false;
        };

        // nouvel état des bobines, alimentations, automates
        QHash<QString, bool> coil;
        QHash<int, bool> sup, plcOn;
        for (const Comp &c : std::as_const(m_comps)) {
            if (c.k == KCoil) {
                const QString key = c.ref.toLower();
                coil[key] = coil.value(key) || powered(c.node.value(0, -1), c.node.value(1, -1));
            } else if (c.k == KSupply) {
                bool on = powered(c.node.value(0, -1), c.node.value(1, -1));
                if (c.kind == "e_al_4" || c.kind == "e_tr_box")
                    on = on || powered(c.node.value(0, -1), c.node.value(2, -1)) || powered(c.node.value(1, -1), c.node.value(2, -1));
                sup[c.index] = on;
            } else if (c.k == KTransfo) {
                sup[c.index] = powered(c.node.value(0, -1), c.node.value(1, -1));
            } else if (c.k == KTransfo3) {
                sup[c.index] = powered(c.node.value(0, -1), c.node.value(1, -1)) && powered(c.node.value(1, -1), c.node.value(2, -1))
                               && powered(c.node.value(0, -1), c.node.value(2, -1));
            } else if (c.k == KPlc) {
                auto *pl = static_cast<AutomateItem *>(c.sym);
                plcOn[c.index] = powered(c.node.value(pl->pinPh(), -1), c.node.value(pl->pinN(), -1));
            } else if (c.k == KPhase) {
                // phase de chaque borne L1 L2 L3 (même réseau), puis contrôle de présence et d'ordre
                QString sys;
                int ph[3] = {0, 0, 0};
                bool ok = true;
                for (int k = 0; k < 3 && ok; ++k) {
                    const int g = grp(c.node.value(k, -1));
                    if (g < 0 || m_shortGroups.contains(g)) { ok = false; break; }
                    for (const Pot &x : m_pots.value(g))
                        if (x.ph == "1" || x.ph == "2" || x.ph == "3") {
                            if (sys.isEmpty()) sys = x.sys;
                            if (x.sys == sys) ph[k] = x.ph.toInt();
                        }
                    if (ph[k] == 0) ok = false;
                }
                bool order = true;
                if (ok) {
                    ok = ph[0] != ph[1] && ph[1] != ph[2] && ph[0] != ph[2];
                    order = (ph[1] - ph[0] + 3) % 3 == 1 && (ph[2] - ph[1] + 3) % 3 == 1;
                }
                if (ok && !order) m_phaseBad.insert(c.index); else m_phaseBad.remove(c.index);
                sup[c.index] = ok && order;
            }
        }
        QHash<QString, bool> oldCoil;
        for (auto it = m_coil.cbegin(); it != m_coil.cend(); ++it) if (it.value()) oldCoil[it.key()] = true;
        QHash<QString, bool> newCoil;
        for (auto it = coil.cbegin(); it != coil.cend(); ++it) if (it.value()) newCoil[it.key()] = true;
        QHash<int, bool> oldSup, newSup;
        for (auto it = m_supplyOn.cbegin(); it != m_supplyOn.cend(); ++it) if (it.value()) oldSup[it.key()] = true;
        for (auto it = sup.cbegin(); it != sup.cend(); ++it) if (it.value()) newSup[it.key()] = true;
        QHash<int, bool> oldPlc, newPlc;
        for (auto it = m_plcOn.cbegin(); it != m_plcOn.cend(); ++it) if (it.value()) oldPlc[it.key()] = true;
        for (auto it = plcOn.cbegin(); it != plcOn.cend(); ++it) if (it.value()) newPlc[it.key()] = true;

        const bool stable = oldCoil == newCoil && oldSup == newSup && oldPlc == newPlc;
        if (stable)
            break;
        QSet<QString> keys;
        for (auto it = oldCoil.cbegin(); it != oldCoil.cend(); ++it) keys.insert(it.key());
        for (auto it = newCoil.cbegin(); it != newCoil.cend(); ++it) keys.insert(it.key());
        for (const QString &kk : keys)
            if (oldCoil.value(kk) != newCoil.value(kk)) m_since[kk] = now;
        for (auto it = newPlc.cbegin(); it != newPlc.cend(); ++it)
            if (!oldPlc.contains(it.key())) m_plc[it.key()].reset();       // mise sous tension : démarrage à froid
        m_coil = newCoil;
        m_supplyOn = newSup;
        m_plcOn = newPlc;
    }
    if (iter >= 60)
        m_status = QCoreApplication::translate("Schema", "Le circuit ne se stabilise pas (relais qui battent) : vérifiez les auto-maintiens et verrouillages.");
    else if (!m_shortGroups.isEmpty())
        m_status = QCoreApplication::translate("Schema", "COURT-CIRCUIT : deux potentiels différents sont reliés directement (fils en orange).");

    // entrées des automates
    auto grp = [&](int node) { return (node >= 0 && node < m_nodes) ? m_group[node] : -1; };
    auto powered = [&](int na, int nb) {
        const int ga = grp(na), gb = grp(nb);
        if (ga < 0 || gb < 0 || ga == gb) return false;
        if (m_shortGroups.contains(ga) || m_shortGroups.contains(gb)) return false;
        for (const Pot &x : m_pots.value(ga))
            for (const Pot &y : m_pots.value(gb))
                if (compatible(x, y)) return true;
        return false;
    };
    for (Comp &c : m_comps) {
        c.powered = false;
        c.dir = 0;
        c.text.clear();
        if (c.k == KPlc) {
            auto *pl = static_cast<AutomateItem *>(c.sym);
            PlcRuntime &rt = m_plc[c.index];
            for (int i = 0; i < pl->inputs(); ++i)
                rt.bits[QString("%I0.%1").arg(i)] = m_plcOn.value(c.index)
                    && powered(c.node.value(pl->pinIn(i), -1), c.node.value(pl->pinComI(), -1));
            c.powered = m_plcOn.value(c.index);
        } else if (c.k == KCoil || c.k == KLoad || c.k == KLamp) {
            for (const auto &l : c.loads)
                c.powered = c.powered || powered(c.node.value(l.first, -1), c.node.value(l.second, -1));
            if (c.k == KCoil && c.kind.contains("bo_t")) {
                const QString key = c.ref.toLower();
                const int d = delayMs(c.ref);
                const qint64 el = now - m_since.value(key, now);
                if (c.powered && el < d) c.text = QString("%1 s").arg((d - el) / 1000.0, 0, 'f', 1);
            }
        } else if (c.k == KMotorDC) {
            const int a = c.node.value(0, -1), b = c.node.value(1, -1);
            c.powered = powered(a, b);
            if (c.powered) {
                c.dir = 1;
                for (const Pot &x : m_pots.value(grp(b))) if (x.ph == "+") c.dir = -1;
            }
        } else if (c.k == KMotor3 || c.k == KMotor6) {
            auto phaseOf = [&](int pin, QString *sys) -> int {
                const int g = grp(c.node.value(pin, -1));
                if (g < 0 || m_shortGroups.contains(g)) return 0;
                for (const Pot &x : m_pots.value(g))
                    if (x.ph == "1" || x.ph == "2" || x.ph == "3") { if (sys) *sys = x.sys; return x.ph.toInt(); }
                return 0;
            };
            QString s1, s2, s3;
            const int p1 = phaseOf(0, &s1), p2 = phaseOf(1, &s2), p3 = phaseOf(2, &s3);
            const int nb = (p1 > 0) + (p2 > 0) + (p3 > 0);
            bool three = nb == 3 && p1 != p2 && p2 != p3 && p1 != p3 && s1 == s2 && s2 == s3;
            QString coupling;
            if (three && c.k == KMotor6) {
                const int g3 = grp(c.node.value(3, -1)), g4 = grp(c.node.value(4, -1)), g5 = grp(c.node.value(5, -1));
                const int q1 = phaseOf(3, nullptr), q2 = phaseOf(4, nullptr), q3 = phaseOf(5, nullptr);
                if (g3 >= 0 && g3 == g4 && g4 == g5 && m_pots.value(g3).isEmpty()) coupling = QCoreApplication::translate("Schema", "étoile");
                else if (q1 && q2 && q3 && q1 != p1 && q2 != p2 && q3 != p3 && q1 != q2 && q2 != q3 && q1 != q3) coupling = QCoreApplication::translate("Schema", "triangle");
                else three = false;
            }
            if (three) {
                c.powered = true;
                const bool fwd = (p1 == 1 && p2 == 2) || (p1 == 2 && p2 == 3) || (p1 == 3 && p2 == 1);
                c.dir = fwd ? 1 : -1;
                c.text = coupling.isEmpty() ? (fwd ? QCoreApplication::translate("Schema", "sens 1") : QCoreApplication::translate("Schema", "sens 2")) : coupling;
            } else if (nb > 0) {
                c.text = nb == 3 ? QCoreApplication::translate("Schema", "couplage ?") : QCoreApplication::translate("Schema", "manque une phase");
            }
        }
    }
}

void ElecSim::applyVisuals()
{
    auto grp = [&](int node) { return (node >= 0 && node < m_nodes) ? m_group.value(node, -1) : -1; };
    for (Comp &c : m_comps) {
        if (c.folio < 0 || c.folio >= m_folios.size() || !m_folios[c.folio].shown)
            continue;
        SymbolItem *s = c.sym;
        int f = 0;
        QColor lamp;
        QString text = c.text;
        if (c.k == KSwitch || c.k == KProtect || c.k == KThermal || (c.k == KSlave && electroRole(c.kind) == "thcontact")) {
            f |= SymbolItem::SimManual;
            if (c.k == KThermal ? m_tripped.contains(c.ref.toLower()) : contactActuated(c)) f |= SymbolItem::SimUserOn;
        }
        if (!c.poles.isEmpty()) {
            const bool act = contactActuated(c);
            const Pole &p = c.poles.first();
            bool visual;
            if (p.c >= 0) visual = act;
            else visual = poleConducts(c, p, act) != p.restClosed;
            if (visual) f |= SymbolItem::SimActuated;
        }
        if (c.k == KThermal && m_tripped.contains(c.ref.toLower())) { f |= SymbolItem::SimFault; text = QCoreApplication::translate("Schema", "déclenché"); }
        if (c.powered) {
            f |= SymbolItem::SimPowered;
            if (c.k == KLamp) lamp = lampColor(c.kind, dynamic_cast<LibItem *>(s));
        }
        if (c.dir > 0) f |= SymbolItem::SimRunFwd;
        if (c.dir < 0) f |= SymbolItem::SimRunRev;
        if ((c.k == KMotor3 || c.k == KMotor6) && !c.powered && !c.text.isEmpty()) f |= SymbolItem::SimFault;
        if (c.k == KSupply || c.k == KTransfo || c.k == KTransfo3 || c.k == KPhase) {
            if (m_supplyOn.value(c.index)) f |= SymbolItem::SimPowered;
        }
        if (c.k == KPhase) {
            if (m_phaseBad.contains(c.index)) { f |= SymbolItem::SimFault; text = QCoreApplication::translate("Schema", "ordre des phases !"); }
            else text = m_supplyOn.value(c.index) ? QCoreApplication::translate("Schema", "phases OK") : QCoreApplication::translate("Schema", "absence de phase");
        }
        if (c.sel3) {
            const int pos = m_sel3.value(keyOf(c.ref, c.index), 0);
            text = pos == 1 ? "P1" : pos == 3 ? "P2" : "0";
            if (pos == 1 || pos == 3) f |= SymbolItem::SimUserOn | SymbolItem::SimActuated;
            else f &= ~(SymbolItem::SimUserOn | SymbolItem::SimActuated);
        }
        bool shorted = false;
        for (int n : c.node) if (m_shortGroups.contains(grp(n))) shorted = true;
        if (shorted && (c.k == KSource || c.k == KSupply)) f |= SymbolItem::SimFault;
        if (auto *pl = dynamic_cast<AutomateItem *>(s)) {
            pl->running = m_plcOn.value(c.index);
            pl->liveIn.clear();
            pl->liveOut.clear();
            const PlcRuntime &rt = m_plc[c.index];
            for (int i = 0; i < pl->inputs(); ++i) if (rt.bits.value(QString("%I0.%1").arg(i))) pl->liveIn.insert(i);
            if (pl->running)
                for (int j = 0; j < pl->outputs(); ++j) if (rt.bits.value(QString("%Q0.%1").arg(j))) pl->liveOut.insert(j);
            f &= ~SymbolItem::SimPowered;
        }
        if (s->simFlags != f || s->simText != text || s->simLamp != lamp || (f & (SymbolItem::SimRunFwd | SymbolItem::SimRunRev))
            || dynamic_cast<AutomateItem *>(s)) {
            s->simFlags = f;
            s->simText = text;
            s->simLamp = lamp;
            s->update();
        }
    }
    for (int w = 0; w < m_allWires.size(); ++w) {
        if (!m_folios.value(m_wireFolio[w]).shown) continue;
        const int g = grp(m_wireNode[w]);
        QColor col;
        if (g >= 0) {
            if (m_shortGroups.contains(g)) col = QColor(255, 130, 0);
            else {
                const QList<Pot> l = m_pots.value(g);
                for (const Pot &x : l) {
                    if (x.ph == "PE") { if (!col.isValid()) col = QColor(0, 150, 60); continue; }
                    if (x.ph == "N" || x.ph == "0") col = QColor(30, 110, 235);
                    else { col = QColor(220, 25, 25); break; }
                }
            }
        }
        if (m_allWires[w]->simColor != col) {
            m_allWires[w]->simColor = col;
            m_allWires[w]->update();
        }
    }
    emit changed();
}

void ElecSim::tick()
{
    if (!m_running) return;
    const qint64 now = m_clock.elapsed();
    const int dt = int(qBound(qint64(0), now - m_lastScan, qint64(1000)));
    m_lastScan = now;

    // scrutation des automates alimentés
    for (const Comp &c : std::as_const(m_comps)) {
        if (c.k != KPlc || !m_plcOn.value(c.index)) continue;
        m_plc[c.index].scan(m_prog[c.index], dt);
    }
    solve();

    bool anim = false;
    for (const Comp &c : std::as_const(m_comps)) if (c.dir != 0) anim = true;
    if (anim) SymbolItem::simPhase = std::fmod(SymbolItem::simPhase + dt * 0.36, 360.0);
    applyVisuals();
    if (!m_status.isEmpty()) emit message(m_status);
}

// ------------------------------------------------------------------ alimentation par bornier
bool ElecSim::hasSource() const
{
    for (const Comp &c : m_comps)
        if (c.k == KSource) return true;
    return false;
}

QList<ElecSim::SupplyTerm> ElecSim::supplyCandidates() const
{
    // regroupement « tout ferme » : sert a reconnaitre les bornes reliees a la terre (moteur, symbole terre)
    UF uf(qMax(1, m_nodes));
    for (const Comp &c : m_comps) {
        for (const QList<int> &g : c.bridges)
            for (int i = 1; i < g.size(); ++i) uf.u(c.node.value(g[0], -1), c.node.value(g[i], -1));
        if (c.k == KProtect) for (const Pole &p : c.poles) uf.u(c.node.value(p.a, -1), c.node.value(p.b, -1));
    }
    for (const auto &lp : m_linkPairs) uf.u(lp.first, lp.second);
    QSet<int> earth;
    for (const Comp &c : m_comps) {
        const bool isEarth = c.kind.startsWith("e_mt_t") || c.kind.startsWith("e_mt_m") || c.kind.startsWith("e_mt_ch") || c.kind == "e_bd_pe";
        for (int i = 0; i < c.node.size(); ++i)
            if (isEarth || c.pinNames.value(i).toUpper() == "PE")
                if (c.node[i] >= 0) earth.insert(uf.f(c.node[i]));
    }
    auto used = [&](int n) { return n >= 0 && n < m_nodeUse.size() && m_nodeUse[n] > 1; };

    struct T { QString ref; int t; bool pe; };
    QList<T> terms;
    QList<const Comp *> blocks;
    for (const Comp &c : m_comps)
        if (c.k == KBridge && !c.ref.isEmpty() && (c.kind.startsWith("e_bn_") || c.kind.startsWith("e_bp_") || c.kind.startsWith("e_bs_") || c.kind.startsWith("e_bd_")))
            blocks << &c;
    std::sort(blocks.begin(), blocks.end(), [](const Comp *a, const Comp *b) { return a->ref < b->ref; });
    for (const Comp *c : blocks) {
        const bool pairs = c->kind.startsWith("e_bn_");
        const int nt = pairs ? int(c->node.size()) / 2 : 1;
        for (int t = 0; t < nt; ++t) {
            const int na = c->node.value(pairs ? 2 * t : 0, -1), nb = c->node.value(pairs ? 2 * t + 1 : 1, -1);
            const bool ua = used(na), ub = used(nb);
            if (ua == ub) continue;                       // borne libre des deux cotes, ou de passage
            const int inner = ua ? na : nb;
            terms << T{c->ref, t + 1, inner >= 0 && earth.contains(uf.f(inner))};
        }
    }
    QList<SupplyTerm> out;
    // les phases vont au premier bornier qui en offre trois, puis le neutre, puis plus rien
    QString phaseBlock;
    for (const QString &ref : [&] { QStringList r; for (const T &t : terms) if (!r.contains(t.ref)) r << t.ref; return r; }()) {
        int n = 0;
        for (const T &t : terms) if (t.ref == ref && !t.pe) ++n;
        if (n >= 3) { phaseBlock = ref; break; }
    }
    int ph = 0;
    bool neutral = false;
    for (const T &t : terms) {
        QString g;
        if (t.pe) g = "PE";
        else if (t.ref == phaseBlock && ph < 3) g = QString("L%1").arg(++ph);
        else if (!neutral) { g = "N"; neutral = true; }
        out << SupplyTerm{QString("%1:%2").arg(t.ref).arg(t.t), g};
    }
    // un seul bornier a 4 bornes « L1 L2 L3 N »
    return out;
}
