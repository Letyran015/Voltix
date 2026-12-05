// Voltix - automate programmable (modèle du programme et exécution)
// Programme façon Machine Expert Basic : table des mnémoniques, un POU Grafcet (étapes, transitions
// dont la réceptivité est écrite en langage à contacts) et un POU Ladder (réseaux / rungs).
// Adresses : %I0.x entrées, %Q0.x sorties, %Mx mémoires, %Xn étapes, %TMn temporisateurs (%TMn.Q).
#pragma once
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <algorithm>

// ---------------------------------------------------------------- langage à contacts
enum LdType {
    LdEmpty = 0,
    LdWire,          // liaison horizontale
    LdNO,            // contact à fermeture  -| |-
    LdNC,            // contact à ouverture  -|/|-
    LdRise,          // front montant        -|P|-
    LdFall,          // front descendant     -|N|-
    LdCoil,          // bobine               -( )-
    LdCoilNeg,       // bobine inverse       -(/)-
    LdSet,           // mise à 1             -(S)-
    LdReset,         // mise à 0             -(R)-
    LdTon,           // temporisateur TON (variable %TMn, paramètre = consigne en ms)
    LdEndT           // fin de réceptivité (transition Grafcet)
};

inline bool ldIsOutput(int t) { return t == LdCoil || t == LdCoilNeg || t == LdSet || t == LdReset || t == LdTon || t == LdEndT; }
inline bool ldHasVar(int t) { return t != LdEmpty && t != LdWire && t != LdEndT; }

struct LdCell {
    int type = LdEmpty;
    QString var;
    int param = 0;
};

struct LdRung {
    static constexpr int Cols = 10;            // la dernière colonne reçoit les bobines
    QString name, comment;
    int rows = 1;
    QVector<LdCell> cells;                     // rows * Cols
    QVector<bool> vlink;                       // liaison verticale à droite de (r, c) vers (r + 1, c)

    LdRung() { resize(1); }
    void resize(int r)
    {
        r = std::max(1, std::min(r, 12));
        QVector<LdCell> nc(r * Cols);
        QVector<bool> nv(r * Cols, false);
        for (int i = 0; i < std::min(r, rows); ++i)
            for (int c = 0; c < Cols; ++c) {
                if (i * Cols + c < cells.size()) nc[i * Cols + c] = cells[i * Cols + c];
                if (i * Cols + c < vlink.size()) nv[i * Cols + c] = vlink[i * Cols + c];
            }
        rows = r;
        cells = nc;
        vlink = nv;
    }
    LdCell &at(int r, int c) { return cells[r * Cols + c]; }
    const LdCell &at(int r, int c) const { return cells[r * Cols + c]; }
    bool link(int r, int c) const { return r >= 0 && r + 1 < rows && vlink.value(r * Cols + c); }
    void setLink(int r, int c, bool on) { if (r >= 0 && r + 1 < rows) vlink[r * Cols + c] = on; }

    QJsonObject toJson() const
    {
        QJsonObject o;
        o["name"] = name;
        o["comment"] = comment;
        o["rows"] = rows;
        QJsonArray cs;
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < Cols; ++c) {
                const LdCell &x = at(r, c);
                if (x.type == LdEmpty && !link(r, c))
                    continue;
                QJsonObject e;
                e["r"] = r;
                e["c"] = c;
                if (x.type != LdEmpty) e["t"] = x.type;
                if (!x.var.isEmpty()) e["v"] = x.var;
                if (x.param) e["p"] = x.param;
                if (link(r, c)) e["l"] = true;
                cs.append(e);
            }
        o["cells"] = cs;
        return o;
    }
    static LdRung fromJson(const QJsonObject &o)
    {
        LdRung g;
        g.name = o["name"].toString();
        g.comment = o["comment"].toString();
        g.cells.clear();
        g.vlink.clear();
        g.rows = 0;
        g.resize(o["rows"].toInt(1));
        for (const QJsonValue &v : o["cells"].toArray()) {
            const QJsonObject e = v.toObject();
            const int r = e["r"].toInt(), c = e["c"].toInt();
            if (r < 0 || r >= g.rows || c < 0 || c >= Cols)
                continue;
            g.at(r, c).type = e["t"].toInt(LdEmpty);
            g.at(r, c).var = e["v"].toString();
            g.at(r, c).param = e["p"].toInt();
            if (e["l"].toBool()) g.setLink(r, c, true);
        }
        return g;
    }
};

// ---------------------------------------------------------------- Grafcet
struct GStep {
    int num = 1;
    bool initial = false;
    QString comment;            // texte du rectangle d'action (ex. « KM1 »)
    int gx = -1, gy = -1;       // case de la grille si l'étape a été placée à la main (-1 = placement automatique)
};

struct GTrans {
    int num = 1;
    QList<int> from, to;        // étapes amont / aval (plusieurs = convergence / divergence en ET)
    LdRung cond;                // réceptivité en langage à contacts (se termine par ENDT)
};

struct PlcVar {
    QString addr, sym, comment;
};

// ---------------------------------------------------------------- programme
struct PlcProgram {
    QList<PlcVar> vars;
    QList<GStep> steps;
    QList<GTrans> trans;
    QList<LdRung> rungs;
    QString grafcetName = "Grafcet POU", ladderName = "Ladder POU";

    bool hasGrafcet() const { return !steps.isEmpty(); }

    // nom (mnémonique ou adresse) -> adresse normalisée en majuscules
    QString resolve(const QString &name) const
    {
        const QString n = name.trimmed();
        if (n.isEmpty())
            return n;
        for (const PlcVar &v : vars)
            if (!v.sym.isEmpty() && v.sym.compare(n, Qt::CaseInsensitive) == 0)
                return v.addr.trimmed().toUpper();
        return n.toUpper();
    }
    QString symbolOf(const QString &addr) const
    {
        for (const PlcVar &v : vars)
            if (v.addr.compare(addr.trimmed(), Qt::CaseInsensitive) == 0)
                return v.sym;
        return QString();
    }
    QString commentOf(const QString &addrOrSym) const
    {
        const QString a = resolve(addrOrSym);
        for (const PlcVar &v : vars)
            if (v.addr.compare(a, Qt::CaseInsensitive) == 0)
                return v.comment;
        return QString();
    }
    GStep *step(int num)
    {
        for (GStep &s : steps) if (s.num == num) return &s;
        return nullptr;
    }

    QString toJsonString() const
    {
        QJsonObject o;
        QJsonArray va;
        for (const PlcVar &v : vars) {
            if (v.sym.isEmpty() && v.comment.isEmpty())
                continue;
            QJsonObject e;
            e["a"] = v.addr;
            e["s"] = v.sym;
            e["c"] = v.comment;
            va.append(e);
        }
        o["vars"] = va;
        QJsonArray sa;
        for (const GStep &s : steps) {
            QJsonObject e;
            e["n"] = s.num;
            if (s.initial) e["i"] = true;
            e["c"] = s.comment;
            if (s.gx >= 0) { e["gx"] = s.gx; e["gy"] = s.gy; }
            sa.append(e);
        }
        o["steps"] = sa;
        QJsonArray ta;
        for (const GTrans &t : trans) {
            QJsonObject e;
            e["n"] = t.num;
            QJsonArray f, d;
            for (int x : t.from) f.append(x);
            for (int x : t.to) d.append(x);
            e["from"] = f;
            e["to"] = d;
            e["cond"] = t.cond.toJson();
            ta.append(e);
        }
        o["trans"] = ta;
        QJsonArray ra;
        for (const LdRung &r : rungs) ra.append(r.toJson());
        o["rungs"] = ra;
        o["gname"] = grafcetName;
        o["lname"] = ladderName;
        return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
    }
    static PlcProgram fromJsonString(const QString &s)
    {
        PlcProgram p;
        const QJsonObject o = QJsonDocument::fromJson(s.toUtf8()).object();
        for (const QJsonValue &v : o["vars"].toArray()) {
            const QJsonObject e = v.toObject();
            p.vars.append({e["a"].toString(), e["s"].toString(), e["c"].toString()});
        }
        for (const QJsonValue &v : o["steps"].toArray()) {
            const QJsonObject e = v.toObject();
            GStep st;
            st.num = e["n"].toInt(1);
            st.initial = e["i"].toBool();
            st.comment = e["c"].toString();
            st.gx = e["gx"].toInt(-1);
            st.gy = e["gy"].toInt(-1);
            p.steps.append(st);
        }
        for (const QJsonValue &v : o["trans"].toArray()) {
            const QJsonObject e = v.toObject();
            GTrans t;
            t.num = e["n"].toInt(1);
            for (const QJsonValue &x : e["from"].toArray()) t.from << x.toInt();
            for (const QJsonValue &x : e["to"].toArray()) t.to << x.toInt();
            t.cond = LdRung::fromJson(e["cond"].toObject());
            p.trans.append(t);
        }
        for (const QJsonValue &v : o["rungs"].toArray())
            p.rungs.append(LdRung::fromJson(v.toObject()));
        p.grafcetName = o["gname"].toString("Grafcet POU");
        p.ladderName = o["lname"].toString("Ladder POU");
        return p;
    }
};

// ---------------------------------------------------------------- exécution (un cycle = une scrutation)
class PlcRuntime {
public:
    QHash<QString, bool> bits;          // %I, %Q, %M, %X, %TMn.Q ...
    QHash<QString, int> acc;            // temps écoulé des temporisateurs (ms)
    QHash<QString, bool> prev;          // valeurs du cycle précédent (fronts)
    QSet<int> active;                   // étapes actives
    bool started = false;

    void reset()
    {
        bits.clear();
        acc.clear();
        prev.clear();
        active.clear();
        started = false;
    }

    bool get(const PlcProgram &p, const QString &name) const
    {
        QString a = p.resolve(name);
        if (a.startsWith("%TM") && !a.contains('.'))
            a += ".Q";
        return bits.value(a, false);
    }

    // une scrutation : entrées déjà écrites dans bits (%I0.x) ; dt = temps depuis la précédente
    void scan(const PlcProgram &p, int dtMs)
    {
        if (!started) {
            started = true;
            active.clear();
            for (const GStep &s : p.steps)
                if (s.initial) active.insert(s.num);
        }
        for (const GStep &s : p.steps)
            bits[QString("%X%1").arg(s.num)] = active.contains(s.num);

        // 1. Grafcet : franchissement simultané des transitions validées dont la réceptivité est vraie
        QList<const GTrans *> fire;
        for (const GTrans &t : p.trans) {
            if (t.from.isEmpty())
                continue;
            bool enabled = true;
            for (int s : t.from)
                if (!active.contains(s)) { enabled = false; break; }
            if (enabled && evalRung(p, t.cond, dtMs, true))
                fire << &t;
        }
        if (!fire.isEmpty()) {
            QSet<int> off, on;
            for (const GTrans *t : fire) {
                for (int s : t->from) off.insert(s);
                for (int s : t->to) on.insert(s);
            }
            for (int s : off) active.remove(s);
            for (int s : on) active.insert(s);          // l'activation est prioritaire
            for (const GStep &s : p.steps)
                bits[QString("%X%1").arg(s.num)] = active.contains(s.num);
        }

        // 2. réseaux Ladder, dans l'ordre
        for (const LdRung &r : p.rungs)
            evalRung(p, r, dtMs, false);

        // 3. mémorisation pour les fronts
        prev = bits;
    }

    // évalue un réseau ; retourne l'état de la sortie ENDT (transition) ou d'une bobine quelconque
    bool evalRung(const PlcProgram &p, const LdRung &g, int dtMs, bool transition)
    {
        const int R = g.rows, C = LdRung::Cols;
        QVector<bool> left(R, true), out(R, false);
        bool result = false;
        for (int c = 0; c < C; ++c) {
            for (int r = 0; r < R; ++r) {
                const LdCell &x = g.at(r, c);
                const bool in = left[r];
                bool o = false;
                switch (x.type) {
                case LdEmpty: o = false; break;
                case LdWire: o = in; break;
                case LdNO: o = in && get(p, x.var); break;
                case LdNC: o = in && !get(p, x.var); break;
                case LdRise: { const QString a = p.resolve(x.var); o = in && bits.value(a) && !prev.value(a); break; }
                case LdFall: { const QString a = p.resolve(x.var); o = in && !bits.value(a) && prev.value(a); break; }
                default:                                         // sorties
                    o = in;
                    if (!transition) output(p, x, in, dtMs);
                    else if (x.type == LdEndT) result = result || in;
                    if (!transition && x.type != LdEndT) result = result || in;
                    break;
                }
                out[r] = o;
            }
            // liaisons verticales à droite de la colonne : OU entre les lignes reliées
            int r = 0;
            while (r < R) {
                int e = r;
                while (e + 1 < R && g.link(e, c)) ++e;
                bool any = false;
                for (int k = r; k <= e; ++k) any = any || out[k];
                for (int k = r; k <= e; ++k) left[k] = (e > r) ? any : out[k];
                r = e + 1;
            }
        }
        return result;
    }

private:
    void output(const PlcProgram &p, const LdCell &x, bool in, int dtMs)
    {
        const QString a = p.resolve(x.var);
        if (a.isEmpty())
            return;
        switch (x.type) {
        case LdCoil: bits[a] = in; break;
        case LdCoilNeg: bits[a] = !in; break;
        case LdSet: if (in) bits[a] = true; break;
        case LdReset: if (in) bits[a] = false; break;
        case LdTon: {
            const QString base = a.section('.', 0, 0);
            if (in) acc[base] = std::min(acc.value(base) + dtMs, 1 << 30);
            else acc[base] = 0;
            bits[base + ".Q"] = in && acc.value(base) >= std::max(0, x.param);
            break;
        }
        default: break;
        }
    }
};
